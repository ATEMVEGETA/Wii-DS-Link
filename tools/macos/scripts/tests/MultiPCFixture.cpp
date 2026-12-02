// ROM-free tests of the production endpoint, association and round tables.
#include "Core/IOS/Network/WD/WiiDSBridgeMultiplayer.h"
#include "Core/IOS/Network/WD/WiiDSLanConfig.h"
#include <cstdio>
#include <stdexcept>

using namespace IOS::HLE::WD;
namespace
{
unsigned checks = 0;
void Check(bool ok, const char* message)
{
  ++checks;
  if (!ok) throw std::runtime_error(message);
}
std::array<u8, 6> Mac(u32 ip, u8 slot = 0)
{
  return {2, u8(ip >> 24), u8(ip >> 16), u8(ip >> 8), u8(ip), slot};
}
}
int main()
{
  try
  {
    Check(WiiDSLan::ParsePeers("").IsLocal(), "empty list not local");
    Check(WiiDSLan::ParsePeers(nullptr).IsLocal(), "unset list not local");
    Check(WiiDSLan::ParsePeers("127.0.0.1, 127.0.0.1").IsLocal(), "duplicate loopback");
    const auto list = WiiDSLan::ParsePeers(" 192.168.2.10,\t192.168.2.11, 192.168.2.10 ");
    Check(list.valid && !list.IsLocal() && list.addresses.size() == 3, "list/dedup/loopback");
    for (const char* bad : {",", "1.2.3.4,", ",1.2.3.4", "1.2.3.4,,2.3.4.5",
          "1.2.3.4;2.3.4.5", "1.2.3.4 2.3.4.5", "224.0.0.1", "192.168.2.999",
          "hostname", "0.0.0.0", "127.0.0.2", "1.2.3.04", "1.2.3.4:7065"})
      Check(!WiiDSLan::ParsePeers(bad).valid, "bad allow-list accepted");
    std::string maximum;
    for (unsigned i = 1; i <= 16; ++i)
      maximum += (i == 1 ? "" : ",") + std::string("192.168.2.") + std::to_string(i);
    Check(WiiDSLan::ParsePeers(maximum.c_str()).valid, "16 PCs rejected");
    maximum += ",192.168.2.17";
    Check(!WiiDSLan::ParsePeers(maximum.c_str()).valid, "unbounded PC list");

    const auto now = WiiDSBridgeClock::now();
    WiiDSBridgePeerTable peers;
    Check(!peers.Find(0), "empty slot treated as live peer");
    for (unsigned i = 0; i < 15; ++i)
    {
      const u32 ip = 0xc0a8020a + i;
      auto added = peers.Register(7065, "same-nonce P1 M2", true, now, true, ip);
      Check(added.peer && added.result == WiiDSBridgePeerTable::RegisterResult::Added,
            "same-port remote PCs collided");
      Check(added.peer->address == ip && peers.Find(7065, ip) == added.peer, "endpoint lookup");
      const auto associated = peers.Associate(*added.peer, Mac(ip));
      Check(associated.aid == i + 1 && associated.joined, "per-PC AID collision");
    }
    Check(!peers.Find(7065) && !peers.Find(7065, 0xc0a802ff), "foreign endpoint alias");
    auto local = peers.Register(7065, "local P1 M2", true, now, true);
    Check(local.peer && !peers.Associate(*local.peer, Mac(0x7f000001)).aid, "AID limit bypassed");
    Check(!peers.Register(7065, "extra P1 M2", true, now, true, 0xc0a802ee).peer,
          "peer table capacity bypassed");

    WiiDSBridgeRounds rounds;
    const auto round = rounds.Begin(0xfffe, peers, now);
    Check(round.has_value(), "round creation");
    for (unsigned i = 0; i < 14; ++i)
      Check(rounds.Receive(*round, *peers.Find(7065, 0xc0a8020a + i), {u8(i)}), "remote reply");
    Check(!rounds.TakeCompleted(now), "missing PC acknowledged");
    auto forged = *peers.Find(7065, 0xc0a80218);
    forged.address = 0xc0a802ff;
    Check(!rounds.Receive(*round, forged, {99}), "wrong IP fulfilled round");
    Check(rounds.Receive(*round, *peers.Find(7065, 0xc0a80218), {14}), "last remote reply");
    auto complete = rounds.TakeCompleted(now);
    Check(complete && !complete->FailureMask() && complete->Replies().size() == 15,
          "multi-PC round aggregate");

    const auto pending = rounds.Begin(6, peers, now);
    auto* departed = peers.Find(7065, 0xc0a8020b);
    const auto generation = departed->generation;
    rounds.RemovePeer(7065, generation, 0xc0a8020a);
    Check(!rounds.TakeCompleted(now), "wrong-IP removal completed round");
    rounds.RemovePeer(7065, generation, 0xc0a8020b);
    peers.Remove(7065, 0xc0a8020b);
    Check(peers.Find(7065, 0xc0a8020a)->client.associated, "departure removed other PC");
    auto replacement = peers.Register(7065, "new-nonce P1 M2", true, now, true, 0xc0a8020b);
    Check(replacement.peer && peers.Associate(*replacement.peer, Mac(0xc0a8020b)).aid == 2,
          "remote rejoin/AID reuse");
    Check(!rounds.Receive(*pending, *replacement.peer, {7}), "new session answered old round");
    Check(rounds.Receive(*pending, *peers.Find(7065, 0xc0a8020a), {8}), "remaining PC reply");
    complete = rounds.TakeCompleted(now);
    Check(complete && complete->FailureMask() == 4 && complete->Replies().size() == 1,
          "departed PC incorrectly successful");
    Check(peers.Register(7065, "new-nonce P1 M2", true, now, true, 0xc0a8020b).result ==
              WiiDSBridgePeerTable::RegisterResult::Unchanged, "heartbeat reset session");

    peers.Clear();
    Check(peers.Empty(), "table reset");
    Check(peers.Register(7065, "old", false, now, false, 0xc0a8020a).peer, "legacy peer");
    Check(!peers.Register(7065, "new M2", true, now, true, 0xc0a8020b).peer,
          "legacy isolation bypassed using same port on another PC");
    std::printf("PASS %u multi-PC parser/endpoint/AID/round/rejoin/isolation checks\n", checks);
    return 0;
  }
  catch (const std::exception& e)
  {
    std::fprintf(stderr, "FAIL %s\n", e.what());
    return 1;
  }
}
