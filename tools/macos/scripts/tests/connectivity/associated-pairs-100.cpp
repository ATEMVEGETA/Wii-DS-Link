#include "net/LocalMP.h"
#include "Platform.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace melonDS::Platform { void Log(LogLevel, const char*, ...) {} }
using namespace melonDS;
using Frame = std::array<u8, 64>;
static void Check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
static std::array<u8,6> MAC(int id) { return {2,0,0,0,0,(u8)(id+1)}; }
static Frame Packet(int sender, int destination, u16 fc)
{
    Frame p {};
    p[8]=0x14; p[10]=52; p[12]=fc; p[13]=fc>>8;
    const auto src=MAC(sender);
    auto dst=MAC(destination);
    if (destination<0) dst.fill(0xFF);
    std::memcpy(p.data()+16,dst.data(),6);
    std::memcpy(p.data()+22,src.data(),6);
    std::memcpy(p.data()+28,src.data(),6);
    return p;
}

int main()
{
    try
    {
        // Stock melonDS shares one backend among its frontend emulation threads.
        LocalMP shared;
        constexpr int Count = kMaxLocalMPInstances, Pairs = Count / 2;
        std::array<LocalMP*,Count> mp;
        std::array<u8,kMaxFrameSize> data {};
        std::array<u8,15*1024> replies {};
        u64 ts=0;
        for (int i=0;i<Count;++i) { mp[i]=&shared; mp[i]->SetRecvTimeout(2); mp[i]->Begin(i); }
        auto Drain=[&](int i) { while(mp[i]->RecvPacket(i,data.data(),&ts)>0) {} };
        auto Associate=[&](int client, int parent) {
            auto request=Packet(client,parent,0);
            Check(mp[client]->SendPacket(client,request.data(),request.size(),500)==request.size(),"association request");
            for(int i=0;i<Count;++i) Drain(i);
            auto response=Packet(parent,client,0x10);
            response[40]=1; response[41]=0xC0;
            Check(mp[parent]->SendPacket(parent,response.data(),response.size(),600)==response.size(),"association response");
            Check(mp[client]->RecvPacket(client,data.data(),&ts)==response.size(),"association response delivery");
            for(int i=0;i<Count;++i) Drain(i);
        };
        for(int pair=0;pair<Pairs;++pair) Associate(pair*2+1,pair*2);
        for(int round=0;round<32;++round)
        {
            // Distinct parent clocks, but every pair deliberately reuses AID 1.
            for(int pair=0;pair<Pairs;++pair)
            {
                const int parent=pair*2;
                auto command=Packet(parent,-1,0x0228);
                command[50]=pair; command[51]=round;
                Check(mp[parent]->SendCmd(parent,command.data(),command.size(),1000000ULL*(pair+1)+round*100)==command.size(),"parallel command send");
            }
            for(int pair=0;pair<Pairs;++pair)
            {
                const int parent=pair*2, client=parent+1;
                Check(mp[client]->RecvHostPacket(client,data.data(),&ts)==64 && data[50]==pair && data[51]==(u8)round,
                      "foreign parent command reached associated client");
                Check(ts==1000000ULL*(pair+1)+round*100,"foreign clock reached client");
                // Consume all other parents after the right CMD, before replying.
                Drain(client);
                auto response=Packet(client,parent,0x0158);
                response[50]=pair; response[51]=round;
                Check(mp[client]->SendReply(client,response.data(),response.size(),ts+16,1)==response.size(),"isolated client reply send");
            }
            for(int pair=Pairs-1;pair>=0;--pair)
            {
                const int parent=pair*2;
                replies.fill(0);
                Check(mp[parent]->RecvReplies(parent,replies.data(),1000000ULL*(pair+1)+round*100+16,2)==2,
                      "parallel parent lost reply");
                Check(replies[50]==pair && replies[51]==(u8)round,"cross-parent reply contamination");
                auto ack=Packet(parent,-1,0x0218);
                ack[50]=pair;
                Check(mp[parent]->SendAck(parent,ack.data(),ack.size(),1000000ULL*(pair+1)+round*100+32)==ack.size(),"parallel ACK send");
            }
            for(int pair=0;pair<Pairs;++pair)
            {
                const int client=pair*2+1;
                Check(mp[client]->RecvHostPacket(client,data.data(),&ts)==64 && data[50]==pair,"foreign ACK reached client");
            }
            for(int i=0;i<Count;++i) Drain(i);
        }
        // Leaving a BSS must restore discovery and allow selecting another host.
        mp[1]->End(1); mp[1]->Begin(1);
        auto beacon=Packet(2,-1,0x80);
        mp[2]->SendPacket(2,beacon.data(),beacon.size(),9000000);
        Check(mp[1]->RecvPacket(1,data.data(),&ts)==64 && data[27]==3,"discovery after disconnect");
        for(int i=0;i<Count;++i) Drain(i);
        Associate(1,2);
        auto command=Packet(2,-1,0x0228);
        mp[2]->SendCmd(2,command.data(),command.size(),9000100);
        Check(mp[1]->RecvHostPacket(1,data.data(),&ts)==64 && ts==9000100,"reassigned parent route");
        auto reply=Packet(1,2,0x0158);
        mp[1]->SendReply(1,reply.data(),reply.size(),9000116,1);
        Check(mp[2]->RecvReplies(2,replies.data(),9000116,2)==2,"reassigned parent reply");
        std::printf("PASS: %d associated pairs, overlapping AIDs, independent clocks, foreign filtering, high slots through 99, 32 FIFO-wrap rounds, disconnect and parent change.\n", Pairs);
    }
    catch(const std::exception& e) { std::fprintf(stderr,"FAIL: %s\n",e.what()); return 1; }
    return 0;
}
