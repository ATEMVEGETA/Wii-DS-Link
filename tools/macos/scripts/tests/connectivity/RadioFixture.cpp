#include "NDS.h"
#include "Platform.h"
#include <iostream>
#include <vector>
#include <cstring>
using namespace melonDS;
using W=Wifi;
void Enable(NDS& n) { n.Wifi.SetPowerCnt(2);n.Wifi.Write(W::W_PowerUS,0);assert(n.Scheduled); }

static void SetUpRadio(NDS& n, WifiProfile profile, int rf, int channel)
{
    auto& header = n.SPI.FW.Data;
    header.RFChipType = rf;
    for (int i = 0; i < 14; ++i)
    {
        header.Type2Config.InitialRF56Values[i*6] = 0x22 + i;
        header.Type2Config.InitialRF56Values[i*6+2] = 5 << 2;
        header.Type2Config.InitialRF56Values[i*6+3] = 0x62 + i;
        header.Type2Config.InitialRF56Values[i*6+5] = 6 << 2;
        header.Type3Config.RFData1[i] = 0x22 + i;
        header.Type3Config.RFData2[i] = 0x62 + i;
    }
    auto& wifi = n.Wifi;
    wifi.RequestProfile(profile);
    wifi.Reset();
    Enable(n);
    const auto tune = [&](u16 index, u16 value) {
        wifi.Write(W::W_RFData1, rf == 3 ? (index << 8) | value : value);
        wifi.Write(W::W_RFData2, rf == 3 ? 5 : index << 2);
    };
    tune(rf == 3 ? 1 : 5, 0x21 + channel);
    tune(rf == 3 ? 2 : 6, 0x61 + channel);
    wifi.Write(W::W_RXBufBegin, 0x1000);
    wifi.Write(W::W_RXBufEnd, 0x1800);
    wifi.Write(W::W_RXBufWriteAddr, 0x800);
    wifi.Write(W::W_RXFilter, 1);
    wifi.Write(W::W_RXCnt, 0x8001);
}

static void MixedRadioBeacon()
{
    for (int rf : {2, 3}) for (auto profile : {WifiProfile::Legacy, WifiProfile::Ranger})
    {
        NDS tx, rx, offChannel;
        const auto other = profile == WifiProfile::Legacy ? WifiProfile::Ranger : WifiProfile::Legacy;
        SetUpRadio(tx, profile, rf, 7);
        SetUpRadio(rx, other, rf, 7);
        SetUpRadio(offChannel, WifiProfile::Ranger, rf, 1);
        u8 packet[52] {};
        packet[8] = 0x14;
        packet[10] = 40;
        packet[12] = 0x80;
        std::memset(packet + 16, 0xff, 6);
        packet[22] = packet[28] = 2;
        for (unsigned i = 0; i < sizeof(packet); i += 2)
            tx.Wifi.Write(0x4000 + i, packet[i] | (u16(packet[i+1]) << 8));
        Platform::SentPacket.clear();
        tx.Wifi.Write(W::W_TXSlotLoc1, 0x8000);
        tx.Wifi.Write(W::W_TXReqSet, 1);
        for (int i = 0; i < 256; ++i) tx.Tick();
        assert(Platform::SentPacket.size() == sizeof(packet) && Platform::SentPacket[9] == 7);
        Platform::IncomingPacket = Platform::SentPacket;
        for (int i = 0; i < 256; ++i) rx.Tick();
        assert(Platform::IncomingPacket.empty() && (rx.Wifi.Read(W::W_IF) & 1));
        Platform::IncomingPacket = Platform::SentPacket;
        for (int i = 0; i < 256; ++i) offChannel.Tick();
        assert(Platform::IncomingPacket.empty() && !(offChannel.Wifi.Read(W::W_IF) & (1 << 6)));
    }
    std::cout<<"PASS Legacy/Ranger beacon delivery both ways, RF2/RF3, Ranger rejects wrong channel\n";
}

