#include "net/RadioIdentity.h"
#include <cstdio>
#include <set>
#include <stdexcept>

using namespace melonDS;
static void Check(bool value, const char* why) { if (!value) throw std::runtime_error(why); }
int main()
{
    try
    {
        RadioIdentityRegistry registry;
        RadioIdentityRegistry::MAC desired {0,9,0xBF,0xFF,0xFF,0xFF};
        std::set<RadioIdentityRegistry::MAC> unique;
        std::array<RadioIdentityRegistry::MAC,100> actual;
        for(int i=0;i<100;++i)
        {
            auto address=desired;
            Check(registry.Reserve(i,address),"MAC reservation");
            actual[i]=address;
            Check(unique.insert(address).second,"duplicate final MAC");
            Check(address[0]==0 && address[1]==9 && address[2]==0xBF,"changed manufacturer prefix");
            if(i==0) Check(address==desired,"changed non-colliding primary MAC");
            if(i==1) Check(address[3]==0 && address[4]==0 && address[5]==0,"24-bit carry/wrap");
            RadioIdentityRegistry::MAC reloaded {2,1,2,3,4,5};
            Check(registry.Reserve(i,reloaded) && reloaded==address,"MAC unstable across firmware reload");
        }
        auto invalid=desired;
        Check(!registry.Reserve(-1,invalid) && !registry.Reserve(100,invalid),"out-of-range IDs");
        registry.Release(64);
        auto recycled=desired;
        Check(registry.Reserve(64,recycled) && recycled==actual[64],"released identity not reclaimed");
        for(int i=0;i<100;++i) registry.Release(i);
        recycled=desired;
        Check(registry.Reserve(99,recycled) && recycled==desired,"clean shutdown/rejoin");
        std::puts("PASS: 100 unique final MACs, preserved prefix/primary, carry/wrap, stable firmware reload, release/rejoin and invalid IDs.");
    }
    catch(const std::exception& e) { std::fprintf(stderr,"FAIL: %s\n",e.what()); return 1; }
}
