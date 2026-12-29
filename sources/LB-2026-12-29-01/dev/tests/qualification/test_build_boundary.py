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
        ("target", "esp32s3", ["-DIDF_TARGET=esp32s3", "-DLUMA_BUILD_MODE=qualification"], "ADR0080: only explicit IDF_TARGET=esp32"),
        ("missing-target", "esp32", ["-DLUMA_BUILD_MODE=qualification"], "ADR0080: only explicit IDF_TARGET=esp32"),
        ("shared-directory", "shared", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification"], "separate build directory"),
        ("config-escape", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification", "-DSDKCONFIG=/tmp/other-config"], "SDKCONFIG must reside"),
        ("no-sdk-esp32", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification"], "Verified ESP-IDF installation required"),
        ("legacy-c3", "esp32c3", ["-DIDF_TARGET=esp32c3", "-DLUMA_BUILD_MODE=qualification"], "ADR0080: only explicit IDF_TARGET=esp32"),
        ("repro-invalid", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification", "-DLUMA_QUALIFICATION_REPRODUCIBLE=maybe"], "Unknown reproducibility experiment selection"),
        ("repro-newlib", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification", "-DLUMA_QUALIFICATION_LIBC=newlib", "-DLUMA_QUALIFICATION_REPRODUCIBLE=on"], "Reproducibility experiment requires canonical Picolibc"),
        ("repro-no-sdk", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification", "-DLUMA_QUALIFICATION_REPRODUCIBLE=on"], "Verified ESP-IDF installation required"),
        ("opt-invalid", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification", "-DLUMA_QUALIFICATION_OPTIMIZATION=lto"], "Unknown qualification optimization selection"),
        ("opt-no-repro", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification", "-DLUMA_QUALIFICATION_OPTIMIZATION=performance"], "Performance experiment requires reproducible Picolibc"),
        ("opt-newlib", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification", "-DLUMA_QUALIFICATION_LIBC=newlib", "-DLUMA_QUALIFICATION_OPTIMIZATION=performance"], "Performance experiment requires reproducible Picolibc"),
        ("opt-no-sdk", "esp32", ["-DIDF_TARGET=esp32", "-DLUMA_BUILD_MODE=qualification", "-DLUMA_QUALIFICATION_REPRODUCIBLE=on", "-DLUMA_QUALIFICATION_OPTIMIZATION=performance"], "Verified ESP-IDF installation required"),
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
        expected = "IDF_PATH required" if target == "esp32" else "invalid choice"
        if p.returncode != 2 or expected not in p.stderr or out.exists():
            raise AssertionError(f"runner {target}: {p.returncode}, {p.stderr}")
        print(f"runner {target}: rejected at {expected} before output creation")
    out = work / "runner-repro-newlib" / "esp32"
    p = subprocess.run([sys.executable, str(root / "tools/build_qualification.py"), "--target", "esp32",
                        "--output", str(out), "--source-commit", "0" * 40,
                        "--libc", "newlib", "--reproducible"], env=env, capture_output=True, text=True, timeout=30)
    if p.returncode != 2 or "reproducibility experiment requires Picolibc" not in p.stderr or out.exists():
        raise AssertionError(f"runner repro-newlib: {p.returncode}, {p.stderr}")
    print("runner repro-newlib: rejected before output creation")
    for name, options, expected in (
        ("opt-no-repro", ["--optimization", "performance"], "performance experiment requires reproducible Picolibc"),
        ("opt-no-sdk", ["--optimization", "performance", "--reproducible"], "IDF_PATH required"),
        ("opt-invalid", ["--optimization", "lto", "--reproducible"], "invalid choice"),
    ):
        out = work / ("runner-" + name) / "esp32"
        p = subprocess.run([sys.executable, str(root / "tools/build_qualification.py"), "--target", "esp32",
                            "--output", str(out), "--source-commit", "0" * 40, *options],
                           env=env, capture_output=True, text=True, timeout=30)
        if p.returncode != 2 or expected not in p.stderr or out.exists():
            raise AssertionError(f"runner {name}: {p.returncode}, {p.stderr}")
        print(f"runner {name}: rejected at {expected} before output creation")
print("21/21 actual build boundary negative checks")
