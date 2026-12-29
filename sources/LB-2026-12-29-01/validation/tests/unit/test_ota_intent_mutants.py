#!/usr/bin/env python3
"""Compile exact fault probes for durable install intent binding."""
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
    path='luma/lifecycle/install_intent.hpp'
    h='luma/lifecycle/ota_handoff.hpp'
    cases=[
        (path,'if(w_.observed_[k]!=w_.staged_[k]) return false;','if(false && w_.observed_[k]!=w_.staged_[k]) return false;',13),
        (path,'if(w_.observed_[R::marker_offset]!=R::committed) return false;','',12),
        (path,'if(auto s=b.commit_intent(f,w_.observed_,w_.staged_,left);s!=Status::ok) return s;',
         'if(auto s=b.commit_intent(f,w_.observed_,w_.staged_,left);false && s!=Status::ok) return s;',9),
        (path,'if(auto s=intent_.check_record(b);s!=Status::ok) return s;','',29),
        (path,'if(latest!=authorized_) return Status::conflict;','',43),
        (path,'acquired(!w.busy_)','acquired(true)',41),
        (h,'if constexpr (requires { p.workspace_bytes(); })','if constexpr (false && requires { p.workspace_bytes(); })',49),
    ]
    def run(case):
        path,old,new,expected=case
        source=(lifecycle/path).read_text()
        if source.count(old)!=1: raise RuntimeError(f'anchor {old!r}')
        with tempfile.TemporaryDirectory() as tmp:
            work=Path(tmp);header=work/path;header.parent.mkdir(parents=True)
            header.write_text(source.replace(old,new))
            exe=work/'probe'
            cmd=[args.compiler,'-std=c++20','-Os','-fno-exceptions','-fno-rtti',
                '-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror','-I',str(work)]
            for component in ('contracts','lifecycle','storage'):
                cmd.extend(['-I',str(root/'firmware/components'/component/'include')])
            cmd.extend([str(root/'tests/unit/ota_intent_test.cpp'),'-o',str(exe)])
            subprocess.run(cmd,check=True,timeout=60)
            result=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
            if result.returncode!=expected or result.stderr!=f'assertion {expected}\n':
                raise RuntimeError(f'{old}: {result.returncode} {result.stderr!r}, expected {expected}')
            return f'{old}: rejected at {expected}'
    with ThreadPoolExecutor(max_workers=4) as pool:
        for result in pool.map(run,cases): print(result,flush=True)
    print(f'{len(cases)}/{len(cases)} exact assertion exits')


if __name__=='__main__':
    main()
