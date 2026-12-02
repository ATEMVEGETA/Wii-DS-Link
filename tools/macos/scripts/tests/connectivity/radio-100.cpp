#include "net/LocalMP.h"
#include "Platform.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace melonDS::Platform { void Log(LogLevel, const char*, ...) {} }
using namespace melonDS;
static void Check(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

int main()
{
    static_assert(kMaxLocalMPInstances == 100);
    try
    {
        LocalMP mp;
        mp.SetRecvTimeout(1);
        for (int i = 0; i < kMaxLocalMPInstances; ++i)
        {
            mp.Begin(i);
        }
        std::array<u8, 64> packet {};
        std::array<u8, kMaxFrameSize> received {};
        Check(mp.SendPacket(-1, packet.data(), packet.size(), 1) == 0 &&
              mp.SendPacket(kMaxLocalMPInstances, packet.data(), packet.size(), 1) == 0, "invalid IDs");
        packet[10] = packet.size() - 12;
        packet[12] = 0x80;
        u64 timestamp = 0;
        for (int round = 0; round < 32; ++round)
        {
            for (int sender = 0; sender < kMaxLocalMPInstances; ++sender)
            {
                packet[14] = sender;
                packet[15] = round;
                Check(mp.SendPacket(sender, packet.data(), packet.size(), 1000 + round * kMaxLocalMPInstances + sender) == packet.size(), "broadcast send");
            }
            for (int receiver = 0; receiver < kMaxLocalMPInstances; ++receiver)
            {
                InstanceMask seen {};
                for (int count = 0; count < kMaxLocalMPInstances - 1; ++count)
                {
                    Check(mp.RecvPacket(receiver, received.data(), &timestamp) == packet.size(), "broadcast receive");
                    const int sender = received[14];
                    Check(sender < kMaxLocalMPInstances && sender != receiver && !seen.Test(sender), "broadcast duplicate/self");
                    seen.Set(sender);
                    Check(received[15] == round && timestamp == u64(1000 + round * kMaxLocalMPInstances + sender), "payload/timestamp");
                }
                Check(seen.Count() == kMaxLocalMPInstances - 1 && !seen.Test(receiver), "all peers visible");
                Check(mp.RecvPacket(receiver, received.data(), &timestamp) == 0, "unexpected queued packet");
            }
        }
        packet[12] = 0x28;
        const int parent = kMaxLocalMPInstances - 1;
        Check(mp.SendCmd(parent, packet.data(), packet.size(), 100000) == packet.size(), "high slot host command");
        for (int client = 1; client < 16; ++client)
        {
            const int id = parent - client;
            Check(mp.RecvHostPacket(id, received.data(), &timestamp) == packet.size() && timestamp == 100000, "client host route");
            packet[14] = client;
            Check(mp.SendReply(id, packet.data(), packet.size(), 100016, client) == packet.size(), "client reply");
        }
        std::array<u8, 15 * 1024> replies {};
        Check(mp.RecvReplies(parent, replies.data(), 100016, 0xFFFE) == 0xFFFE, "all 15 reply AIDs at high instance slots");
        for (int client = 1; client < 16; ++client)
            Check(replies[(client - 1) * 1024 + 14] == client, "reply slot payload");
        Check(mp.SendAck(parent, packet.data(), packet.size(), 100032) == packet.size(), "host ACK");
        for (int client = 1; client < 16; ++client)
            Check(mp.RecvHostPacket(parent-client, received.data(), &timestamp) == packet.size() && timestamp == 100032, "client ACK route");
        for (int i = 0; i < kMaxLocalMPInstances; ++i)
            while(mp.RecvPacket(i, received.data(), &timestamp) > 0) {}
        mp.End(parent);
        mp.Begin(parent);
        packet[14] = parent;
        Check(mp.SendPacket(parent, packet.data(), packet.size(), 100100) == packet.size(), "high slot rejoin send");
        Check(mp.RecvPacket(0, received.data(), &timestamp) == packet.size() && timestamp == 100100 && received[14] == parent, "high slot rejoin reception");
        for (int i = 0; i < kMaxLocalMPInstances; ++i) mp.End(i);
        std::printf("PASS: %d local radio IDs, all-peer broadcast across FIFO wraps, high-slot parent/15 reply AIDs, command/ACK and rejoin.\n", kMaxLocalMPInstances);
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "FAIL: %s\n", error.what());
        return 1;
    }
}
