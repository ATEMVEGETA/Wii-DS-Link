// Actual POSIX bridge transport, with no ROM, frontend or save data.
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <cerrno>
#include "net/WiiDSBridge.h"
#include "net/WiiDSLanConfig.h"
#include "Platform.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace melonDS::Platform
{
u64 GetMSCount()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
u64 GetUSCount()
{
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
}
namespace
{
namespace Bridge = melonDS::WiiDSBridge;
unsigned checks = 0;
int token = 0;
constexpr char Hello[] = "WIIDSBRIDGE/1 DOLPHIN HELLO";
void Check(bool ok, const char* message)
{
    ++checks;
    if (!ok) throw std::runtime_error(message);
}
struct UDP
{
    int socket = -1;
    explicit UDP(const char* ip, unsigned port = 0)
    {
        socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        Check(socket >= 0, "socket create");
        sockaddr_in address{};
        address.sin_family = AF_INET;
        Check(inet_pton(AF_INET, ip, &address.sin_addr) == 1, "socket IP");
        address.sin_port = htons(static_cast<uint16_t>(port));
        Check(!bind(socket, reinterpret_cast<const sockaddr*>(&address), sizeof(address)), "socket bind");
        timeval timeout{0, 40000};
        Check(!setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)), "socket timeout");
    }
    ~UDP() { if (socket >= 0) close(socket); }
    void Send(const char* ip, unsigned port, const std::vector<char>& bytes)
    {
        sockaddr_in target{};
        target.sin_family = AF_INET;
        Check(inet_pton(AF_INET, ip, &target.sin_addr) == 1, "target IP");
        target.sin_port = htons(static_cast<uint16_t>(port));
        Check(sendto(socket, bytes.data(), bytes.size(), 0,
              reinterpret_cast<const sockaddr*>(&target), sizeof(target)) ==
              static_cast<ssize_t>(bytes.size()), "send UDP");
    }
    std::string Receive()
    {
        std::array<char, 256> data{};
        const auto size = recvfrom(socket, data.data(), data.size(), 0, nullptr, nullptr);
        if (size < 0)
        {
            Check(errno == EAGAIN || errno == EWOULDBLOCK, "receive error");
            return {};
        }
        return {data.data(), static_cast<size_t>(size)};
    }
};
void Pump()
{
    for (unsigned i = 0; i < 3; ++i)
    {
        Bridge::Process(&token);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}
void Run(const char* peerIP, const char* environment, const char* foreignIP, const char* savedPeer = nullptr)
{
    Check(!setenv("WII_DS_PEER_IPV4", environment, 1), "set transport environment");
    Check(Bridge::ConfigureAutomatic(&token, true, false, savedPeer), "configure auto bridge");
    const unsigned port = 7065 + Bridge::IdentitySlot(&token);
    if (std::string(peerIP) == "127.0.0.1")
        Check(!Bridge::LANMAC(&token), "local transport changed firmware MAC");
    else
    {
        const auto mac = Bridge::LANMAC(&token);
        Check(mac && (*mac)[0] == 2 && (*mac)[5] == port - 7065, "LAN identity missing");
        Check(Bridge::LANMAC(&token) == mac, "LAN identity unstable");
    }
    UDP peer(peerIP), wrongPort(peerIP);
    std::unique_ptr<UDP> foreign;
    if (foreignIP) foreign = std::make_unique<UDP>(foreignIP);
    const std::vector<char> hello(Hello, Hello + sizeof(Hello) - 1);
    const std::vector<char> stop{'W','D','S','B','0','0','0','1',8,0,0};
    if (foreign)
    {
        foreign->Send(peerIP, port, hello); Pump();
        Check(!Bridge::IsActive(&token) && foreign->Receive().empty(), "foreign IP HELLO accepted");
    }
    peer.Send(peerIP, port, hello); Pump();
    const auto ack = peer.Receive();
    Check(ack.find("WIIDSBRIDGE/1 MELONDS ACK ") == 0 &&
          ack.size() >= 6 && ack.substr(ack.size() - 6) == " P1 M2", "HELLO/ACK failed");
    Check(Bridge::IsActive(&token) && Bridge::IsAutomatic(&token) && !Bridge::IsEnabled(&token),
          "discovery changed normal DS radio ownership");
    wrongPort.Send(peerIP, port, hello); Pump();
    Check(wrongPort.Receive().empty(), "second source port hijacked peer");
    wrongPort.Send(peerIP, port, stop); Pump();
    Check(Bridge::IsActive(&token), "foreign source port STOP accepted");
    if (foreign)
    {
        foreign->Send(peerIP, port, stop); Pump();
        Check(Bridge::IsActive(&token), "foreign IP STOP accepted");
    }
    peer.Send(peerIP, port, stop); Pump();
    Check(!Bridge::IsActive(&token) && Bridge::IsDiscoverable(&token), "owned STOP did not clear peer");
    peer.Send(peerIP, port, hello); Pump();
    Check(peer.Receive() == ack && Bridge::IsActive(&token), "reconnection changed bind identity");
    Bridge::Release(&token);
    Check(!Bridge::IsDiscoverable(&token), "release left context");
    std::printf("PASS UDP %s: discovery, peer port rejection, STOP, reconnect, identity, LocalMP ownership; foreign IP test=%s\n",
                peerIP, foreign ? "passed" : "skipped (no second local address)");
}
}

int main(int argc, char** argv)
{
    try
    {
        for (const char* invalid : {"localhost", "::1", "1.2.3", "1.2.3.4.5", "01.2.3.4",
             "256.1.2.3", "1.2.3.-1", "0.1.2.3", "224.1.2.3", "255.255.255.255", "127.0.0.2", "1.2.3.255", " 1.2.3.4"})
            Check(!WiiDSLan::Parse(invalid).valid, "invalid peer parser accepted address");
        for (const char* valid : {"", "127.0.0.1", "10.0.0.1", "192.168.1.1", "172.16.0.2"})
            Check(WiiDSLan::Parse(valid).valid, "valid peer parser rejected address");
        Check(WiiDSLan::Parse(nullptr).IsLocal(), "unset environment no longer defaults local");
        const char* realIP = argc == 2 ? argv[1] : nullptr;
        Run("127.0.0.1", "", realIP);
        Run("127.0.0.1", "127.0.0.1", realIP);
        Run("127.0.0.1", "bad-host", realIP, "");
        if (realIP)
        {
            Run(realIP, realIP, "127.0.0.1");
            Run(realIP, "bad-host", "127.0.0.1", realIP);
        }
        Check(!setenv("WII_DS_PEER_IPV4", "bad-host", 1), "set malformed environment");
        Check(!Bridge::ConfigureAutomatic(&token, true, false), "invalid transport not rejected");
        Pump();
        Check(!Bridge::IsActive(&token), "invalid transport gained peer");
        { UDP probe("127.0.0.1", 7065); }
        Bridge::Release(&token);
        unsetenv("WII_DS_PEER_IPV4");
        std::printf("PASS %u POSIX LAN checks; physical two-device gameplay remains external testing\n", checks);
        return 0;
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "FAIL %s (errno=%d)\n", e.what(), errno);
        Bridge::Release(&token);
        return 1;
    }
}
