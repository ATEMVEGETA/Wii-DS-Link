#pragma once
#include <cassert>
#include <initializer_list>
#include "Wifi.h"

#define MakeEventThunk(Type, Method) +[](void* self, melonDS::u32 arg) { static_cast<Type*>(self)->Method(arg); }
namespace melonDS {
constexpr int Event_Wifi=0, IRQ_Wifi=1;
struct Firmware {
    enum class FirmwareConsoleType { DS, DSLite, DSi };
    struct Header {
        u8 RFChipType=2;
        FirmwareConsoleType ConsoleType=FirmwareConsoleType::DS;
        struct { u8 RFIndex1=1, RFIndex2=2, RFData1[14]{}, RFData2[14]{}; } Type3Config;
        struct { u8 InitialRF56Values[84]{}; } Type2Config;
    } Data;
    const Header& GetHeader() const { return Data; }
};
struct NDS {
    using Callback=void(*)(void*,u32);
    void* UserData=nullptr;
    int ConsoleType=0;
    struct { Firmware FW; const Firmware& GetFirmware() const { return FW; } } SPI;
    void* Target=nullptr;
    Callback Timer=nullptr;
    bool Scheduled=false;
    int Registrations=0, Unregistrations=0, IRQs=0, Ticks=0;
    melonDS::Wifi Wifi;
    NDS():Wifi(*this) { UserData=this; }
    void RegisterEventFuncs(int,void* target,std::initializer_list<Callback> callbacks) {
        assert(Target==nullptr && callbacks.size()==1);
        Target=target;Timer=*callbacks.begin();++Registrations;
    }
    void UnregisterEventFuncs(int) { assert(Target);Target=nullptr;Timer=nullptr;++Unregistrations; }
    void ScheduleEvent(int,bool,int,u32,u32) { Scheduled=true; }
    void CancelEvent(int) { Scheduled=false; }
    void SetIRQ(int,int) { ++IRQs; }
    void Tick() { assert(Scheduled && Timer && Target);auto callback=Timer;auto target=Target;Scheduled=false;callback(target,0);++Ticks; }
    u32 GetSavestateConfig();
};
}
