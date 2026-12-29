#!/usr/bin/env python3
"""Exact compiled negative probes for retained catalog selection."""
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
    storage=root/'firmware/components/storage/include'
    history='luma/storage/preset_history.hpp'
    catalog='luma/contracts/preset_catalog.hpp'
    cases=[
        (history,'s.floor.sequence<minimum.sequence || ','',8),
        (history,'s.floor.generation<minimum.generation || ','',9),
        (history,' || s.floor.next_id<minimum.next_id','',9),
        (history,'if (active.get()->next_id!=s.floor.next_id)','if (false && active.get()->next_id!=s.floor.next_id)',60),
        (catalog,'if (j==live.get()->count || get_id(current,offset(j))!=id)','if (false && (j==live.get()->count || get_id(current,offset(j))!=id))',26),
        (history,' && i!=s.retained','',27),
        (catalog,'const auto high=live.get()->next_id;\n        current=retained;','const auto high=old.get()->next_id;\n        current=retained;',28),
        (history,' || b[30] || b[31]','',51),
        (history,'newer.active!=older.active || ','',55),
        (history,' || get(raw,Data::payload_offset,8)!=lineage',' || (static_cast<void>(lineage),false)',62),
        (history,'if (expected==UINT64_MAX)','if (false && expected==UINT64_MAX)',64),
        (history,'if (s.floor.generation==UINT64_MAX)','if (false && s.floor.generation==UINT64_MAX)',67),
    ]
    def run(case):
        path,old,new,expected=case
        source=((storage if path==history else contracts)/path).read_text()
        if source.count(old)!=1:
            raise RuntimeError(f'anchor {old!r}')
        with tempfile.TemporaryDirectory() as tmp:
            work=Path(tmp);header=work/path
            header.parent.mkdir(parents=True)
            header.write_text(source.replace(old,new))
            exe=work/'probe'
            cmd=[args.compiler,'-std=c++20','-Os','-fno-exceptions','-fno-rtti',
                 '-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror',
                 '-I',str(work),'-I',str(contracts),'-I',str(storage),
                 str(root/'tests/unit/preset_history_test.cpp'),'-o',str(exe)]
            subprocess.run(cmd,check=True,timeout=60)
            result=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
            if result.returncode!=expected or result.stderr!=f'assertion {expected}\n':
                raise RuntimeError(f'{old}: got {result.returncode} {result.stderr!r}, expected {expected}')
            return f'{old}: rejected at {expected}'
    with ThreadPoolExecutor(max_workers=4) as pool:
        for result in pool.map(run,cases):
            print(result,flush=True)
    print(f'{len(cases)}/{len(cases)} exact assertion exits')


if __name__=='__main__':
    main()
