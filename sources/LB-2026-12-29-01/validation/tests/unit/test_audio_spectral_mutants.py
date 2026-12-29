"""Reject isolated weakened spectral backend and validity contracts."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
app = root / 'firmware/main'
dsp = root / 'firmware/components/audio_dsp/include'
relative = 'luma/audio_dsp/reference_fft.hpp'
original = (dsp / relative).read_text()
mutants = [
    ('twiddle sign', 's=cosine(k+128)', 's=cosine(k+384)', 10),
    ('bit reversal', 'if (i<j)', 'if (false)', 8),
    ('stage scaling', '(x+32768)/65536', '(x+32768)/32768', 3),
    ('Nyquist doubled', 'k==0 || k==256?1U:2U', 'k==0?1U:2U', 4),
    ('band overlap', 'return r>l?r-l:0;', 'return r>l?48000U:0;', 5),
    ('saturation ignored', 'return saturated?S::resource_limit:S::ok;', '(void)saturated; return S::ok;', 31),
    ('missing scale correction', 'std::uint64_t{4}<<30', 'std::uint64_t{2}<<30', 13),
    ('malformed endpoint', 'if (a[0].im || a[256].im)', 'if (false)', 19),
    ('backend error ignored', 'if (s!=contracts::Status::ok)', 'if ((void)s,false)', 21),
    ('spectral validity', 'normalize(total),true', 'normalize(total),false', 12),
]
for name, old, new, expected in mutants:
    assert original.count(old) == 1, name
    with tempfile.TemporaryDirectory() as temp:
        tmp = pathlib.Path(temp)
        header = tmp / relative
        header.parent.mkdir(parents=True, exist_ok=True)
        header.write_text(original.replace(old, new, 1))
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-pthread', '-I', str(tmp), '-I', str(app), *[arg for module in ('contracts','platform','audio_dsp','resources') for arg in ('-I',str(root / 'firmware/components' / module / 'include'))], str(app / 'tests/audio_spectral_test.cpp'), '-o', str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=15)
        if result.returncode != expected:
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}')
        print(f'{name}: rejected at {expected}', flush=True)
