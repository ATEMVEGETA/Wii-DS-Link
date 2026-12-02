#pragma once
#include <array>
#include "types.h"
namespace melonDS::WiiDSBridge {
inline bool IsEnabled(void*) { return false; }
inline bool IsDiscoverable(void*) { return false; }
inline bool IsActive(void*) { return false; }
inline bool SelectForTransmit(void*,const u8*,int) { return false; }
inline bool IsWiiFrame(void*,const u8*,int) { return false; }
inline void ResetRadio(void*) {}
inline u64 Generation(void*) { return 0; }
inline void NotifyAID(void*,u16,u8) {}
inline void NotifyAssociationResponse(void*,u16,u8) {}
inline void SetCommandAllowed(void*,bool) {}
inline std::array<u8,6> ParentBSSID(void*) { return {}; }
}
