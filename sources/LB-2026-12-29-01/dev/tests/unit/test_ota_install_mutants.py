#!/usr/bin/env python3
"""Compile isolated inactive-slot installer faults; require exact runtime exits."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import tempfile


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--root',type=Path,required=True)
    parser.add_argument('--compiler',required=True)
    args=parser.parse_args()
    root=args.root.resolve()
    lifecycle=root/'firmware/components/lifecycle/include'
    contracts=root/'firmware/components/contracts/include'
    path='luma/lifecycle/ota_install.hpp'
    source=(lifecycle/path).read_text()
    cases=[
        ('retention',' || !f.recyclable','',9),
        ('running image',' || old.get()->image!=f.running_image','',15),
        ('size',' || m.bytes>f.image_limit','',7),
        ('data floor',' || f.floor!=floor_of(f.selected)','',16),
        ('signature','if(auto st=b.verify_signature(*canonical.get(),signature);st!=Status::ok) return st;', 'if(auto st=b.verify_signature(*canonical.get(),signature);false && st!=Status::ok) return st;',19),
        ('readback','if(back[i]!=data[i]) return Status::conflict;','if(false && back[i]!=data[i]) return Status::conflict;',24),
        ('digest','v.image!=m.image || ','',26),
        ('partition','v.partition!=f.candidate || ','',46),
        ('image length','v.bytes!=m.bytes || ','',47),
        ('header target','v.target!=m.target ||','',27),
        ('boot readback','if(*actual.get()!=expected) return Status::conflict;','if(false && *actual.get()!=expected) return Status::conflict;',29),
        ('scratch','if(scratch.busy_) return Status::busy;','',53),
        ('last deadline','return remaining()?Status::ok:Status::timeout;','return Status::ok;',50),
        ('release progression','return release_advances(f.release,next)?Status::ok:Status::conflict;','return (static_cast<void>(next),Status::ok);',38),
    ]
    def run(case):
        name,old,new,expected=case
        if source.count(old)!=1: raise RuntimeError(f'{name}: nonunique anchor')
        with tempfile.TemporaryDirectory() as tmp:
            work=Path(tmp);header=work/path;header.parent.mkdir(parents=True)
            header.write_text(source.replace(old,new))
            exe=work/'probe'
            subprocess.run([args.compiler,'-std=c++20','-Os','-fno-exceptions','-fno-rtti',
                '-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror','-I',str(work),
                '-I',str(contracts),'-I',str(lifecycle),str(root/'tests/unit/ota_install_test.cpp'),
                '-o',str(exe)],check=True,timeout=60)
            result=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
            if result.returncode!=expected or result.stderr!=f'assertion {expected}\n':
                raise RuntimeError(f'{name}: {result.returncode} {result.stderr!r}, expected {expected}')
            return f'{name}: rejected at {expected}'
    with ThreadPoolExecutor(max_workers=4) as pool:
        for result in pool.map(run,cases): print(result,flush=True)
    print(f'{len(cases)}/{len(cases)} exact assertion exits')


if __name__=='__main__':
    main()
