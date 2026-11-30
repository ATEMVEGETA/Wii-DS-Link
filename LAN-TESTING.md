# Wii-DS LAN Test Pair

This LAN update is staged for testing only. The published beta.4 downloads
are unchanged; there is no new approved release yet.

LAN transport by [jetzeto](https://github.com/jetzeto), incorporated in the
public-source Dolphin and both public melonDS variants. It is not applied to
the private VEGETA/Playnite builds.

## Version Scope

- ATEMVEGETA/Dolphin: existing Wii-DS fork plus configurable LAN peer address.
- ATEMVEGETA/melonDS: Wii-only 1.1 source plus LAN; no nightly upgrade.
- ATEMVEGETA/melonDS-Connectivity: full connectivity features, pinned official
  nightly ff972523f8a70e877dd054439876c3c8c6b79197, plus LAN transport.
- This repository: coordinated setup, provenance and paired test packaging.

The first testing pair contains the nightly Connectivity melonDS and LAN-enabled
Dolphin. Passing that pair does not automatically certify every Wii-only game
flow; the shared LAN transport is also checked independently on the Wii-only source.

## Setup

Use a trusted private LAN. In Dolphin Settings > Wii, enable Connect to melonDS
and enter the melonDS machine's IPv4 address. It is saved for the next game launch.
On the melonDS machine, set WII_DS_PEER_IPV4 to the Dolphin machine's address
before starting melonDS and enable Connect to Dolphin in Wifi settings.

For example in PowerShell, from the melonDS test folder:

```powershell
$env:WII_DS_PEER_IPV4 = '192.168.1.20'
.\melonDS.exe
```

Use the real Dolphin address instead of the example. Allow the programs on the
private-network firewall. The DS listener uses UDP 7065-7080. There is no relay,
encryption, authentication, hostname resolution or IPv6 support.

For same-PC tests, clear Dolphin's address field and remove the environment
variable before restarting melonDS. Empty addresses retain loopback mode.

Test copied saves and ordinary in-game saves, not old savestates. First retest
IR/PocketWalker, B2/W2 saving, Ranger/Relocator, event cartridges, Union Room,
Wii transfers and ROM reload on one PC. Then test discovery, complete transfers,
saves and repeated reconnects over two devices. Report both exact build hashes.

No GitHub upload or replacement of the current release is authorized until the
maintainer confirms the connection regression and external LAN test results.
