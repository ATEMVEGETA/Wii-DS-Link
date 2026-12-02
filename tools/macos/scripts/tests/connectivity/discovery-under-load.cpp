#include "net/LocalMP.h"
#include "Platform.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace melonDS::Platform { void Log(LogLevel, const char*, ...) {} }
using namespace melonDS;
using Frame=std::array<u8,64>;
static void Check(bool ok,const char* why) { if(!ok) throw std::runtime_error(why); }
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
        mp.SetRecvTimeout(1);
        for(int i=0;i<4;++i) mp.Begin(i);
        std::array<u8,kMaxFrameSize> data {};
        std::array<u8,15*1024> replies {};
        u64 ts=0;
        auto Drain=[&](int i) { while(mp.RecvPacket(i,data.data(),&ts)>0) {} };
        auto request=Packet(1,0,0);
        mp.SendPacket(1,request.data(),request.size(),500);
        for(int i=0;i<4;++i) Drain(i);
        auto response=Packet(0,1,0x10);
        response[40]=1; response[41]=0xC0;
        mp.SendPacket(0,response.data(),response.size(),600);
        Check(mp.RecvPacket(1,data.data(),&ts)==64,"association response delivery");
        for(int i=0;i<4;++i) Drain(i);

        // A trading client must still hear other Union Room advertisements.
        auto beacon=Packet(2,-1,0x80);
        mp.SendPacket(2,beacon.data(),beacon.size(),900000000);
        Check(mp.RecvPacket(1,data.data(),&ts)==64 && data[50]==2,
              "associated client lost another Union Room player's beacon");
        Check(ts==0,"foreign discovery frame leaked another parent's clock");
        for(int i=0;i<4;++i) Drain(i);

        // A rejected attempt to join a different parent cannot hide discovery.
        response=Packet(2,1,0x10);
        response[38]=1;
        mp.SendPacket(2,response.data(),response.size(),900000001);
        Check(mp.RecvPacket(1,data.data(),&ts)==64 && ts==0,"foreign management response hidden or synchronized");
        for(int i=0;i<4;++i) Drain(i);
        auto command=Packet(0,-1,0x0228);
        mp.SendCmd(0,command.data(),command.size(),1000);
        Check(mp.RecvHostPacket(1,data.data(),&ts)==64 && ts==1000,"foreign management changed selected parent");
        auto reply=Packet(1,0,0x0158);
        mp.SendReply(1,reply.data(),reply.size(),1016,1);
        Check(mp.RecvReplies(0,replies.data(),1016,2)==2,"discovery traffic redirected client reply");
        for(int i=0;i<4;++i) Drain(i);

        // A busy pair can outpace a scanner. Overflow must discard whole frames,
        // never leave the reader at a payload byte or retain stale wake tokens.
        for(int i=0;i<1400;++i)
        {
            auto p=Packet(2,-1,0x80,i);
            mp.SendPacket(2,p.data(),p.size(),2000+i);
            Check(mp.RecvPacket(0,data.data(),&ts)==64 && (data[51]|(data[52]<<8))==i,"backlogged scanner damaged healthy receiver 0");
            Check(mp.RecvPacket(3,data.data(),&ts)==64 && (data[51]|(data[52]<<8))==i,"backlogged scanner damaged healthy receiver 3");
            Check(mp.RecvPacket(2,data.data(),&ts)==0,"self packet escaped filtering");
        }
        int received=0,last=-1;
        while(mp.RecvPacket(1,data.data(),&ts)>0)
        {
            Check(data[12]==0x80 && data[50]==2 && ts==0,"corrupted/stale frame after receive backlog");
            const int round=data[51]|(data[52]<<8);
            Check(round>last,"duplicate/out-of-order frame after backlog");
            last=round; ++received;
        }
        Check(received>0 && last==1399,"latest discovery lost after receiver backlog");
        beacon=Packet(3,-1,0x80,1400);
        mp.SendPacket(3,beacon.data(),beacon.size(),4000);
        Check(mp.RecvPacket(1,data.data(),&ts)==64 && data[50]==3 && ts==0,"receive queue did not recover");
        Check(mp.RecvPacket(1,data.data(),&ts)==0,"stale receive semaphore after queue recovery");
        std::puts("PASS: discovery survives association; foreign frames have no clock; selected reply route stays stable; stalled scanner recovers whole latest frames.");
    }
    catch(const std::exception& e) { std::fprintf(stderr,"FAIL: %s\n",e.what()); return 1; }
    return 0;
}
