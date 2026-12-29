#!/usr/bin/env python3
"""Exact one-anchor mutations for the scoped admission and ledger transaction."""
import concurrent.futures
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(sys.argv[1]).resolve()
CXX = sys.argv[2]
A = "scoped_request_admission.hpp"
L = "ledger_light_commit.hpp"
CASES = [
    (A, "if (native!=static_cast<bool>(id))", "if (false && native!=static_cast<bool>(id))", 1),
    (A, "!auth_.permits(c))", "(!auth_.permits(c) && false))", 7),
    (A, "if (const auto* hit=find(normal_,c,id,now))", "if (const auto* hit=find(normal_,c,id,now); false && hit)", 4),
    (A, "if (const auto* hit=find(safety_,c,id,now))", "if (const auto* hit=find(safety_,c,id,now); false && hit)", 22),
    (A, "r.command.peer.principal==c.peer.principal && ", "", 30),
    (A, " && r.command.peer.session==c.peer.session", "", 8),
    (A, "old.expires_us!=c.expires_us || ", "", 6),
    (A, "old.revision!=c.revision ||", "false ||", 54),
    (A, "old.patch.power!=c.patch.power || ", "", 5),
    (A, "old.patch.brightness!=c.patch.brightness || ", "", 55),
    (A, " || old.patch.color!=c.patch.color", "", 61),
    (A, "if (!slot && !safe) return {Status::busy};", "if (false && !slot && !safe) return {Status::busy};", 70),
    (A, "if (!safe && now<untracked_until_)", "if (false && !safe && now<untracked_until_)", 51),
    (A, "if (result==Status::ok || safe)", "if (true || result==Status::ok || safe)", 66),
    (A, "if (clock_fault_ || now<last_)", "if (clock_fault_ || false)", 25),
    (L, "auto staged=ledger_.reserve(cost_,now,c.expires_us);", "if (current_) { (void)ledger_.release(*current_); current_.reset(); }\n        auto staged=ledger_.reserve(cost_,now,c.expires_us);", 16),
    (L, "if (h.incarnation!=live.stamp.epoch)", "if (false && h.incarnation!=live.stamp.epoch)", 64),
    (L, "if (ledger_.release(h)!=Status::ok) return fail_closed();", "if (false && ledger_.release(h)!=Status::ok) return fail_closed();", 43),
    (L, "if (old && ledger_.release(*old)!=Status::ok)", "if (false && old && ledger_.release(*old)!=Status::ok)", 14),
    (L, "if (&owner!=&owner_ || fault_ || retired_)", "if ((&owner!=&owner_ && false) || fault_ || retired_)", 45),
    (L, "if ((!c.patch.power || live.requested_on) &&", "if (false && (!c.patch.power || live.requested_on) &&", 18),
    (L, "if (fault_ || owner_.snapshot().requested_on)", "if (fault_ || false)", 46),
]


def check(item):
    index, (header, old, new, expected) = item
    source = (ROOT / "firmware/main" / header).read_text()
    if source.count(old) != 1:
        return f"{index}: anchor count {source.count(old)} FAIL", False
    with tempfile.TemporaryDirectory(prefix="luma-scoped-mutant-") as directory:
        temp = Path(directory)
        (temp / header).write_text(source.replace(old, new, 1))
        binary = temp / "test"
        cmd = [CXX, "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti", "-Wall", "-Wextra",
               "-Wconversion", "-Wsign-conversion", "-Werror", "-fsanitize=undefined",
               "-fno-sanitize-recover=all", "-I", str(temp), "-I", str(ROOT / "firmware/main")]
        for component in ("contracts", "resources", "control"):
            cmd.extend(["-I", str(ROOT / "firmware/components" / component / "include")])
        cmd.extend([str(ROOT / "firmware/main/tests/scoped_transaction_test.cpp"), "-o", str(binary)])
        build = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
        if build.returncode:
            return f"{index}: COMPILE FAIL\n{build.stderr}", False
        run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=10)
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
