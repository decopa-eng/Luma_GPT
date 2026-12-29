"""Exact-exit checks for fixed-point modulation cadence and immutable stamps."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
render = root / 'firmware/components/render/include'
relative = 'luma/render/audio_modulation.hpp'
original = (render / relative).read_text()
mutants = [
    ('discard fractional progress', 'bounded*32768U+fraction_', 'bounded*32768U', 2),
    ('stamp equivocation', 'if (seen_stamp_ && f.stamp.first_sample==stamp_.first_sample && amplitude!=last_amplitude_) return neutral(now);', '', 13),
    ('carry across direction reversal', 'if (rising!=rising_) fraction_=0;', '', 19),
    ('carry past settled target', 'if (envelope_==target) fraction_=0;', '', 27),
    ('overflow unbounded elapsed', 'delta>duration?duration:delta', 'delta', 23),
]
for name, old, new, expected in mutants:
    assert original.count(old) == 1, name
    with tempfile.TemporaryDirectory() as temp:
        tmp = pathlib.Path(temp)
        header = tmp / relative
        header.parent.mkdir(parents=True, exist_ok=True)
        header.write_text(original.replace(old, new, 1))
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-I', str(tmp), '-I', str(render), '-I', str(root / 'firmware/components/contracts/include'), str(root / 'tests/unit/audio_modulation_timing_test.cpp'), '-o', str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=15)
        if result.returncode != expected:
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}')
        print(f'{name}: rejected at {expected}', flush=True)
