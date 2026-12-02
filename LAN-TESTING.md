# Wii-DS LAN Test Pair

This guide covers the public beta.5 LAN packages and Connectivity r3. Previous
beta.4 assets remain available for rollback. The maintainer approved publication
after local tests and an external tester's successful two-PC Wii-DS link.

LAN transport by [jetzeto](https://github.com/jetzeto), incorporated in the
public-source Dolphin and both public melonDS variants. It is not applied to
the private VEGETA/Playnite builds.

## Version Scope

- ATEMVEGETA/Dolphin: existing Wii-DS fork plus a saved LAN PC allow-list.
- ATEMVEGETA/melonDS: Wii-only 1.1 source plus LAN; no nightly upgrade.
- ATEMVEGETA/melonDS-Connectivity: full connectivity features, pinned official
  nightly ff972523f8a70e877dd054439876c3c8c6b79197, plus LAN transport.
- This repository: coordinated setup, provenance and paired test packaging.

The first testing pair contains the nightly Connectivity melonDS and LAN-enabled
Dolphin. Passing that pair does not automatically certify every Wii-only game
flow; the shared LAN transport is also checked independently on the Wii-only source.

## Setup

Stop emulation before changing connection settings. No external launcher is needed.

1. In Dolphin Configuration > Wii > Misc Settings, enable **Connect to melonDS**.
   Enter the IPv4 addresses of the PCs running melonDS in **melonDS PCs (IPv4)**,
   separated by commas. Example: `192.168.1.21, 192.168.1.22`. The list saves when
   the field loses focus and applies to the next Wii game launch.
2. On each DS PC, open melonDS Config > Wifi settings, enable **Connect to Dolphin**,
   and enter the Wii PC's address in **Dolphin IPv4 address**. Click OK. This setting
   belongs to that DS instance; configure existing additional instances too.
3. Start the games and use their normal in-game connection screens. Either
   emulator may be opened first. Keep both emulators at normal speed while testing.

Use the PCs' actual addresses, not these examples. Same-PC DS clients remain
available alongside the listed PCs. Leave both address fields empty for the
original loopback-only setup. A deliberately saved empty address overrides an old
`WII_DS_PEER_IPV4` launcher value; an absent setting can still migrate that value.

Dolphin tracks each remote DS by IP, UDP port and session generation. Different
PCs may use the same DS listener port. LAN-mode melonDS derives a temporary radio
MAC from its routed local IPv4 and listener slot, preventing copied firmware on
different PCs from creating duplicate clients. The configured firmware MAC and
the non-LAN radio policy are not edited. Native limits remain: 15 associated DS
clients across all PCs, and the Wii game's own player limit (often lower).

Use a trusted private LAN. Allow both applications through the private-network
firewall. DS listeners use UDP 7065-7080; Dolphin uses an OS-assigned UDP port,
so prefer an application firewall rule. No router port forwarding is required.
There is no relay, encryption, authentication, hostname resolution or IPv6 support.

Test copied saves and ordinary in-game saves, not old savestates. First retest
IR/PocketWalker, B2/W2 saving, Ranger/Relocator, event cartridges, Union Room,
Wii transfers and ROM reload on one PC. Then test discovery, complete transfers,
saves and repeated reconnects over two devices. Report both exact build hashes.

For multi-PC tests, also connect clients from two different DS PCs at once,
disconnect one participant, verify the other remains correctly identified, then
rejoin. Include a same-PC DS client when the game supports enough players.
Confirm settings survive closing/reopening both emulators, and that clearing
the addresses restores same-PC-only discovery. Real multi-PC gameplay is pending;
passing native endpoint tests alone does not certify it.

Confirmed physical LAN coverage is one Dolphin PC and one melonDS PC, not
several DS computers joining simultaneously. The latter remains experimental
until a full transfer/gameplay/save/rejoin test is reported for that layout.
