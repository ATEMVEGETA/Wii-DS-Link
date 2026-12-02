#pragma once
#include "Wifi.h"
namespace melonDS {
class WifiAP {
    Wifi* Client;
public:
    WifiAP(Wifi* client,void*):Client(client) {}
    void Reset() {}
    void MSTimer() { (void)Client->GetMAC(); }
    int SendPacket(const u8*,int) { return 0; }
    int RecvPacket(u8*) { return 0; }
};
}
