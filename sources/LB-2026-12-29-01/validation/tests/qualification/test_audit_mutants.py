"""Isolate checker omissions; require the exact unittest assertion failure."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
A = 'tools/audit_qualification.py'
B = 'tools/build_qualification.py'
T = 'tests/qualification/test_output_audit.py'
C = 'docs/research/DUAL_PARTITIONS_CANDIDATE.csv'
CASES = [
    (A, 'last C++ standard ignored', 'require(standards and standards[-1] == "-std=c++20", "effective C++ standard")',
     'require(bool(standards), "effective C++ standard")', 'test_compile_faults', 'Rejected not raised'),
    (A, 'image hash check omitted', 'require(hashlib.sha256(raw[:end]).digest() == raw[end:], "image simple hash mismatch")',
     'require(True, "image simple hash mismatch")', 'test_image_faults', 'Rejected not raised'),
    (A, 'partition CSV pin omitted', 'require(git_blob(csv_raw) == PARTITION_BLOB, "partition CSV identity")',
     'require(True, "partition CSV identity")', 'test_partition_faults', 'Rejected not raised'),
    (A, 'ECO7 shadowed path accepted', 'require(resolved == script, "ECO7 link script path")',
     'require(True, "ECO7 link script path")', 'test_map_and_placement_faults', 'Rejected not raised'),
    (A, 'ECO7 symbol evidence ignored', 'require(matches and int(matches[-1].group(1), 16) == value, f"ECO7 map symbol: {symbol}")',
     'require(True, f"ECO7 map symbol: {symbol}")', 'test_map_and_placement_faults', 'Rejected not raised'),
    (B, 'checkout commit mismatch ignored', 'if git_text(tree, "rev-parse", "HEAD") != expected:',
     'if False:', 'test_actual_git_checkout', 'Rejected not raised'),
    (B, 'receipt overwrite permitted', '.open("x", encoding="utf-8")', '.open("w", encoding="utf-8")',
     'test_receipt_no_overwrite_or_failed_pass', 'FileExistsError not raised'),
]
for path, name, old, new, method, expected in CASES:
    with tempfile.TemporaryDirectory(prefix='luma-audit-mutant-') as d:
        work = Path(d)
        for rel in (A, B, T, C):
            (work / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / rel, work / rel)
        f = work / path
        original = f.read_text()
        if original.count(old) != 1:
            raise AssertionError(f'{name}: nonunique source anchor')
        f.write_text(original.replace(old, new))
        p = subprocess.run([sys.executable, str(work / T), f'OutputAuditTests.{method}'],
                           text=True, capture_output=True, timeout=20)
        if p.returncode != 1 or f'FAIL: {method}' not in p.stderr or expected not in p.stderr or 'ERROR:' in p.stderr:
            raise AssertionError(f'{name}: unexpected result {p.returncode}\n{p.stderr}')
        print(f'{name}: exact {method} / {expected}', flush=True)
print(f'{len(CASES)}/{len(CASES)} exact checker omission detections')
