#!/usr/bin/env python3
"""Compile isolated OTA handoff faults and require exact rejection exits."""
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
    header='luma/lifecycle/ota_handoff.hpp'
    cases=[
        ('foreign-lineage','a.binding.lineage==b.binding.lineage && ','',2),
        ('lower-watermark','b.binding.next_id>=a.binding.next_id &&','true &&',3),
        ('generation-skip','b.binding.generation==a.binding.generation+1 &&','true &&',4),
        ('same-image','a.binding.image!=b.binding.image;','true;',5),
        ('skip-staged-check','        if(auto s=b_.verify(t.after.binding);s!=Status::ok) return s;\n','',13),
        ('ignore-health','if(auto s=b_.health(t.after.binding);s!=Status::ok) return R::failure(s);','',23),
        ('old-reads-new','if(auto s=b_.verify(t.before.binding);s!=Status::ok) return R::failure(s);\n            return R::success(BootDecision{BootAction::old_read_only,t.before,f.floor});','if(auto s=b_.verify(t.after.binding);s!=Status::ok) return R::failure(s);\n            return R::success(BootDecision{BootAction::old_read_only,t.before,f.floor});',22),
        ('skip-app-valid-fence','if(!old || !low) return R::failure(Status::conflict);','',49),
        ('ignore-floor-rollback',' || (old && high)','',48),
        ('no-transition-readback','if(auto st=readback(f);st!=Status::ok) return R::failure(st);','',29),
        ('no-ticket-readback','return readback(f);','return Status::ok;',69),
        ('skip-migration-stage','if(auto s=b_.verify_migration(t);s!=Status::ok) return s;', '',81),
        ('skip-migration-boot','if(auto s=b_.verify_migration(t);s!=Status::ok) return R::failure(s);', '',79),
        ('skip-floor','else if(low) {s=b_.advance_floor(f,floor_of(t.after));f.floor=floor_of(t.after);}','else if(low) return R::success(BootDecision{BootAction::new_ready,t.after,f.floor});',28),
    ]
    source=(lifecycle/header).read_text()
    def run(case):
        name,old,new,expected=case
        if source.count(old)!=1: raise RuntimeError(f'{name}: anchor not unique')
        with tempfile.TemporaryDirectory() as tmp:
            work=Path(tmp);p=work/header;p.parent.mkdir(parents=True);p.write_text(source.replace(old,new))
            exe=work/'probe'
            cmd=[args.compiler,'-std=c++20','-Os','-fno-exceptions','-fno-rtti','-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror','-I',str(work)]
            for component in ('contracts','lifecycle','storage'):
                cmd.extend(['-I',str(root/'firmware/components'/component/'include')])
            cmd.extend([str(root/'tests/unit/ota_handoff_test.cpp'),'-o',str(exe)])
            subprocess.run(cmd,check=True,timeout=60)
            r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
            if r.returncode!=expected or r.stderr!=f'assertion {expected}\n':
                raise RuntimeError(f'{name}: {r.returncode} {r.stderr!r}, expected {expected}')
            return f'{name}: rejected at {expected}'
    with ThreadPoolExecutor(max_workers=4) as pool:
        for result in pool.map(run,cases): print(result,flush=True)
    print(f'{len(cases)}/{len(cases)} exact assertion exits')


if __name__=='__main__':
    main()
