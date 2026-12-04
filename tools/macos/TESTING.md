# Native macOS Wii-DS and Connectivity Beta

Read `BUILD-INFO.json` for the exact component commits, variant and architecture.
Use arm64 on Apple silicon and x86_64 on Intel. The minimum macOS is 15.0.
The Connectivity r4 package includes the pinned nightly core, automatic
firmware/game radio selection and IR/Ranger/Event compatibility. The separate
Wii-only melonDS beta.5 retains its 1.1 core and
does not add the Connectivity IR menu.

## Install

Transfer the ZIP unopened. Extract the entire package ON THE MAC, not Windows,
so Unix executable permissions and framework symlinks survive. Keep its folder
layout, including melonDS's adjacent `portable` folder and Dolphin's `portable.txt`.
Use a normal writable folder, not a read-only image or protected system directory.
No Qt, Homebrew, Xcode or Wine installation is needed to RUN these applications.

The apps are ad-hoc signed, not Apple Developer-ID signed/notarized. If prompted,
use Apple's normal Privacy & Security > Open Anyway flow only for a trusted,
checksum-verified download. Do not disable Gatekeeper globally. Allow Local
Network access for both apps when macOS asks.

No game ROMs, BIOS, firmware, NAND, Miis, personal settings or saves are supplied.
Use your own material and copied saves. Do not transfer Windows graphics settings,
absolute Windows paths, DLLs or launch scripts into the Mac profile. Never let
two running consoles write to one save, and never interrupt an active save.

## Wii-DS Link: Same Mac or LAN

1. Stop the melonDS game. In Config > Wifi settings, enable Connect to Dolphin.
2. With no Wii game running, enable Connect to melonDS in Dolphin Configuration > Wii.
3. For the same Mac, leave both IPv4 fields empty. For LAN, put Dolphin's PC
   address in each DS instance's Dolphin IPv4 address field. In Dolphin, list
   the DS PCs' addresses, separated by commas, in melonDS PCs (IPv4).
4. Start the games in either order and use their normal in-game connection screens.
   Test the full operation, normal saves, disconnect/reopen and reconnect.

Read [LAN-TESTING.md](LAN-TESTING.md) for examples and firewall rules. DS listeners
use UDP 7065-7080; Dolphin uses an OS-assigned UDP port. No external launcher or
router forwarding is needed. This is separate from IR and DS Host/Join LAN game.

## PocketWalker and B2/W2 IR: Connectivity Only

Read [IR-SETUP.md](IR-SETUP.md) before choosing connection modes.

- B2/W2 windows in one process: launch a new instance from melonDS's Multiplayer
  menu and use Compatibility in BOTH windows. Adjacent slots pair as 1/2, 3/4, etc.
- External PocketWalker: melonDS TCP Server, listening port 8081; PocketWalker
  Settings > IR Client, host 127.0.0.1 and port 8081. For another computer, use the
  DS server's private IPv4. Do not use Compatibility or UDP for PocketWalker.
- The custom ATEMVEGETA PocketWalker supports `.pwsav` state/EEPROM/RTC containers;
  the old upstream companion used raw `.sav` files. Renaming is not conversion.
  The new custom Mac companion is a separate test candidate, not bundled here.
- For Events, set the required DS date/time inside melonDS. RunAsDate is Windows-only;
  do not change the Mac's system clock. Use normal saves, not old 1.1 savestates.

## Test Status and Limits

The maintainer reports the Connectivity r4 connection regression tests passing
on Windows x64 and an M1 Mac, including Ranger and Relocator. The distributed
app contents are unchanged from those validated builds; the internal title
still says Connectivity Relocator test 2. Intel retail gameplay is not confirmed.
See [CONNECTIVITY.md](https://github.com/ATEMVEGETA/melonDS-Connectivity/blob/v1.1-connectivity-r4/CONNECTIVITY.md)
for the firmware/Download Play radio selection rules.

The maintainer reported the prior arm64 Mac RC1 local connections working after
extracting the ZIP on the Mac. An external tester confirmed a two-PC Wii-DS LAN
link with one Dolphin PC and one DS PC. These are not fresh game certifications
of every updated asset, Intel host, region, performance or multi-DS-PC layout.
Several DS computers simultaneously has native transport coverage but remains
unverified in retail-game tests. The native limit is 15 associated DS clients;
each game imposes its own lower limits where applicable.

Current native build, archive, permission/signature, no-ROM startup and transport
checks are recorded with the download. They do not prove full-speed retail
gameplay, every save transfer, or recording performance. Intel melonDS uses the
source base's interpreter-only configuration. Dolphin uses Metal/OpenGL; Vulkan,
built-in FFmpeg dumping and updater are disabled in these Mac packages.

Start with one DS + Dolphin or one DS pair, especially on an 8-GB MacBook.
Report chip, macOS version, package/commit, game regions, operation, successful
saves, repeated attempts and same-Mac versus LAN. Keep the original save backups.
