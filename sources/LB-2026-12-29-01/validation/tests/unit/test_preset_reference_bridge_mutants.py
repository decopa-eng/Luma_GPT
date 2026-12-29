#!/usr/bin/env python3
"""Compile isolated tagged catalog provenance omissions; exact assertion exits."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import tempfile

parser=argparse.ArgumentParser()
parser.add_argument('--root',type=Path,required=True)
parser.add_argument('--compiler',required=True)
args=parser.parse_args()
root=args.root.resolve()
app=root/'firmware/main'
header='preset_catalog_access.hpp'
cases=[
    ('missing-witness','if (!same_reference(record,command)) continue;', 'static_cast<void>(record);', 6),
    ('wrong-brightness',' && old.patch.brightness==c.patch.brightness', '', 11),
    ('wrong-color','old.patch.color==c.patch.color && ', '', 12),
    ('wrong-effect',' && old.patch.effect==c.patch.effect', '', 13),
    ('wrong-id','record.peer.preset_id!=c.preset.id || ', '', 14),
    ('live-policy','if (check(request,command.operation==CommandOperation::preset_manual?CatalogAction::manual:CatalogAction::select)!=Status::ok) return false;',
     'if (check(request,command.operation==CommandOperation::preset_manual?CatalogAction::manual:CatalogAction::select)!=Status::ok && false) return false;', 23),
    ('stale-generation','return current.ok() && *current.get()==request.catalog;', 'return current.ok();', 34),
    ('evict-live','if (!vacant) return {Status::busy};', 'if (!vacant) vacant=&references_[0];', 31),
    ('retain-rejected','if (receipt.status!=Status::ok) *vacant={};', '', 50),
]


def run(case):
    name,old,new,expected=case
    source=(app/header).read_text()
    if source.count(old)!=1:
        raise RuntimeError(f'{name}: mutation anchor not unique')
    with tempfile.TemporaryDirectory() as d:
        work=Path(d)
        (work/header).write_text(source.replace(old,new))
        exe=work/'probe'
        cmd=[args.compiler,'-std=c++20','-Os','-fno-exceptions','-fno-rtti',
             '-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror','-pedantic','-I',str(work),'-I',str(app)]
        for component in ('contracts','control','resources','storage'):
            cmd += ['-I',str(root/'firmware/components'/component/'include')]
        subprocess.run(cmd+[str(app/'tests/preset_reference_bridge_test.cpp'),'-o',str(exe)],check=True,timeout=60)
        result=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        if result.returncode!=expected or result.stderr!=f'assertion {expected}\n':
            raise RuntimeError(f'{name}: {result.returncode} {result.stderr!r}, expected {expected}')
        return f'{name}: rejected at {expected}'


with ThreadPoolExecutor(max_workers=3) as pool:
    for result in pool.map(run,cases):
        print(result,flush=True)
print(f'{len(cases)}/{len(cases)} exact assertion exits')
