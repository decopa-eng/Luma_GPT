"""Build isolated weakened portable adapters and require exact assertion exits."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
platform = root / "firmware/components/platform/include"
contracts = root / "firmware/components/contracts/include"
render = root / "firmware/components/render/include"
relative = pathlib.Path("luma/platform/output_wire_driver.hpp")
original = (platform / relative).read_text()
mutants = [
    ("idle reset", "port_.idle_low_us()<350U", "port_.idle_low_us()<349U", 2),
    ("storage admission", "reserved_<storage_bytes()", "false", 55),
    ("resolution at admission", "!ws2812_v5_timing(hz_).ok() || port_.resolution_hz()!=hz_", "!ws2812_v5_timing(hz_).ok()", 40),
    ("partial handoff", "handed.accepted!=c.written", "false", 22),
    ("early completion", "!active_->wire || !final_handed_ || port_.verify_completion", "!active_->wire || port_.verify_completion", 27),
    ("unverified completion", "port_.verify_completion(native)!=Status::ok", "false", 30),
    ("unverified stop", "port_.verify_stop(native)!=Status::ok", "false", 24),
    ("stale native token", "native==active_->native", "native.epoch==active_->native.epoch", 64),
    ("revoked resources", "!active_->wire || !port_.resources_ready() || port_.resolution_hz()!=hz_", "!active_->wire || port_.resolution_hz()!=hz_", 42),
    ("changed resolution", "!active_->wire || !port_.resources_ready() || port_.resolution_hz()!=hz_", "!active_->wire || !port_.resources_ready()", 45),
    ("replayed upstream", "upstream.sequence<=last_upstream_sequence_", "!upstream.sequence", 62),
    ("short physical frame", "readiness!=Status::ok || codes.size()!=Pixels", "readiness!=Status::ok", 59),
    ("finish without verification", "!completion_verified_ || !active_->wire", "!active_->wire", 66),
]
for name, old, new, expected in mutants:
    assert original.count(old) == 1, name
    with tempfile.TemporaryDirectory() as directory:
        tmp = pathlib.Path(directory)
        header = tmp / relative
        header.parent.mkdir(parents=True)
        header.write_text(original.replace(old, new, 1))
        binary = tmp / "test"
        subprocess.run([compiler, "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                        "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Werror",
                        "-I", str(tmp), "-I", str(platform), "-I", str(contracts), "-I", str(render),
                        str(root / "tests/unit/output_driver_test.cpp"), "-o", str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=10)
        if result.returncode != expected:
            raise SystemExit(f"{name}: expected {expected}, got {result.returncode}")
        print(f"{name}: rejected at {expected}")
