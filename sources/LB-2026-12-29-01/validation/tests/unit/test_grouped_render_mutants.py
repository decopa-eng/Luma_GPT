"""Check exact runtime assertions for run traversal and physical emission faults."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve(strict=True)
compiler = pathlib.Path(sys.argv[2]).absolute()
mapping = 'domain/include/luma/domain/strip_mapping.hpp'
effects = 'effects/include/luma/effects/basic_effects.hpp'
cases = [
    (mapping, 'partial final group omitted', 'while (offset<count_)', 'while (count_-offset>=group_)', 3),
    (mapping, 'absolute offset substituted', 'sink(offset,length,fold(index));', 'sink(start_+offset,length,fold(index));', 3),
    (mapping, 'single LED logical order lost', 'sink(offset,1U,fold(offset));', 'sink(offset,1U,fold(0));', 3),
    (mapping, 'group logical progression lost', '++index;', 'index+=0U;', 3),
    (effects, 'noise repeated physical offset', 'for (std::uint32_t k=0;k<length;++k) sink(offset+k,color);\n            });',
     'for (std::uint32_t k=0;k<length;++k) sink(offset,color);\n            });', 5),
    (effects, 'gradient final pixel omitted', 'for (std::uint32_t k=0;k<length;++k) sink(offset+k,color);\n        });',
     'for (std::uint32_t k=0;k+1U<length;++k) sink(offset+k,color);\n        });', 5),
]
base = root / 'firmware/components'
selected = cases[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else cases
for path, name, old, new, expected in selected:
    original = (base/path).read_text()
    if original.count(old)!=1:
        raise AssertionError(f'{name}: nonunique mutation anchor')
    with tempfile.TemporaryDirectory(prefix='luma-grouped-mutant-') as tmp:
        work = pathlib.Path(tmp)
        header = work/path.split('/include/',1)[1]
        header.parent.mkdir(parents=True)
        header.write_text(original.replace(old,new))
        exe = work/'probe'
        cmd = [str(compiler),'-std=c++20','-Os','-DLUMA_MUTATION','-fno-exceptions','-fno-rtti',
               '-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror','-pedantic','-I',str(work)]
        for component in ('contracts','domain','effects'):
            cmd += ['-I',str(base/component/'include')]
        subprocess.run(cmd+[str(root/'tests/unit/grouped_render_test.cpp'),'-o',str(exe)],check=True,timeout=60)
        result = subprocess.run([str(exe)],capture_output=True,text=True,timeout=20)
        if result.returncode!=expected or result.stderr.strip()!=f'assertion {expected}':
            raise AssertionError(f'{name}: expected {expected}, got {result.returncode}: {result.stderr}')
        print(f'{name}: exact assertion {expected}',flush=True)
print(f'{len(selected)}/{len(selected)} exact runtime detections')
