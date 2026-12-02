# Native macOS Builds

The maintained macOS build workflow is part of Wii-DS-Link:
[Native macOS builds](../../.github/workflows/macos-native.yml).
Downloads remain in the corresponding emulator repositories and this package's
releases. The package contains normal Wii-only melonDS plus Dolphin;
Connectivity remains a separate application and download.

## Manual CI

Run the workflow from this repository's Actions tab. Choose native arm64 or
x86_64, then checks, both emulators, one emulator, or the separate PocketWalker
companion. The default checks mode runs transport and Connectivity fixtures
without compiling complete applications. Full builds use the same pinned
scripts and include dependency, signature, extraction and no-ROM startup checks.

Only public-repository standard macos-15/macOS-15-intel runners are used.
There are no paid runners, caches or Actions artifact uploads. The workflow
never publishes an emulator release automatically.

Results are encrypted using the public key in keys/build-public.pem. Before
the job finishes, a maintainer must create the unpublished draft
encrypted-build-RUN_ID-RUN_ATTEMPT in this repository, targeting the workflow's
full commit SHA. The CI token uploads only encrypted output to that draft.
Keep the matching private key outside Git; see [SEALING.md](scripts/SEALING.md).
Fork maintainers must use their own key pair to decrypt their results.

Run scripts from this directory. They expect sources/melonDS,
sources/melonDS-wiionly and sources/dolphin at the workflow-pinned commits.
For application installation and limitations, read [TESTING.md](TESTING.md)
and [LAN-TESTING.md](LAN-TESTING.md).