int main() {
    for (const int rf : {2,3}) for (const int console : {0,1}) {
        NDS n;
        n.ConsoleType=console;
        n.SPI.FW.Data.RFChipType=rf;
        n.SPI.FW.Data.ConsoleType=console?Firmware::FirmwareConsoleType::DSi:Firmware::FirmwareConsoleType::DS;
        n.Wifi.Reset();
        assert(n.Wifi.GetProfile()==WifiProfile::Legacy);
        auto lastConfig=n.GetSavestateConfig();
        for (int i=0;i<20;++i) {
            const auto wanted=(i%2)?WifiProfile::Legacy:WifiProfile::Ranger;
            auto before=n.Target;
            Enable(n);
            n.Wifi.Write(W::W_MACAddr0,0x1234);
            n.Wifi.RequestProfile(wanted);
            assert(n.Wifi.GetProfile()!=wanted && n.Target==before);
            assert(n.Wifi.Read(W::W_MACAddr0)==0x1234);
            n.Tick();
            assert(n.Target==before && n.Scheduled);
            n.Wifi.Reset();
            assert(n.Wifi.GetProfile()==wanted && n.Timer && !n.Scheduled);
            assert(n.Registrations==n.Unregistrations+1);
            assert(n.Wifi.Read(W::W_MACAddr0)==0xffff);
            const auto config=n.GetSavestateConfig();
            assert(config!=lastConfig && (config&SC_WifiProfiles));
            assert(bool(config&SC_WifiRanger)==(wanted==WifiProfile::Ranger));
            lastConfig=config;
            Enable(n);
            n.Wifi.Write(W::W_MACAddr0,0xabc0+i);
            assert(n.Wifi.GetMAC()[0]==u8(0xabc0+i));
            n.Wifi.Write(W::W_USCountCnt,1);
            for(int tick=0;tick<260;++tick)n.Tick();
            assert(n.Wifi.Read(W::W_USCount0)==2080);
            Savestate save;
            n.Wifi.DoSavestate(&save);save.Finish();assert(!save.Error);
            std::vector<u8> data((u8*)save.Buffer(),(u8*)save.Buffer()+save.Length());
            n.Wifi.Write(W::W_MACAddr0,0);
            Savestate load(data.data(),u32(data.size()),false);
            n.Wifi.DoSavestate(&load);assert(!load.Error);
            assert(n.Wifi.Read(W::W_MACAddr0)==u16(0xabc0+i));
            assert(n.Wifi.Read(W::W_USCount0)==2080);
            n.Tick();assert(n.Wifi.Read(W::W_USCount0)==2088);
            n.Wifi.SetPowerCnt(0);assert(!n.Scheduled);
        }
    }
    std::cout<<"PASS 80 profile changes, deferred selection, timer ownership, RF2/RF3 and DS/DSi reset, per-mode savestate roundtrip\n";
    for (const auto profile : {WifiProfile::Legacy,WifiProfile::Ranger}) {
        NDS n;n.Wifi.RequestProfile(profile);n.Wifi.Reset();Enable(n);
        n.Wifi.Write(W::W_USCountCnt,1);n.Wifi.Write(W::W_USCompareCnt,1);
        n.Wifi.Write(W::W_USCount0,1064);
        n.Wifi.Write(W::W_USCompare0,1025);
        const bool immediate=(n.Wifi.Read(W::W_IF)&(1<<14))!=0;
        assert(immediate==(profile==WifiProfile::Legacy));
        n.Wifi.Write(W::W_IF,0xffff);
        n.Wifi.Write(W::W_USCompare0,2049);
        for(int tick=0;tick<128;++tick)n.Tick();
        assert(n.Wifi.Read(W::W_IF)&(1<<14));
    }
    std::cout<<"PASS legacy IR same-interval rearm retained; Ranger timing unchanged; future match works in both profiles\n";
    MixedRadioBeacon();
}
