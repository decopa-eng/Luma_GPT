#!/usr/bin/env python3
"""Exact compiled rejection probes for signed handoff authorization."""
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
    h='luma/lifecycle/ota_handoff.hpp'
    a='luma/lifecycle/ota_admission.hpp'
    p='luma/lifecycle/signed_ota_handoff.hpp'
    j='luma/lifecycle/release_journal.hpp'
    cases=[
        (h,'if(auto s=policy_.authorize(b_,f,t);s!=Status::ok) return s;', '',3),
        (h,'if(auto st=policy_.authorize(b_,f,t);st!=Status::ok) return R::failure(st);','',41),
        (h,'const OtaTicket&) const noexcept {return Status::unauthorized;}','const OtaTicket&) const noexcept {return Status::ok;}',40),
        (p,'if(t!=ticket_ || !valid(t))','if((static_cast<void>(ticket_),false) || !valid(t))',23),
        (a,'if(live!=*recovery) return Status::conflict;','if(false && live!=*recovery) return Status::conflict;',50),
        (a,' || f.selected!=recovery->selected','',6),
        (a,' || f.floor!=recovery->floor','',7),
        (a,'        if(recovery) {\n            if constexpr (requires(OtaFacts& live)',
         '        if(!remaining()) return Status::timeout;\n        if(recovery) {\n            if constexpr (requires(OtaFacts& live)',39),
        (a,' || *bytes.get()!=committed->manifest','',69),
        (a,'if(*r.get()!=committed) return Status::conflict;','if(false && *r.get()!=committed) return Status::conflict;',65),
        (a,'prior.get()->image!=t.before.binding.image || ','',86),
        (p,'if(*actual.get()!=next) return R::failure(Status::conflict);','if(false && *actual.get()!=next) return R::failure(Status::conflict);',61),
        (h,'if(!*done.get()) return R::success(BootDecision{BootAction::progress});','',25),
        (a,' && next.get()->security_version>=old.get()->security_version','',76),
        (a,' || b.sequence!=a.sequence+1','',74),
        (a,'next.get()->image!=old.get()->image && ','',89),
        (a,' && next.get()->profile==old.get()->profile','',88),
        (j,'if(best && !(s.sequence>best->state.sequence?release_advances(best->state,s):release_advances(s,best->state)))','if(false && best && !(s.sequence>best->state.sequence?release_advances(best->state,s):release_advances(s,best->state)))',77),
    ]
    def run(case):
        path,old,new,expected=case
        source=(lifecycle/path).read_text()
        if source.count(old)!=1:
            raise RuntimeError(f'anchor {old!r}')
        changed=source.replace(old,new)
        if expected==39:
            anchor='        if(!remaining()) return Status::timeout;\n        if(verified) *verified=committed;'
            if changed.count(anchor)!=1: raise RuntimeError('deadline anchor')
            changed=changed.replace(anchor,'        if(verified) *verified=committed;')
        with tempfile.TemporaryDirectory() as tmp:
            work=Path(tmp);header=work/path;header.parent.mkdir(parents=True)
            header.write_text(changed)
            exe=work/'probe'
            cmd=[args.compiler,'-std=c++20','-Os','-fno-exceptions','-fno-rtti',
                '-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror','-I',str(work)]
            for component in ('contracts','lifecycle','storage'):
                cmd.extend(['-I',str(root/'firmware/components'/component/'include')])
            cmd.extend([str(root/'tests/unit/signed_ota_handoff_test.cpp'),'-o',str(exe)])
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
