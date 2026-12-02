#include "net/PacketDispatcher.h"
#include <array>
#include <cstdio>
#include <mutex>
#include <stdexcept>

namespace melonDS::Platform
{
struct Mutex { std::mutex Value; };
Mutex* Mutex_Create() { return new Mutex; }
void Mutex_Free(Mutex* mutex) { delete mutex; }
void Mutex_Lock(Mutex* mutex) { mutex->Value.lock(); }
void Mutex_Unlock(Mutex* mutex) { mutex->Value.unlock(); }
}

using namespace melonDS;
static void Check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }

int main()
{
    try
    {
        const auto all = InstanceMask::All();
        Check(all.Count() == 100 && !all.Test(-1) && !all.Test(100), "capacity and mask bounds");
        InstanceMask mask {};
        for (int slot : {0,15,16,31,32,63,64,98,99}) mask.Set(slot);
        Check(mask.Count() == 9 && all.Contains(mask) && mask.Intersects(all), "mask word boundaries");
        for (int slot : {0,15,16,31,32,63,64,98,99})
        {
            Check(mask.Test(slot), "mask missing slot");
            mask.Reset(slot);
            Check(!mask.Test(slot), "mask reset");
        }
        Check(!mask.Intersects(all) && mask.Contains(mask), "empty mask");
        mask.Set(-1); mask.Set(100); mask.Reset(-1); mask.Reset(100);
        Check(mask.Count() == 0, "invalid mask writes");

        PacketDispatcher dispatcher;
        for (int i = 0; i < kMaxLocalInstances; ++i) dispatcher.registerInstance(i);
        dispatcher.registerInstance(-1); dispatcher.registerInstance(kMaxLocalInstances);
        const std::array<unsigned char,4> packet {1,2,3,4};
        std::array<unsigned char,4> received {};
        dispatcher.sendPacket(nullptr,0,packet.data(),packet.size(),kMaxLocalInstances,all);
        for (int i = 0; i < kMaxLocalInstances; ++i)
        {
            int length = 0;
            Check(dispatcher.recvPacket(nullptr,nullptr,received.data(),&length,i) && length == 4 && received == packet,
                  "network broadcast missing an instance");
        }
        dispatcher.sendPacket(nullptr,0,packet.data(),packet.size(),99,all);
        for (int i = 0; i < kMaxLocalInstances; ++i)
        {
            int length = 0;
            Check(dispatcher.recvPacket(nullptr,nullptr,received.data(),&length,i) == (i != 99), "exclude high-slot sender");
        }
        mask.Set(16); mask.Set(64); mask.Set(99);
        dispatcher.sendPacket(nullptr,0,packet.data(),packet.size(),kMaxLocalInstances,mask);
        for (int i = 0; i < kMaxLocalInstances; ++i)
        {
            int length = 0;
            Check(dispatcher.recvPacket(nullptr,nullptr,received.data(),&length,i) == mask.Test(i), "targeted high-slot recipients");
        }
        dispatcher.sendPacket(nullptr,0,packet.data(),packet.size(),kMaxLocalInstances,all);
        dispatcher.clear();
        for (int i = 0; i < kMaxLocalInstances; ++i)
        {
            int length = 0;
            Check(!dispatcher.recvPacket(nullptr,nullptr,received.data(),&length,i), "clear all queues");
            dispatcher.unregisterInstance(i);
            Check(!dispatcher.recvPacket(nullptr,nullptr,received.data(),&length,i), "unregistered receiver");
        }
        dispatcher.unregisterInstance(-1); dispatcher.unregisterInstance(kMaxLocalInstances);
        dispatcher.sendPacket(nullptr,0,packet.data(),packet.size(),kMaxLocalInstances,all);
        std::puts("PASS: 100 network queues, mask boundaries 15/16,31/32,63/64,99; broadcast, selective delivery, sender exclusion, clear and invalid IDs.");
    }
    catch(const std::exception& error) { std::fprintf(stderr,"FAIL: %s\n",error.what()); return 1; }
}
