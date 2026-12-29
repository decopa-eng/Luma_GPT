#!/usr/bin/env python3
"""Compile targeted journal mutants and require the intended runtime assertion."""
import argparse
from pathlib import Path
import subprocess
import tempfile

p=argparse.ArgumentParser()
p.add_argument('--root',type=Path,required=True)
p.add_argument('--compiler',required=True)
a=p.parse_args()
root=a.root.resolve()
rel=Path('luma/lifecycle/intent_journal.hpp')
lifecycle=root/'firmware/components/lifecycle/include'
contracts=root/'firmware/components/contracts/include'
source=(lifecycle/rel).read_text()
test=root/'tests/unit/intent_journal_test.cpp'
# Some checks overlap intentionally; require a runtime failure at the exact
# expected test line, not a compilation failure or an arbitrary crash.
cases=[
    ('short-read','if(w.observed_!=w.check_) return Status::conflict;','if(false && w.observed_!=w.check_) return Status::conflict;','b.short_read=true'),
    ('anchor-proof','if(auto st=b.verify_anchor(sequence,w.observed_,left);st!=Status::ok) return EntryResult::failure(st);','if(auto st=b.verify_anchor(sequence,w.observed_,left);false && st!=Status::ok) return EntryResult::failure(st);','CHECK(!IntentJournal::inspect(b,w,100).ok())'),
    ('retire-exact','next.phase==IntentPhase::retired && next.intent==old->intent','next.phase==IntentPhase::retired','run(1,changed,IntentPhase::retired)'),
    ('forward-ready-proof','if(auto st=prove_forward(b,retired,selected,d);st!=Status::ok) return st;','if(auto st=prove_forward(b,retired,selected,d);false && st!=Status::ok) return st;','forward proof absent'),
    ('forward-rotation-proof','if(auto st=prove_forward(b,*previous,next.intent.ticket.before,d);st!=Status::ok) return st;','if(auto st=prove_forward(b,*previous,next.intent.ticket.before,d);false && st!=Status::ok) return st;','run(2,forward,IntentPhase::active)==Status::unauthorized && b.writes==writes && b.anchor==2'),
    ('id-floor','after.binding.next_id<before.binding.next_id','false','independent ID watermark veto'),
    ('record-readback','if(w.observed_!=w.staged_) return Status::conflict;\n        if(auto st=authorize();','if(false && w.observed_!=w.staged_) return Status::conflict;\n        if(auto st=authorize();','b.false_record=true'),
    ('ready-prior','if(auto st=previous_active(b,w,retired,d);st!=Status::ok) return st;\n        if(retired.intent.ticket.after==selected)', 'if(retired.intent.ticket.after==selected)','CHECK(ready().ok()==(cut==0))'),
    ('clear-readback','if(*after.get()!=f) return Status::conflict;','if(false && *after.get()!=f) return Status::conflict;','b.false_clear=true'),
    ('live-floor','f.media.floor!=floor_of(selected) ||','false ||','b=finished;b.facts.media.floor.next_id--'),
]
# Direct independent checks may render a mutant equivalent for this fixture.
# Only compile and count mutations with an independently observable failure.
lines=test.read_text().splitlines()
with tempfile.TemporaryDirectory() as tmp:
    header=Path(tmp)/rel;header.parent.mkdir(parents=True)
    exe=Path(tmp)/'probe'
    for name,old,new,marker in cases:
        assert source.count(old)==1,(name,source.count(old))
        expected=[i for i,line in enumerate(lines,1) if marker in line]
        assert len(expected)==1,(name,expected)
        header.write_text(source.replace(old,new))
        subprocess.run([a.compiler,'-std=c++20','-Os','-fno-exceptions','-fno-rtti','-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror','-I',tmp,'-I',str(lifecycle),'-I',str(contracts),str(test),'-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=60)
        assert r.returncode==1 and r.stderr.startswith(f'line {expected[0]}: '),(name,r.returncode,r.stderr,expected)
        print(name,'detected at',expected[0],flush=True)
