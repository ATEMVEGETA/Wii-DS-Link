#include "net/LocalMP.h"
#include "Platform.h"
#include <array>
#include <cstdio>
#include <stdexcept>
namespace melonDS::Platform { void Log(LogLevel, const char*, ...) {} }
using namespace melonDS;
static void Check(bool ok,const char* why) { if(!ok) throw std::runtime_error(why); }
int main()
{
    try
    {
        LocalMP mp;
        for(int i=0;i<4;++i) mp.Begin(i);
        std::array<u8,64> packet {};
        std::array<u8,kMaxFrameSize> data {};
        packet[10]=52; packet[12]=0x80;
        u64 ts=0;
        for(int round=0;round<1400;++round)
        {
            packet[50]=round; packet[51]=round>>8;
            mp.SendPacket(0,packet.data(),packet.size(),2000+round);
            Check(mp.RecvPacket(0,data.data(),&ts)==0,"self filtering");
            for(int i=2;i<4;++i)
                Check(mp.RecvPacket(i,data.data(),&ts)==64 && ts==2000+(u64)round,"slow scanner corrupted healthy receiver");
        }
        int count=0,last=-1;
        while(mp.RecvPacket(1,data.data(),&ts)>0)
        {
            const int round=data[50]|(data[51]<<8);
            Check(round>last && data[12]==0x80 && ts==2000+(u64)round,"corrupted/out-of-order receive backlog");
            last=round; ++count;
        }
        Check(count>0 && last==1399,"latest whole frames lost after receive queue backlog");
        std::puts("PASS: stalled scanner recovers latest whole frames; two healthy receivers remain lossless.");
    }
    catch(const std::exception& e) { std::fprintf(stderr,"FAIL: %s\n",e.what()); return 1; }
    return 0;
}
