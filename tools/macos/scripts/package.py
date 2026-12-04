#!/usr/bin/env python3
"""Package verified native Mac apps; no encryption or network upload here."""
from __future__ import annotations

import argparse
import fnmatch
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
from distribution import verify_zip

PINS = {
    "melonDS": "6d350d0ccf38eb645d9be0622d74a02fe47b7f42",
    "WiiOnly": "238261392af980fe1490fe6933c0039b842eb597",
    "Dolphin": "71029b92c500154d7978e3c45e771aad836960b8",
}
DEPENDENCIES = ("sdl2", "libarchive", "zstd", "faad2", "enet")
NOTICE_NAMES = ("LICENSE*", "LICENCE*", "COPYING*", "COPYRIGHT*", "NOTICE*", "PATENTS*")
FORBIDDEN_NAMES = {
    "melonds.toml", "dolphin.ini", "wiidsbridge.ini", "wiimotenew.ini",
    "gcpadnew.ini", "bios7.bin", "bios9.bin", "firmware.bin", "nand.bin",
    "keys.bin", "rfl_db.dat", "wii-ds-bridge.log", "wfcsettings.bin",
}
FORBIDDEN_SUFFIXES = {".nds", ".srl", ".sav", ".dsv", ".wad", ".iso", ".rvz", ".wbfs", ".pcap", ".pcapng", ".mii"}


def run(*args: str | Path) -> str:
    return subprocess.check_output([str(arg) for arg in args], text=True).strip()


def digest(path: Path) -> str:
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(block)
    return result.hexdigest()


def read_passed(path: Path) -> dict:
    value = json.loads(path.read_text(encoding="utf-8"))
    if value.get("passed") is not True:
        raise RuntimeError(f"Required audit/smoke did not pass: {path.name}")
    return value


def copy_tree(source: Path, destination: Path) -> None:
    if destination.exists():
        raise RuntimeError(f"Refusing to replace existing output: {destination.name}")
    shutil.copytree(source, destination, symlinks=True, ignore=shutil.ignore_patterns("__pycache__", "*.pyc", "*.pyo", ".DS_Store"))


def privacy_check(root: Path) -> None:
    for path in root.rglob("*"):
        relative = path.relative_to(root)
        if path.is_symlink():
            if not path.resolve(strict=True).is_relative_to(root.resolve()):
                raise RuntimeError(f"Escaping bundle symlink: {relative}")
            continue
        if not path.is_file():
            continue
        name = path.name.lower()
        if name in ("sdve41.ini", "sdvp41.ini"):
            raise RuntimeError(f"Obsolete Driver speed-hack GameINI in package: {relative}")
        if name == "approvedinis.json":
            approved = json.loads(path.read_text(encoding="utf-8"))
            if "SDVE41" in approved or "SDVP41" in approved:
                raise RuntimeError("Obsolete Driver speed-hack approvals in package")
        if name in FORBIDDEN_NAMES or path.suffix.lower() in FORBIDDEN_SUFFIXES or ".sav." in name:
            raise RuntimeError(f"Unexpected personal/game file in package: {relative}")
        if any(part.lower() in ("privateuser", "privatehome", "facelib") for part in relative.parts):
            raise RuntimeError(f"Private smoke profile found in package: {relative}")


