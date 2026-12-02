"""Native post-extraction permission, signature and no-ROM launch checks."""
import json
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import tempfile


def verify_zip(archive: Path, report: Path) -> dict:
    if os.uname().sysname != "Darwin":
        raise RuntimeError("Archive extraction checks require native macOS")
    report.parent.mkdir(parents=True, exist_ok=True)
    result = {"passed": False, "archive": archive.name, "apps": [], "retailGameplayVerified": False}
    with tempfile.TemporaryDirectory(prefix="extracted-mac-package-") as temporary:
        root = Path(temporary)
        payload = root / "payload"
        payload.mkdir()
        subprocess.run(["/usr/bin/ditto", "-x", "-k", str(archive), str(payload)], check=True)
        for app in sorted(payload.rglob("*.app")):
            plist = plistlib.loads((app / "Contents/Info.plist").read_bytes())
            executable = app / "Contents/MacOS" / plist["CFBundleExecutable"]
            mode = executable.stat().st_mode & 0o777
            if not mode & 0o100 or not os.access(executable, os.X_OK):
                raise RuntimeError(f"Extracted executable lost its execute bit: {app.name}")
            for path in app.rglob("*"):
                if path.is_symlink() and (not path.exists() or not path.resolve().is_relative_to(app.resolve())):
                    raise RuntimeError(f"Extracted framework link is invalid: {path.name}")
            subprocess.run(["/usr/bin/codesign", "--verify", "--deep", "--strict", str(app)], check=True)
            profile = root / (app.stem + "-profile")
            profile.mkdir()
            (profile / "home").mkdir()
            (profile / "tmp").mkdir()
            if app.name == "Dolphin.app":
                # Dolphin deliberately ships Cocoa, not the offscreen plugin.
                smoke = Path(__file__).parent / "dolphin/smoke_dolphin.py"
                smoke_output = profile / "native-startup"
                subprocess.run([os.sys.executable, str(smoke), str(app), "--output", str(smoke_output)], check=True)
                result["apps"].append({"app": app.name, "mode": oct(mode), "signaturePassed": True,
                                       "extractedNoROMStartupPassed": True, "platform": "cocoa"})
                continue
            env = dict(os.environ, HOME=str(profile / "home"), TMPDIR=str(profile / "tmp"),
                       QT_QPA_PLATFORM="offscreen", SDL_AUDIODRIVER="dummy")
            launched = subprocess.run([str(executable), "--help"], cwd=profile, env=env,
                                      stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
            (report.parent / (archive.stem + "-" + app.stem + "-help.stderr.log")).write_bytes(launched.stderr)
            if launched.returncode != 0:
                raise RuntimeError(f"Extracted {app.name} help launch failed: {launched.returncode}")
            result["apps"].append({"app": app.name, "mode": oct(mode), "signaturePassed": True,
                                   "extractedHelpLaunchPassed": True})
        if not result["apps"]:
            raise RuntimeError("Archive contains no Mac application")
    result["passed"] = True
    report.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    return result
