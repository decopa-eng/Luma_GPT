#!/usr/bin/env python3
"""Compile isolated manifest admission faults and require exact assertion exits."""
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
    contracts=root/'firmware/components/contracts/include'
    lifecycle=root/'firmware/components/lifecycle/include'
    path='luma/lifecycle/ota_admission.hpp'
    cases=[
        ('target','m.target!=f.target || ','',4),
        ('profile','m.profile!=f.profile || ','',7),
        ('revision','f.revision<m.rev_min || ','',5),
        ('release','else if(m.release==f.release_floor) return Status::conflict;','',12),
        ('security',' || m.security_version<f.security_floor','',13),
        ('slot',' || f.previous.slot==f.candidate.slot','',14),
        ('size',' || m.bytes>f.candidate.size','',18),
        ('signature','if(auto s=b.verify_signature(canonical,signature);s!=Status::ok) return s;','if(auto s=b.verify_signature(canonical,signature);false && s!=Status::ok) return s;',24),
        ('digest','v.image!=m.image || ','',25),
        ('freshness','if(*after.get()!=f) return Status::conflict;','',32),
        ('clock','now<last || ','',33),
        ('selector','f.selected!=t.before || ','',52),
        ('floor',' || f.floor!=floor_of(t.before)','',53),
    ]
    source=(lifecycle/path).read_text()
    def run(case):
        name,old,new,expected=case
        if source.count(old)!=1:
            raise RuntimeError(f'{name}: nonunique anchor')
        with tempfile.TemporaryDirectory() as tmp:
            work=Path(tmp);header=work/path;header.parent.mkdir(parents=True)
            header.write_text(source.replace(old,new))
            exe=work/'probe'
            subprocess.run([args.compiler,'-std=c++20','-Os','-fno-exceptions','-fno-rtti',
                '-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror','-I',str(work),
                '-I',str(contracts),'-I',str(lifecycle),str(root/'tests/unit/ota_admission_test.cpp'),
                '-o',str(exe)],check=True,timeout=60)
            result=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
            if result.returncode!=expected or result.stderr!=f'assertion {expected}\n':
                raise RuntimeError(f'{name}: {result.returncode} {result.stderr!r}, expected {expected}')
            return f'{name}: rejected at {expected}'
    with ThreadPoolExecutor(max_workers=4) as pool:
        for result in pool.map(run,cases):
            print(result,flush=True)
    print(f'{len(cases)}/{len(cases)} exact assertion exits')


if __name__=='__main__':
    main()
