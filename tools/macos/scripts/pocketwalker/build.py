#!/usr/bin/env python3
"""Package the public ATEMVEGETA custom PocketWalker as a native Mac test app."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import platform
import plistlib
import shutil
import subprocess
import tempfile
import time

PIN = "769db178637dc0cc052e3ec16c5c4d8173a6d47c"


def run(*args):
    return subprocess.check_output([str(arg) for arg in args], text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--workspace", type=Path, required=True)
    parser.add_argument("--qt-root", type=Path, required=True)
    parser.add_argument("--arch", choices=("arm64", "x86_64"), required=True)
    args = parser.parse_args()
    root = args.workspace.resolve(strict=True)
    source = root / "sources/pocketwalker"
    if platform.system() != "Darwin" or platform.machine() != args.arch:
        raise RuntimeError("Matching native Mac runner required")
    if run("git", "-C", source, "rev-parse", "HEAD") != PIN or run("git", "-C", source, "status", "--porcelain"):
        raise RuntimeError("Unexpected public PocketWalker source")
    build = root / "build/pocketwalker"
    minimum = os.environ.get("MACOSX_DEPLOYMENT_TARGET", "15.0")
    run("cmake", "-S", source / "desktop", "-B", build,
        "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_POLICY_VERSION_MINIMUM=3.5",
        "-DCMAKE_PREFIX_PATH=" + str(args.qt_root),
        "-DCMAKE_OSX_ARCHITECTURES=" + args.arch,
        "-DCMAKE_OSX_DEPLOYMENT_TARGET=" + minimum)
    subprocess.run(["cmake", "--build", str(build), "--parallel", "2"], check=True)
    label = "PocketWalker-Custom-v0.53.0-macOS-" + args.arch + "-test"
    stage = root / "out/pocketwalker" / label
    stage.mkdir(parents=True)
    app = stage / "PocketWalker.app"
    binary = app / "Contents/MacOS/pocketwalker"
    binary.parent.mkdir(parents=True)
    (app / "Contents/Resources").mkdir()
    shutil.copy2(build / "release/pocketwalker", binary)
    info = {
        "CFBundleExecutable": "pocketwalker", "CFBundleName": "PocketWalker",
        "CFBundleDisplayName": "PocketWalker Custom", "CFBundleIdentifier": "org.wiidslink.pocketwalker.custom.test",
        "CFBundlePackageType": "APPL", "CFBundleVersion": "0.53.0",
        "CFBundleShortVersionString": "0.53.0", "LSMinimumSystemVersion": minimum,
        "NSHighResolutionCapable": True,
        "NSLocalNetworkUsageDescription": "Connect to melonDS on this Mac or your local network.",
    }
    (app / "Contents/Info.plist").write_bytes(plistlib.dumps(info))
    run(args.qt_root / "bin/macdeployqt", app, "-always-overwrite", "-verbose=1")
    plugin = app / "Contents/PlugIns/platforms/libqoffscreen.dylib"
    shutil.copy2(args.qt_root / "plugins/platforms/libqoffscreen.dylib", plugin)
    spec = importlib.util.spec_from_file_location("closure", root / "scripts/melonDS/deploy.py")
    closure = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(closure)
    closure.Closure(app, args.qt_root, args.arch, executable="pocketwalker").apply()
    entitlements = root / "scripts/melonDS/entitlements.plist"
    closure.sign(app, entitlements)
    audit = root / "out/pocketwalker/AUDIT.json"
    run("python3", root / "scripts/dolphin/audit_bundle.py", app,
        "--arch", args.arch, "--minimum", minimum, "--output", audit)
    # No ROM, no existing profile, and only the child started by this test is stopped.
    with tempfile.TemporaryDirectory(prefix="pocketwalker-smoke-") as temporary:
        env = dict(os.environ, HOME=temporary, TMPDIR=temporary, QT_QPA_PLATFORM="offscreen")
        log = root / "out/logs/pocketwalker-startup.log"
        with log.open("w") as stream:
            child = subprocess.Popen([str(binary)], cwd=temporary, env=env, stdout=stream, stderr=stream)
            try:
                time.sleep(6)
                if child.poll() is not None:
                    raise RuntimeError("PocketWalker exited during no-ROM startup check")
            finally:
                if child.poll() is None:
                    child.terminate()
                    try:
                        child.wait(timeout=10)
                    except subprocess.TimeoutExpired:
                        child.kill()
                        child.wait()
    licenses = stage / "LICENSES"
    shutil.copytree(root / "scripts/licenses", licenses / "Qt")
    shutil.copy2(source / "LICENSE", licenses / "PocketWalker-GPL-3.0.txt")
    shutil.copy2(source / "external/json/LICENSE.MIT", licenses / "nlohmann-json-MIT.txt")
    shutil.copy2(source / "external/argparse/LICENSE", licenses / "argparse-MIT.txt")
    helpers = stage / "BUILD-SCRIPTS"
    helpers.mkdir()
    shutil.copy2(__file__, helpers / "build.py")
    shutil.copy2(root / "scripts/melonDS/deploy.py", helpers / "deploy.py")
    shutil.copy2(root / "scripts/dolphin/audit_bundle.py", helpers / "audit_bundle.py")
    metadata = {"source": "https://github.com/ATEMVEGETA/PocketWalker", "commit": PIN,
                "architecture": args.arch, "minimumMacOS": minimum,
                "startupCheckPassed": True, "retailGameplayVerified": False,
                "signing": "Ad-hoc; not notarized", "customPwsavSupport": True,
                "baseCustomVersion": "0.53.0"}
    (stage / "BUILD-INFO.json").write_text(json.dumps(metadata, indent=2) + "\n")
    launcher = stage / "Start PocketWalker.command"
    launcher.write_text('#!/bin/bash\nset -e\ncd -- "$(dirname -- "$0")"\nexec ./PocketWalker.app/Contents/MacOS/pocketwalker "$@"\n')
    launcher.chmod(0o755)
    shutil.copy2(source / "MACOS-TESTING.md", stage / "README.md")
    sums = [f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.relative_to(stage).as_posix()}"
            for path in sorted(stage.rglob("*")) if path.is_file() and not path.is_symlink()]
    (stage / "SHA256SUMS.txt").write_text("\n".join(sums) + "\n")
    downloads = root / "out/downloads"
    downloads.mkdir(parents=True, exist_ok=True)
    archive = downloads / (label + ".zip")
    run("/usr/bin/ditto", "-c", "-k", "--sequesterRsrc", "--keepParent", stage, archive)
    distribution_spec = importlib.util.spec_from_file_location("distribution", root / "scripts/distribution.py")
    distribution = importlib.util.module_from_spec(distribution_spec)
    distribution_spec.loader.exec_module(distribution)
    distribution.verify_zip(archive, root / "out/pocketwalker/EXTRACTED-ARCHIVE-AUDIT.json")
    (downloads / "SHA256SUMS.txt").write_text(hashlib.sha256(archive.read_bytes()).hexdigest() + "  " + archive.name + "\n")
    print("POCKETWALKER_MAC_READY=" + str(archive))


if __name__ == "__main__":
    main()
