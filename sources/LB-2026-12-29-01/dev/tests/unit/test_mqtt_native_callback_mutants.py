#!/usr/bin/env python3
"""Isolated compiler-built adversarial mutations of the actual receive owner.

This script does not alter the checkout. It checks exact assertion failures,
not just a nonzero program exit. The fixture models synchronous callbacks;
it does not qualify SDK callbacks, real transport quiescence or hardware.
"""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
HEADER = ROOT / "firmware/main/mqtt_native_receive.hpp"
TEST = ROOT / "firmware/main/tests/mqtt_native_callback_reentrancy_test.cpp"
CONTRACTS = ROOT / "firmware/components/contracts/include"

# (label, exact original substring, replacement, required failing assertion)
MUTATIONS = (
    ("birth_nested_allowed", "if (callback_active_) return Status::busy;",
     "if (callback_active_ && false) return Status::busy;", 1),
    ("command_nested_allowed", "if (callback_active_) return Receipt{Status::busy};",
     "if (callback_active_ && false) return Receipt{Status::busy};", 3),
    ("arrival_floor_unchecked", "if (fragments.receive_floor()!=floor) {\n            clear();close();return Receipt{Status::conflict};",
     "if (fragments.receive_floor()!=floor && false) {\n            clear();close();return Receipt{Status::conflict};", 9),
    ("arrival_pending_unchecked", "if (fragments.pending()!=pending_before) {",
     "if (fragments.pending()!=pending_before && false) {", 10),
    ("failed_pending_unchecked", "(r.status!=Status::ok && pending)) {",
     "(r.status!=Status::ok && pending && false)) {", 16),
    ("retired_birth_reopened", "if (mode_==Mode::legacy || mode_==Mode::retired) return Status::conflict;",
     "if (mode_==Mode::legacy) return Status::conflict;", 6),
    ("native_legacy_mixed", "if (mode_==Mode::native || mode_==Mode::retired) return Status::conflict;",
     "if (mode_==Mode::retired) return Status::conflict;", 19),
    ("birth_success_without_floor", "if (fragments.receive_floor()!=ordinal || fragments.pending()) {\n                close();return Status::conflict;",
     "if ((fragments.receive_floor()!=ordinal || fragments.pending()) && false) {\n                close();return Status::conflict;", 26),
    ("invalid_birth_qos_allowed", "((e.qos==0 && e.packet_id==0) ||\n                (e.qos==1 && e.packet_id>0 && e.packet_id<=UINT16_MAX)) &&",
     "((e.qos>=0 && e.packet_id>=0)) &&", 20),
    ("terminal_retirement_elided", "return [this,&close_hook]() noexcept {\n            close_local();\n            close_hook();",
     "return [&close_hook]() noexcept {\n            close_hook();", 32),
    ("terminal_retirement_delayed", "return [this,&close_hook]() noexcept {\n            close_local();\n            close_hook();",
     "return [this,&close_hook]() noexcept {\n            close_hook();\n            close_local();", 40),
    ("closed_birth_notify_success_not_retired",
     "if (mode_!=Mode::native) return Status::conflict;\n            if (fragments.closed()) {close_local();return Status::conflict;}",
     "if (mode_!=Mode::native) return Status::conflict;\n            if (fragments.closed()) {return Status::conflict;}", 41),
    ("closed_birth_notify_failure_not_retired",
     "if (fragments.closed()) {\n            close_local(); // Honor the notifier's error; no second discard/close.",
     "if (fragments.closed()) {\n            /*retirement omitted*/ // Honor the notifier's error; no second discard/close.", 42),
    ("closed_command_push_not_retired",
     "if (mode_!=Mode::native) return Receipt{Status::conflict};\n        if (fragments.closed()) {close_local();return Receipt{Status::conflict};}",
     "if (mode_!=Mode::native) return Receipt{Status::conflict};\n        if (fragments.closed()) {return Receipt{Status::conflict};}", 43),
    ("closed_malformed_push_not_retired",
     "if (mode_!=Mode::native) return Receipt{Status::conflict};\n            if (fragments.closed()) {close_local();return Receipt{Status::conflict};}",
     "if (mode_!=Mode::native) return Receipt{Status::conflict};\n            if (fragments.closed()) {return Receipt{Status::conflict};}", 44),
    ("closed_arrival_observation_not_retired",
     "if (mode_!=Mode::native) {clear();return Receipt{Status::conflict};}\n        if (fragments.closed()) {close_local();return Receipt{Status::conflict};}",
     "if (mode_!=Mode::native) {clear();return Receipt{Status::conflict};}\n        if (fragments.closed()) {return Receipt{Status::conflict};}", 45),
    ("closed_discard_not_retired",
     "if (mode_!=Mode::native) return Status::conflict;\n        if (fragments.closed()) {close_local();return Status::conflict;}",
     "if (mode_!=Mode::native) return Status::conflict;\n        if (fragments.closed()) {return Status::conflict;}", 46),
    ("already_closed_birth_not_retired",
     "if (fragments.closed()) {close_local();return Status::conflict;}\n        if (mode_==Mode::legacy || mode_==Mode::retired)",
     "if (fragments.closed()) {return Status::conflict;}\n        if (mode_==Mode::legacy || mode_==Mode::retired)", 53),
    ("already_closed_command_not_retired",
     "if (fragments.closed()) {close_local();return Receipt{Status::conflict};}\n        if (mode_==Mode::legacy || mode_==Mode::retired)",
     "if (fragments.closed()) {return Receipt{Status::conflict};}\n        if (mode_==Mode::legacy || mode_==Mode::retired)", 54),
)

def main() -> int:
    compiler = sys.argv[1] if len(sys.argv)>1 else "g++"
    original = HEADER.read_text(encoding="utf-8")
    with tempfile.TemporaryDirectory(prefix="luma-native-callback-mutants-") as work:
        workdir = pathlib.Path(work)
        for label, pattern, replacement, expected in MUTATIONS:
            if original.count(pattern)!=1:
                print(f"FAIL {label}: replacement anchor not unique", file=sys.stderr)
                return 1
            candidate = workdir / "mqtt_native_receive.hpp"
            candidate.write_text(original.replace(pattern,replacement,1),encoding="utf-8")
            binary = workdir / "mutant"
            command = [compiler,"-std=c++20","-Os","-fno-exceptions","-fno-rtti",
                       "-Wall","-Wextra","-Wconversion","-Wsign-conversion","-Werror",
                       f"-I{workdir}",f"-I{CONTRACTS}",str(TEST),"-o",str(binary)]
            built = subprocess.run(command,capture_output=True,text=True,check=False)
            if built.returncode:
                print(f"FAIL {label}: compile rc={built.returncode}\n{built.stderr}",file=sys.stderr)
                return 1
            result = subprocess.run([str(binary)],capture_output=True,text=True,check=False)
            if result.returncode!=expected or f"assertion {expected}\n" not in result.stderr:
                print(f"FAIL {label}: expected assertion {expected}, got rc={result.returncode} "
                      f"stderr={result.stderr!r}",file=sys.stderr)
                return 1
            print(f"PASS {label}: exact assertion {expected}")
    print(f"PASS {len(MUTATIONS)} native callback mutants, compiler={compiler}")
    return 0

if __name__ == "__main__":
    sys.exit(main())
