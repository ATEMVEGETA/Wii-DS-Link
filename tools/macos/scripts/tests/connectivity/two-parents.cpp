#include "net/LocalMP.h"
#include "Platform.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace melonDS::Platform { void Log(LogLevel, const char*, ...) {} }
using namespace melonDS;
static void Check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }

int main()
{
    try
    {
        LocalMP mp;
        mp.SetRecvTimeout(1);
        for (int i=0; i<4; ++i) mp.Begin(i);
        std::array<u8,64> packet {};
        std::array<u8,kMaxFrameSize> received {};
        std::array<u8,15*1024> replies {};
        u64 timestamp=0;
        packet[10]=52;
        packet[12]=0x28;
        Check(mp.SendCmd(0,packet.data(),packet.size(),1000)==packet.size(), "parent A send");
        Check(mp.RecvHostPacket(1,received.data(),&timestamp)==packet.size(), "client A receive");
        Check(mp.SendCmd(2,packet.data(),packet.size(),2000)==packet.size(), "parent B send");
        Check(mp.RecvHostPacket(3,received.data(),&timestamp)==packet.size(), "client B skip A");
        Check(mp.RecvHostPacket(3,received.data(),&timestamp)==packet.size(), "client B receive");
        packet[40]=0xA1;
        Check(mp.SendReply(1,packet.data(),packet.size(),1016,1)==packet.size(), "client A reply");
        packet[40]=0xB1;
        Check(mp.SendReply(3,packet.data(),packet.size(),2016,1)==packet.size(), "client B reply");
        Check(mp.RecvReplies(0,replies.data(),1016,2)==2 && replies[40]==0xA1,
              "parent A lost its reply after parent B command");
        replies.fill(0);
        Check(mp.RecvReplies(2,replies.data(),2016,2)==2 && replies[40]==0xB1,
              "parent B received the wrong reply");
        std::puts("PASS: two simultaneous parents receive their own client replies.");
    }
    catch (const std::exception& error) { std::fprintf(stderr,"FAIL: %s\n",error.what()); return 1; }
    return 0;
}
