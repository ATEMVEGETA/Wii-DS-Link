#!/usr/bin/env python3
"""Compile the actual radio sources against the existing ROM-free test doubles."""
from pathlib import Path
import shutil
import sys

source = Path(sys.argv[1])
output = Path(sys.argv[2])
fixtures = Path(__file__).parent / "connectivity"
output.mkdir(parents=True, exist_ok=True)
for name in ("Wifi.cpp", "Wifi.h", "WifiLegacy.cpp", "WifiLegacy.h", "WifiRanger.cpp", "WifiRanger.h", "WifiBackend.h", "types.h", "Savestate.cpp", "Savestate.h", "WiiDSNativeMPRound.h"):
    shutil.copy2(source / "src" / name, output / name)
shutil.copytree(fixtures / "stubs", output, dirs_exist_ok=True)
stub = output / "NDS.h"
stub.write_text(stub.read_text().replace("DS, DSLite, DSi", "DS, DSLite, DSi, iQueDS, iQueDSLite"))
shutil.copy2(fixtures / "RadioFixture.cpp", output / "RadioFixture.cpp")
nds = (source / "src/NDS.cpp").read_text()
start = nds.index("u32 NDS::GetSavestateConfig()")
end = nds.index("bool NDS::DoSavestate(", start)
(output / "ConfigWord.cpp").write_text('#include "NDS.h"\nnamespace melonDS {\n' + nds[start:end] + '\n}\n')
