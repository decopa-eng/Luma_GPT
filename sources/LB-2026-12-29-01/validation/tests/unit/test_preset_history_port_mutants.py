#!/usr/bin/env python3
"""Compiled exact rejection probes for history/floor ACK integration."""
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
    port='luma/storage/preset_history_port.hpp'
    floor='luma/storage/history_floor.hpp'
    cases=[
        (port,'if (!same(prior,live))','if (false && !same(prior,live))',62),
        (port,'if (auto s=permit(action);s!=Status::ok) return s;\n        return execute','if (auto s=permit(action);false && s!=Status::ok) return s;\n        return execute',34),
        (port,'if (!F::equal(expected,live.floor))','if (false && !F::equal(expected,live.floor))',36),
        (port,'if (auto s=backend_.advance_floor(this,expected,next.floor);s!=Status::ok) return s;','if (auto s=backend_.advance_floor(this,expected,next.floor);false && s!=Status::ok) return s;',7),
        (port,'if (!exact_committed<Data>(m.data[p.data_slot],p.data) || !F::equal(f,before.floor))','if (!F::equal(f,before.floor))',23),
        (port,'if (auto s=backend_.write_selector(this,p.selector_slot,p.selector);s!=Status::ok) return s;','if (auto s=backend_.write_selector(this,p.selector_slot,p.selector);false && s!=Status::ok) return s;',7),
        (floor,'if (best && !(f.sequence>best->floor.sequence?advances(best->floor,f):advances(f,best->floor)))','if (false && best && !(f.sequence>best->floor.sequence?advances(best->floor,f):advances(f,best->floor)))',83),
        (port,'if (p.scratch_.owner_) return;', '',89),
        (port,'port.scratch_.owner_=nullptr;', 'port.scratch_.owner_=&port;',7),
        (port,'status=p.backend_.reserve_scratch(&p,sizeof(Scratch));','status=p.backend_.reserve_scratch(&p,0);',90),
        (port,'if (actual[i]!=next[i]) return Status::conflict;','if (false && actual[i]!=next[i]) return Status::conflict;',92),
        (port,'if (p.data_slot!=H::none && !exact_committed<Data>(m.data[p.data_slot],p.data)) return Status::conflict;','',102),
        (floor,'b.sequence==a.sequence+1U','b.sequence>a.sequence',65),
        (floor,'(b.generation!=a.generation || b.next_id==a.next_id)','true',66),
    ]
    def run(case):
        path,old,new,expected=case
        source=(storage/path).read_text()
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
                 str(root/'tests/unit/preset_history_port_test.cpp'),'-o',str(exe)]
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
