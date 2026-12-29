#!/usr/bin/env python3
"""Compile exact one-anchor mutations; require the named assertion exit."""
import concurrent.futures
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(sys.argv[1]).resolve()
CXX = sys.argv[2]
A = "local_consent_authority.hpp"
Q = "owner_command_admission.hpp"
CASES = [
    (A, "if (!verifier_.verify_local_consent(proof,s))", "if (!verifier_.verify_local_consent(proof,s) && false)", 3),
    (A, "s.token.runtime_epoch!=epoch_ || ", "", 5),
    (A, "s.lease.incarnation!=epoch_ || ", "", 6),
    (A, " || s.expires_us-now>max_ttl_", "", 7),
    (A, "s.expected_generation!=generation_ || ", "", 24),
    (A, "s.event_sequence<=last_event_ || ", "", 87),
    (A, " || s.token.capture_epoch<=last_capture_", "", 88),
    (A, "if (scope_) return R::failure(Status::busy);", "if (false && scope_) return R::failure(Status::busy);", 80),
    (A, "g.token!=s.token || ", "", 9),
    (A, "!same_lease(g.lease,s.lease) ||", "false ||", 10),
    (A, "g.consent_generation!=generation_ || ", "", 12),
    (A, "g.expires_us!=s.expires_us || ", "", 13),
    (A, "mask!=s.mask || ", "", 14),
    (A, " || minimum!=s.minimum", "", 15),
    (A, " || !verifier_.still_authorized(s)) {", ") {", 97),
    (A, " || !same_lease(lease,scope_->lease)", " || (static_cast<void>(lease),false)", 79),
    (A, "const auto revoked=invalidate();", "const auto revoked=Status::ok;", 68),
    (A, "if (binding_ || !audience", "if (!audience", 128),
    (A, "{ revoked_=true; return false; }", "{ return false; }", 138),
    (A, "permit.grant().consent_generation==generation_ && verifier_.still_authorized(*scope_)", "permit.grant().consent_generation==generation_", 142),
    (A, "if (sealed_ || generation_==max)", "if (sealed_)", 118),
    (A, "if (generation_==max) { sealed_=true;", "if (false && generation_==max) { sealed_=true;", 68),
    (Q, "!auth_.permits(c))", "(!auth_.permits(c) && false))", 119),
    (Q, "if (c.operation==CommandOperation::mic_enable)", "if (false && c.operation==CommandOperation::mic_enable)", 44),
    (Q, "if (!max_ttl_ || c.expires_us<=now || c.expires_us-now>max_ttl_)", "if (false && (!max_ttl_ || c.expires_us<=now || c.expires_us-now>max_ttl_))", 51),
    (Q, "if (native(c.peer) && !c.revision)", "if (false && native(c.peer) && !c.revision)", 46),
    (Q, "if (off) return owner_.apply(c.patch,e);", "if (false && off) return owner_.apply(c.patch,e);", 53),
    (Q, "return mute_local();", "if (size_==Capacity) return Status::busy;\n            return mute_local();", 52),
    (Q, "if (size_==Capacity) return Status::busy;", "if (false && size_==Capacity) return Status::busy;", 50),
    (Q, "if (sequence_==std::numeric_limits<std::uint64_t>::max())", "if (false && sequence_==std::numeric_limits<std::uint64_t>::max())", 64),
    (Q, "if (!auth_.permits(entry.command))", "if (!auth_.permits(entry.command) && false)", 56),
    (Q, "if (now>=entry.command.expires_us)", "if (false && now>=entry.command.expires_us)", 59),
    (Q, "if (auto s=contracts::check_expectation(live.stamp,entry.expected);s!=Status::ok)", "if (auto s=contracts::check_expectation(live.stamp,entry.expected);false && s!=Status::ok)", 54),
    (Q, "return commit_.apply(owner_,entry.command,entry.expected);", "return owner_.apply(entry.command.patch,entry.expected);", 57),
    (Q, "head_=tail_=size_=0;", "// retain old queued work", 101),
]


def check(item):
    index, (header, old, new, expected) = item
    source = (ROOT / "firmware/main" / header).read_text()
    if source.count(old) != 1:
        return f"{index}: anchor count {source.count(old)} FAIL", False
    with tempfile.TemporaryDirectory(prefix="luma-consent-mutant-") as directory:
        temp = Path(directory)
        (temp / header).write_text(source.replace(old, new, 1))
        binary = temp / "test"
        cmd = [CXX, "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti", "-Wall", "-Wextra",
               "-Wconversion", "-Wsign-conversion", "-Werror", "-fsanitize=undefined",
               "-fno-sanitize-recover=all", "-I", str(temp), "-I", str(ROOT / "firmware/main")]
        for component in ("contracts", "resources", "control"):
            cmd.extend(["-I", str(ROOT / "firmware/components" / component / "include")])
        cmd.extend([str(ROOT / "firmware/main/tests/consent_admission_test.cpp"), "-o", str(binary)])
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
