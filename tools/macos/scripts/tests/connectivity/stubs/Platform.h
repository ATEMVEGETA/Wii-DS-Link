#pragma once
#include <cstdlib>
#include <cstring>
#include <vector>
#include "types.h"
namespace melonDS::Platform {
enum class LogLevel { Debug, Info, Warn, Error };
template<class... A> void Log(LogLevel,const char*,A...) {}
inline void MP_Begin(void*) {}
inline void MP_End(void*) {}
inline std::vector<u8> SentPacket, IncomingPacket;
inline int MP_SendPacket(u8* data, int len, u64, void*)
{
    SentPacket.assign(data, data + len);
    return len;
}
template<class... A> int MP_SendCmd(A...) { return 0; }
template<class... A> int MP_SendReply(A...) { return 0; }
template<class... A> int MP_SendAck(A...) { return 0; }
inline int MP_RecvPacket(u8* data, u64* timestamp, void*)
{
    const auto len = IncomingPacket.size();
    if (len) std::memcpy(data, IncomingPacket.data(), len);
    IncomingPacket.clear();
    *timestamp = 0;
    return static_cast<int>(len);
}
template<class... A> int MP_RecvHostPacket(A...) { return 0; }
template<class... A> int MP_RecvReplies(A...) { return 0; }
}
