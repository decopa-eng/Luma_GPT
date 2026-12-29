#!/usr/bin/env python3
"""Compile isolated owner-composition weakenings; require exact assertion exits."""
import concurrent.futures
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(sys.argv[1]).resolve()
CXX = sys.argv[2]
H = "runtime_control.hpp"
S = "runtime_scheduler.hpp"
A = "local_consent_authority.hpp"
CASES = [
    (S, "if (control_binding_ || !audience", "if (!audience", 3),
    (H, "if (output_.phase()!=contracts::TxPhase::free || output_.driver_phase()!=contracts::TxPhase::free || output_.blackout_pending()) return Status::busy;", "", 12),
    (H, "if (!auth_.permits(p.command))", "if (false && !auth_.permits(p.command))", 21),
    (H, "if (!output_.armed() && s.requested_on && p.command.patch.power!=contracts::PowerIntent::on)", "if (false && !output_.armed() && s.requested_on && p.command.patch.power!=contracts::PowerIntent::on)", 46),
    (H, "if (intent_.apply(off,{st.epoch,st.off_fence,st.revision})!=Status::ok)", "if (false && intent_.apply(off,{st.epoch,st.off_fence,st.revision})!=Status::ok)", 40),
    (H, "if (old && ledger_.release(*old)!=Status::ok)", "if (false && old && ledger_.release(*old)!=Status::ok)", 19),
    (H, "auto staged=ledger_.reserve(scene_cost_,fresh,p.command.expires_us);", "if (scene_credit_) {(void)ledger_.release(*scene_credit_);scene_credit_.reset();}\n        auto staged=ledger_.reserve(scene_cost_,fresh,p.command.expires_us);", 16),
    (H, "if (intent_.snapshot().stamp.off_fence!=before) blackout();", "if (false && intent_.snapshot().stamp.off_fence!=before) blackout();", 31),
    (H, "if (!intent_.snapshot().requested_on && !output_.blackout_pending() &&\n            output_.phase()==contracts::TxPhase::free && output_.driver_phase()==contracts::TxPhase::free && scene_credit_)", "if (!intent_.snapshot().requested_on && scene_credit_)", 33),
    (H, "closed_=true;gateway_.close_normal_admission();", "closed_=true;", 49),
    (A, "if (!verifier_.verify_local_consent(proof,s))", "if (false && !verifier_.verify_local_consent(proof,s))", 24),
    (H, "return bound_?authority_.mute(safety_):Status::conflict;", "return bound_?Status::ok:Status::conflict;", 30),
    (H, "const auto s=scheduler_.step_modulated(live(),consumer,true);", "(void)consumer;const auto s=scheduler_.step(live());", 56),
    (H, "if (scheduler_.phase()!=RuntimePhase::retired || !scheduler_.released() ||", "if (false ||", 69),
    ("luma/resources/reservation_ledger.hpp", "if (!incarnation_ || exclusive_bound_) return false;", "if (!incarnation_) return false;", 76),
    ("luma/resources/reservation_ledger.hpp", "&& e.exclusive==exclusive", "&& (static_cast<void>(exclusive),true)", 79),
    (H, " && safety.matches_ledger(ledger)", "", 88),
    ("luma/resources/reservation_ledger.hpp", "next.bytes > limit_.bytes || next.cycles > limit_.cycles", "false", 14),
    ("luma/resources/exclusive_lease.hpp", "if constexpr (Shared) ledger_.seal_shared();", "", 96),
    ("luma/resources/reservation_ledger.hpp", " || sealed_) return Status::conflict;", ") return Status::conflict;", 96),

]


def check(item):
    index, (header, old, new, expected) = item
    source = (ROOT / ("firmware/components/resources/include" if header.startswith("luma/") else "firmware/main") / header).read_text()
    # Authorization is checked both before and after prepared-state staging.
    # Case 3 removes both checks; single post-stage removal has its own test.
    count = 2 if index == 3 else 1
    if source.count(old) != count:
        return f"{index}: anchor count {source.count(old)} (expected {count}) FAIL", False
    with tempfile.TemporaryDirectory(prefix="luma-runtime-control-mutant-") as directory:
        temp = Path(directory)
        for path in (ROOT / "firmware/main").glob("*.hpp"):
            (temp / path.name).write_bytes(path.read_bytes())
        (temp / header).parent.mkdir(parents=True,exist_ok=True)
        (temp / header).write_text(source.replace(old, new, count))
        binary = temp / "test"
        cmd = [CXX, "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti", "-Wall", "-Wextra",
               "-Wconversion", "-Wsign-conversion", "-Werror", "-fsanitize=undefined",
               "-fno-sanitize-recover=all", "-pthread", "-I", str(temp), "-I", str(ROOT / "firmware/main")]
        for component in ("contracts", "resources", "control", "platform", "render", "audio_dsp", "storage"):
            cmd.extend(["-I", str(ROOT / "firmware/components" / component / "include")])
        cmd.extend([str(ROOT / "firmware/main/tests/runtime_control_test.cpp"), "-o", str(binary)])
        build = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
        if build.returncode:
            return f"{index}: COMPILE FAIL\n{build.stderr}", False
        run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=15)
        passed = run.returncode == expected and run.stderr.strip() == f"assertion {expected}"
        return f"{index}: expected {expected} got {run.returncode} {'PASS' if passed else 'FAIL'} {run.stderr.strip()}", passed


if __name__ == "__main__":
    selected = list(enumerate(CASES, 1))
    if len(sys.argv) == 5:
        selected = selected[int(sys.argv[3]):int(sys.argv[4])]
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(4, os.cpu_count() or 1)) as executor:
        results = list(executor.map(check, selected))
    for message, _ in results:
        print(message)
    passed = sum(ok for _, ok in results)
    print(f"{passed}/{len(results)} exact assertion exits")
    sys.exit(0 if passed == len(results) and results else 1)