def collect_homebrew_notices(destination: Path) -> dict:
    names = set(DEPENDENCIES)
    # brew deps is recursive by default; modern Homebrew rejects --recursive.
    names.update(run("brew", "deps", "--installed", *DEPENDENCIES).splitlines())
    report = {}
    destination.mkdir(parents=True)
    for name in sorted(filter(None, names)):
        prefix = Path(run("brew", "--prefix", name)).resolve()
        copied = 0
        for path in prefix.rglob("*"):
            if not path.is_file() or path.is_symlink():
                continue
            relative = path.relative_to(prefix)
            if len(relative.parts) > 7:
                continue
            if not any(fnmatch.fnmatch(path.name.upper(), pattern) for pattern in NOTICE_NAMES):
                continue
            target = destination / name / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)
            copied += 1
        report[name] = {"version": run("brew", "list", "--versions", name), "noticeFiles": copied}
    (destination / "DEPENDENCIES.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return report


def variant() -> str:
    value = os.environ.get("MELONDS_VARIANT", "Connectivity")
    if value not in ("Connectivity", "WiiOnly"):
        raise RuntimeError("Unexpected melonDS variant")
    return value


def component_folder(component: str) -> str:
    return "dolphin" if component == "Dolphin" else ("melonDS-wiionly" if variant() == "WiiOnly" else "melonDS")


def package_name(components: list[str], architecture: str) -> str:
    if components == ["Dolphin"]:
        return f"Dolphin-WiiDS-Link-macOS-{architecture}-lan-beta.5"
    if variant() == "WiiOnly":
        label = "Wii-DS-Link" if len(components) == 2 else "melonDS-WiiDS-Link"
        return f"{label}-macOS-{architecture}-lan-beta.5"
    label = "Wii-DS-Connectivity" if len(components) == 2 else "melonDS-Connectivity"
    return f"{label}-macOS-{architecture}-r4"


def collect_component_notices(workspace: Path, component: str, destination: Path) -> None:
    source = workspace / "sources" / component_folder(component)
    destination.mkdir(parents=True)
    if component == "Dolphin":
        supplied = workspace / "out/dolphin/LICENSES-Dolphin"
        if not supplied.is_dir():
            raise RuntimeError("Dolphin notices are missing")
        copy_tree(supplied, destination / "upstream")
        return
    shutil.copy2(source / "LICENSE", destination / "LICENSE-melonDS")
    notices = {
        "teakra": "src/teakra/LICENSE",
        "FatFs": "src/fatfs/LICENSE.txt",
        "blip-buf": "src/blip-buf/license.txt",
        "Dolphin-vendored": "src/dolphin/license_dolphin.txt",
        "tiny-AES": "src/tiny-AES-c/unlicense.txt",
        "InputConfig-illustrations.md": "src/frontend/qt_sdl/InputConfig/resources/LICENSE.md",
        "xxhash.h": "src/xxhash/xxhash.h",
        "toml.hpp": "src/frontend/qt_sdl/toml/toml.hpp",
    }
    for label, relative in notices.items():
        shutil.copy2(source / relative, destination / label)


def component_state(workspace: Path, component: str, architecture: str) -> dict:
    folder = workspace / "out" / component_folder(component)
    if component == "melonDS":
        audit = read_passed(folder / "BUNDLE-AUDIT.json")
        smoke = read_passed(folder / "SMOKE-TEST.json")
        build = json.loads((folder / "BUILD-INFO.json").read_text(encoding="utf-8"))
        executable = folder / "melonDS.app/Contents/MacOS/melonDS"
    else:
        audit = read_passed(folder / "DOLPHIN-BUNDLE-AUDIT.json")
        smoke = read_passed(folder / "smoke-report/report.json")
        executable = folder / "Dolphin.app/Contents/MacOS/DolphinQt"
        build = {}
    if audit.get("architecture") != architecture:
        raise RuntimeError(f"{component} audit architecture mismatch")
    source = workspace / "sources" / component_folder(component)
    revision = run("git", "-C", source, "rev-parse", "HEAD")
    expected = PINS["WiiOnly"] if component == "melonDS" and variant() == "WiiOnly" else PINS[component]
    if revision != expected:
        raise RuntimeError(f"{component} source revision mismatch")
    return {
        "sourceCommit": revision,
        "executableSHA256": digest(executable),
        "bundleAuditPassed": audit["passed"],
        "startupSmokePassed": smoke["passed"],
        "gameplayVerified": False,
        "sourceBuildInfo": build,
    }


def inventory(root: Path) -> list[dict]:
    result = []
    for path in sorted(root.rglob("*")):
        relative = path.relative_to(root).as_posix()
        if path.is_symlink():
            result.append({"path": relative, "type": "symlink", "target": os.readlink(path)})
        elif path.is_file():
            result.append({"path": relative, "type": "file", "bytes": path.stat().st_size, "sha256": digest(path)})
    return result


def create_package(args: argparse.Namespace, components: list[str], notices: Path, states: dict, downloads: Path) -> Path:
    name = package_name(components, args.architecture)
    stage = args.workspace / "out/package-stage" / name
    if stage.exists():
        raise RuntimeError(f"Package staging already exists: {name}")
    stage.mkdir(parents=True)
    for component in components:
        folder = "melonDS" if component == "melonDS" else "Dolphin"
        target = stage / folder
        target.mkdir()
        app_name = "melonDS.app" if component == "melonDS" else "Dolphin.app"
        app = args.workspace / "out" / component_folder(component) / app_name
        copy_tree(app, target / app_name)
        if component == "melonDS":
            (target / "portable").mkdir()
        else:
            (target / "portable.txt").touch()
    shutil.copy2(args.workspace / "TESTING.md", stage / "TESTING.md")
    shutil.copy2(args.workspace / "sources/melonDS/IR-SETUP.md", stage / "IR-SETUP.md")
    if "melonDS" in components and variant() == "Connectivity":
        shutil.copy2(args.workspace / "sources/melonDS/CONNECTIVITY.md", stage / "CONNECTIVITY.md")
    shutil.copy2(args.workspace / "LAN-TESTING.md", stage / "LAN-TESTING.md")
    copy_tree(notices, stage / "LICENSES")
    scripts = stage / "BUILD-SCRIPTS"
    scripts.mkdir()
    for component in components:
        helper = "melonDS" if component == "melonDS" else "dolphin"
        source_helpers = args.workspace / "scripts" / helper
        copy_tree(source_helpers, scripts / helper)
    if "Dolphin" in components and "melonDS" not in components:
        (scripts / "melonDS").mkdir()
        shutil.copy2(args.workspace / "scripts/melonDS/deploy.py", scripts / "melonDS/deploy.py")
    shutil.copy2(Path(__file__), scripts / "package.py")
    shutil.copy2(args.workspace / "scripts/distribution.py", scripts / "distribution.py")
    (scripts / "SOURCE-PINS.json").write_text(json.dumps(PINS, indent=2) + "\n")
    info = {
        "label": name,
        "experimental": True,
        "melonDSVariant": variant() if "melonDS" in components else None,
        "architecture": args.architecture,
        "minimumMacOS": args.minimum_os,
        "qtVersion": "6.8.3",
        "codeSigning": "Ad-hoc signed; not Developer ID signed/notarized.",
        "components": {component: states[component] for component in components},
        "retailGameplayVerified": False,
        "recordingPerformanceVerified": False,
        "limitations": [
            "Original upstream Intel macOS melonDS JIT is disabled.",
            "Dolphin uses Metal/OpenGL; Vulkan, built-in FFmpeg dumping and updater disabled.",
            "Two-PC LAN was reported working; several DS PCs at once is not retail-game certified.",
            "Connectivity r4 connections were reported working on Windows and Apple Silicon; fresh builds and Intel gameplay still need qualification.",
        ],
    }
    (stage / "BUILD-INFO.json").write_text(json.dumps(info, indent=2) + "\n", encoding="utf-8")
    privacy_check(stage)
    (stage / "MANIFEST.json").write_text(json.dumps(inventory(stage), indent=2) + "\n", encoding="utf-8")
    sums = [f"{digest(path)}  {path.relative_to(stage).as_posix()}" for path in sorted(stage.rglob("*")) if path.is_file() and not path.is_symlink()]
    (stage / "SHA256SUMS.txt").write_text("\n".join(sums) + "\n", encoding="utf-8")
    archive = downloads / (name + ".zip")
    if archive.exists():
        raise RuntimeError(f"Refusing to replace existing archive: {archive.name}")
    run("/usr/bin/ditto", "-c", "-k", "--sequesterRsrc", "--keepParent", stage, archive)
    verify_zip(archive, args.workspace / "out/archive-audits" / (name + ".json"))
    return archive


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--workspace", type=Path, required=True)
    parser.add_argument("--architecture", choices=("arm64", "x86_64"), required=True)
    parser.add_argument("--component", choices=("both", "melonDS", "Dolphin"), required=True)
    parser.add_argument("--minimum-os", default="15.0")
    parser.add_argument("--qt-root", type=Path, required=True)
    args = parser.parse_args()
    args.workspace = args.workspace.resolve(strict=True)
    if platform.system() != "Darwin" or platform.machine() != args.architecture:
        raise RuntimeError("Packaging must run on the matching native Mac runner")
    if run(args.qt_root / "bin/qmake", "-query", "QT_VERSION") != "6.8.3":
        raise RuntimeError("The pinned Qt SDK version is required")
    components = ["melonDS", "Dolphin"] if args.component == "both" else [args.component]
    required = "out/tests-wiionly/result.json" if variant() == "WiiOnly" else "out/tests/connectivity-result.json"
    read_passed(args.workspace / required)
    states = {component: component_state(args.workspace, component, args.architecture) for component in components}
    notices = args.workspace / ("out/package-notices-" + variant())
    if notices.exists():
        raise RuntimeError("Refusing to replace existing notices staging")
    shared = args.workspace / "scripts/licenses"
    if not shared.is_dir() or not any(shared.rglob("*")):
        raise RuntimeError("Missing pre-collected Qt dependency/license notices")
    copy_tree(shared, notices / "shared")
    for component in components:
        collect_component_notices(args.workspace, component, notices / component)
    collect_homebrew_notices(notices / "Homebrew")
    downloads = args.workspace / "out/downloads"
    downloads.mkdir(parents=True, exist_ok=True)
    archives = []
    for component in components:
        existing = downloads / (package_name([component], args.architecture) + ".zip")
        if component == "Dolphin" and existing.exists():
            archives.append(existing)
        else:
            archives.append(create_package(args, [component], notices, states, downloads))
    if len(components) == 2 and variant() == "WiiOnly":
        archives.append(create_package(args, components, notices, states, downloads))
    checksums = [f"{digest(path)}  {path.name}" for path in sorted(downloads.glob("*.zip"))]
    (downloads / "SHA256SUMS.txt").write_text("\n".join(checksums) + "\n", encoding="utf-8")
    print("MACOS_PACKAGES_READY", *(path.name for path in archives))


if __name__ == "__main__":
    main()
