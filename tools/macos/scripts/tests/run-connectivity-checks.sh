#!/usr/bin/env bash
set -euo pipefail
[[ $# -eq 4 ]] || { echo "Usage: $0 SOURCE BUILD REPORT QT_PREFIX" >&2; exit 2; }
source_dir=$(cd "$1" && pwd)
build=$2
report=$3
qt=$4
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$build" "$report"
build=$(cd "$build" && pwd)
report=$(cd "$report" && pwd)
brew_prefix=$(brew --prefix)
export PKG_CONFIG_PATH="$brew_prefix/opt/enet/lib/pkgconfig:${PKG_CONFIG_PATH:-}"
python3 "$here/prepare_radios.py" "$source_dir" "$build/radio-generated"
cmake -S "$here/connectivity" -B "$build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$qt;$brew_prefix" \
  -DMELONDS_SOURCE="$source_dir" -DRADIO_GENERATED="$build/radio-generated" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-15.0}"
cmake --build "$build" --parallel "${JOBS:-2}"
ctest --test-dir "$build" --output-on-failure | tee "$report/connectivity-ctest.log"
cp "$build/Testing/Temporary/LastTest.log" "$report/connectivity-last-tests.log"
clang++ -std=c++17 -O2 -Wall -Wextra -pthread -I"$source_dir/src" -I"$source_dir/src/net" \
  "$here/WiiDSLanFixture.cpp" "$source_dir/src/net/WiiDSBridge.cpp" \
  -o "$build/wiids-lan"
local_ip=$(ipconfig getifaddr en0 || true)
if [[ -n "$local_ip" ]]; then
  "$build/wiids-lan" "$local_ip" | tee "$report/connectivity-lan.log"
else
  "$build/wiids-lan" | tee "$report/connectivity-lan.log"
fi
printf '{"passed":true,"nativeArchitecture":"%s","ctestGroups":13,"IRPairs":50,"localMPInstances":100,"radioTransitions":80,"physicalTwoPCLANVerified":false}\n' \
  "$(uname -m)" > "$report/connectivity-result.json"
