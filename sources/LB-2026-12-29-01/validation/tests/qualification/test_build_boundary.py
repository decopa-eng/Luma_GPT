"""Real CMake negative checks; no simulated SDK or claim of target build."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
env = dict(os.environ)
env.pop("IDF_PATH", None)
with tempfile.TemporaryDirectory(prefix="luma-qualification-") as tmp:
    work = Path(tmp)
    cases = [
        ("mode", "esp32", ["-DIDF_TARGET=esp32"], "Only explicit"),
        ("product", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=product"], "Only explicit"),
        ("target", "esp32s3", ["-DIDF_TARGET=esp32s3", "-DLUMA_BUILD_MODE=qualification"], "Explicit IDF_TARGET"),
        ("missing-target", "esp32", ["-DLUMA_BUILD_MODE=qualification"], "Explicit IDF_TARGET"),
        ("shared-directory", "shared", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification"], "separate build directory"),
        ("config-escape", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification", "-DSDKCONFIG=/tmp/other-config"], "SDKCONFIG must reside"),
        ("no-sdk-esp32", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification"], "Verified ESP-IDF installation required"),
        ("no-sdk-c3", "esp32c3", ["-DIDF_TARGET=esp32c3", "-DLUMA_BUILD_MODE=qualification"], "Verified ESP-IDF installation required"),
    ]
    for name, target, args, expected in cases:
        p = subprocess.run(["cmake", "-S", str(root / "firmware"), "-B", str(work / name / target), *args],
                           env=env, capture_output=True, text=True, timeout=30)
        if p.returncode == 0 or expected not in p.stderr:
            raise AssertionError(f"{name}: {p.returncode}, {p.stderr}")
        print(f"{name}: rejected at {expected}")
    for target in ("esp32", "esp32c3"):
        out = work / "runner" / target
        p = subprocess.run([sys.executable, str(root / "tools/build_qualification.py"), "--target", target,
                            "--output", str(out), "--source-commit", "0" * 40], env=env, capture_output=True, text=True, timeout=30)
        if p.returncode != 2 or "IDF_PATH required" not in p.stderr or out.exists():
            raise AssertionError(f"runner {target}: {p.returncode}, {p.stderr}")
        print(f"runner {target}: missing SDK rejected before output creation")
print("10/10 actual build boundary negative checks")
