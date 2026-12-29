"""Reject isolated weakened window and feature publication checks."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
app = root / 'firmware/main'
dsp = root / 'firmware/components/audio_dsp/include'
window = 'luma/audio_dsp/stream_window.hpp'
mutants = [
    (dsp, window, 'Hann symmetry', 'window_size-1-i', 'i-contracts::audio_hop', 1),
    (dsp, window, 'headroom', '/65536);', '/131072);', 3),
    (dsp, window, 'DC subtraction', 'static_cast<std::int32_t>(x)-dc', 'static_cast<std::int32_t>(x)+dc', 3),
    (dsp, window, 'clipping', 'if (x==-32768 || x==32767)', 'if (x==32767)', 6),
    (dsp, window, 'gap', 'b.stamp.first_sample!=stamp_.first_sample+contracts::audio_hop || ', '', 7),
    (dsp, window, 'epoch', 'b.stamp.epoch!=stamp_.epoch ||', 'false ||', 8),
    (app, 'audio_ingress.hpp', 'snapshot stale equality', 'max_age<=now-stamp.end_us', 'max_age<now-stamp.end_us', 18),
    (app, 'audio_feature_mailbox.hpp', 'close', 'state_.fetch_or(closed,std::memory_order_acq_rel);', '', 22),
]
for directory, relative, name, old, new, expected in mutants:
    original = (directory / relative).read_text()
    assert original.count(old) == 1, name
    with tempfile.TemporaryDirectory() as temp:
        tmp = pathlib.Path(temp)
        header = tmp / relative
        header.parent.mkdir(parents=True, exist_ok=True)
        header.write_text(original.replace(old, new, 1))
        if relative == 'audio_feature_mailbox.hpp':
            (tmp / 'audio_ingress.hpp').write_text((app / 'audio_ingress.hpp').read_text())
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-pthread', '-I', str(tmp), '-I', str(app), *[arg for module in ('contracts','platform','audio_dsp','resources') for arg in ('-I',str(root / 'firmware/components' / module / 'include'))], str(app / 'tests/audio_stream_test.cpp'), '-o', str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=15)
        if result.returncode != expected:
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}')
        print(f'{name}: rejected at {expected}', flush=True)
