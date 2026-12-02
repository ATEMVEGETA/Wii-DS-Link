#include "IRTransport.h"
#include "WifiProfileSelection.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <thread>
#include <enet/enet.h>
using namespace melonDS;
using Clock = std::chrono::steady_clock;
static void Check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
static u16 FreePort(ENetSocketType type)
{
    auto socket = enet_socket_create(type);
    Check(socket != ENET_SOCKET_NULL, "port probe create");
    ENetAddress address {};
    enet_address_set_host_ip(&address, "127.0.0.1");
    Check(enet_socket_bind(socket, &address) == 0, "port probe bind");
    Check(enet_socket_get_address(socket, &address) == 0, "port probe address");
    enet_socket_destroy(socket);
    return address.port;
}
static void Local()
{
    std::array<std::unique_ptr<IRTransport>, 100> ir;
    for (int i = 99; i >= 0; --i) { IRSettings cfg; cfg.LocalSlot=i; ir[i]=std::make_unique<IRTransport>(cfg); }
    char data[255] {};
    for (int round=0;round<100;++round)
    {
        for (int i=0;i<100;++i) { char packet[2]={(char)i,(char)round}; Check(ir[i]->Send(packet,2)==2,"local send"); }
        for (int i=0;i<100;++i) Check(ir[i]->Receive(data,sizeof(data))==2 && (unsigned char)data[0]==(i^1) && (unsigned char)data[1]==round,"50 IR pair isolation");
    }
    for(int i=0;i<32;++i) Check(ir[0]->Send("a",1)==1,"bounded queue accepts");
    Check(ir[0]->Send("b",1)==0,"bounded queue rejects overflow");
    ir[0].reset();
    Check(ir[1]->Receive(data,sizeof(data))==0,"reset discards stale peer data");
    IRSettings cfg; cfg.LocalSlot=0; ir[0]=std::make_unique<IRTransport>(cfg);
    Check(ir[1]->Send("r",1)==1 && ir[0]->Receive(data,sizeof(data))==1 && data[0]=='r',"reset rejoin stable slot");
    Check(ir[0]->Send(data,137)==0 && ir[0]->Send(nullptr,2)==0,"invalid packet rejected");
    std::puts("PASS 100 local IR endpoints, 50 isolated pairs, bounded queues, reset/rejoin");
}
static void Network(IRMode mode)
{
    IRSettings server; server.Mode=mode; server.SelfPort=FreePort(mode==IRMode::TCP ? ENET_SOCKET_TYPE_STREAM : ENET_SOCKET_TYPE_DATAGRAM);
    IRTransport host(server);
    char data[255] {};
    auto start=Clock::now();
    for(int i=0;i<1000;++i) Check(host.Receive(data,sizeof(data))==0,"no peer data");
    Check(Clock::now()-start<std::chrono::milliseconds(500),"absent PocketWalker must not stall");
    IRSettings client=server; client.Server=false; client.HostPort=server.SelfPort;
    for(int round=0;round<2;++round)
    {
        IRTransport peer(client);
        bool sent=false, received=false;
        const auto deadline=Clock::now()+std::chrono::seconds(6);
        while(Clock::now()<deadline && !received)
        {
            peer.Receive(data,sizeof(data));
            if(!sent) sent=peer.Send("hello",5)==5;
            const int len=host.Receive(data,sizeof(data));
            if(len) {Check(len==5 && !std::memcmp(data,"hello",5),"network content"); received=true;}
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(received,"late client connection/reconnection");
        Check(host.Send("reply",5)==5,"network reply send");
        received=false;
        while(Clock::now()<deadline && !received)
        {
            host.Receive(data,sizeof(data));
            const int len=peer.Receive(data,sizeof(data));
            if(len) {Check(len==5 && !std::memcmp(data,"reply",5),"network reply content");received=true;}
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(received,"network reply delivery");
    }
    std::puts(mode==IRMode::TCP ? "PASS TCP absent-peer, late connection, duplex, reconnect" : "PASS ENet absent-peer, late connection, duplex, reconnect");
}
static void Wifi()
{
    for (const char* code : {"ARGE", "YP2J", "B3RP", "ADAE", "APAE", "CPUE", "IPKE", "IPGE"})
        Check(WifiProfileForGameCode(code) == WifiProfile::Ranger, "Ranger and recipient ROM IDs");
    for (const char* code : {"", "IRDE", "IRBO", "Y8CE", "Y8PE", "Y6OE"})
        Check(WifiProfileForGameCode(code) == WifiProfile::Legacy, "firmware and other carts stay Legacy");
    std::puts("PASS Wi-Fi profile selection is independent of other instances");
}
int main()
{
    try
    {
        Check(enet_initialize()==0,"ENet initialize");
        Wifi(); Local(); Network(IRMode::TCP); Network(IRMode::ENet);
        IRSettings settings; settings.Mode=IRMode::Serial; settings.SerialPath="COM65535";
        IRTransport absent(settings); char data[255]; const auto start=Clock::now();
        for(int i=0;i<1000;++i) Check(!absent.Receive(data,sizeof(data)),"missing serial device");
        Check(Clock::now()-start<std::chrono::milliseconds(500),"missing serial device nonblocking");
        std::puts("PASS absent serial adapter fails without blocking (hardware not tested)");
        enet_deinitialize();
        return 0;
    }
    catch(const std::exception& e) { std::fprintf(stderr,"FAIL %s\n",e.what()); return 1; }
}
