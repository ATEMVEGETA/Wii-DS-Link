#include "net/LocalMP.h"
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>

namespace melonDS::Platform { void Log(LogLevel, const char*, ...) {} }
using namespace melonDS;
using Frame=std::array<u8,64>;
static void Check(bool value,const char* why) { if(!value) throw std::runtime_error(why); }
static Frame Packet(int source,int destination,u16 fc,int round=0)
{
    Frame p {};
    p[8]=20; p[10]=52; p[12]=fc; p[13]=fc>>8;
    p[16]=2; p[21]=destination+1; p[22]=2; p[27]=source+1;
    std::memcpy(p.data()+28,p.data()+22,6);
    if(destination<0) std::memset(p.data()+16,255,6);
    p[50]=source; p[51]=round; p[52]=round>>8;
    return p;
}
int main()
{
    try
    {
        LocalMP mp;
        mp.SetRecvTimeout(500);
        for(int id=0;id<4;++id) mp.Begin(id);
        std::array<u8,kMaxFrameSize> data {};
        u64 ts=0;
        auto drain=[&] { for(int i=0;i<4;++i) while(mp.RecvPacket(i,data.data(),&ts)>0) {} };
        for(int parent : {0,2})
        {
            auto request=Packet(parent+1,parent,0);
            mp.SendPacket(parent+1,request.data(),request.size(),500);
            drain();
            auto response=Packet(parent,parent+1,0x10);
            response[40]=1; response[41]=0xC0;
            mp.SendPacket(parent,response.data(),response.size(),600);
            Check(mp.RecvPacket(parent+1,data.data(),&ts)==64,"thread client association");
            drain();
        }

        std::atomic<bool> start {false},failed {false};
        std::mutex errorMutex;
        std::string error;
        std::array<std::thread,4> workers;
        for(int id=0;id<4;++id) workers[id]=std::thread([&,id] {
            try
            {
                while(!start.load()) std::this_thread::yield();
                std::array<u8,kMaxFrameSize> received {};
                std::array<u8,15*1024> replies {};
                u64 timestamp=0;
                const int parent=id&~1;
                auto receive=[&](int fc,u64 expected,int round) {
                    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
                    while(!failed.load() && std::chrono::steady_clock::now()<deadline)
                    {
                        if(mp.RecvHostPacket(id,received.data(),&timestamp)<=0) continue;
                        if((received[12]&0xFC)!=fc) continue;
                        Check(received[50]==parent && (received[51]|(received[52]<<8))==round,"foreign pair/round reached client");
                        Check(timestamp==expected,"foreign pair clock reached client");
                        return;
                    }
                    throw std::runtime_error("thread receive timeout");
                };
                for(int round=0;round<2000 && !failed.load();++round)
                {
                    const u64 clock=10000000ULL*(parent+1)+round*100;
                    if(id==parent)
                    {
                        auto command=Packet(id,-1,0x0228,round);
                        Check(mp.SendCmd(id,command.data(),command.size(),clock)==64,"thread command send");
                        Check(mp.RecvReplies(id,replies.data(),clock+16,2)==2,"thread reply timeout");
                        Check(replies[50]==id+1 && (replies[51]|(replies[52]<<8))==round,"cross-parent thread reply");
                        auto ack=Packet(id,-1,0x0218,round);
                        mp.SendAck(id,ack.data(),ack.size(),clock+32);
                        if(round%8==0)
                        {
                            auto beacon=Packet(id,-1,0x80,round);
                            mp.SendPacket(id,beacon.data(),beacon.size(),clock+40);
                        }
                        while(mp.RecvPacket(id,received.data(),&timestamp)>0) {}
                    }
                    else
                    {
                        receive(0x28,clock,round);
                        auto reply=Packet(id,parent,0x0158,round);
                        Check(mp.SendReply(id,reply.data(),reply.size(),clock+16,1)==64,"thread reply send");
                        receive(0x18,clock+32,round);
                    }
                }
            }
            catch(const std::exception& e)
            {
                std::lock_guard<std::mutex> lock(errorMutex);
                if(error.empty()) error=e.what();
                failed.store(true);
            }
        });
        start.store(true);
        for(auto& worker:workers) worker.join();
        Check(!failed.load(),error.c_str());
        for(int id=0;id<4;++id) mp.End(id);
        std::puts("PASS: four concurrent emulation-style threads, two pairs, overlapping AID1, 2000 rounds per pair, foreign discovery and isolated clocks/replies.");
    }
    catch(const std::exception& e) { std::fprintf(stderr,"FAIL: %s\n",e.what()); return 1; }
}
