#!/usr/bin/env python3
"""Compile isolated selected-boot reconciliation faults; require exact runtime exits."""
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
        ('ticket selection','f.selected!=ticket.before || ','',9),
        ('predecessor','f.release!=predecessor || ','(static_cast<void>(predecessor),false) || ',10),
        ('signature','if(signature_status!=Status::ok) return signature_status;','if(false && signature_status!=Status::ok) return signature_status;',6),
        ('digest','v.image==m.image && ','',13),
        ('deadline','return remaining()!=0?Status::ok:Status::timeout;','return Status::ok;',14),
        ('final freshness','if(auto st=fresh();st!=Status::ok) return st;\n        return remaining()!=0','return remaining()!=0',15),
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
                '-I',str(contracts),'-I',str(lifecycle),'-I',str(root/'firmware/components/storage/include'),str(root/'tests/unit/ota_install_handoff_test.cpp'),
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
