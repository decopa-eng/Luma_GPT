"""Exact-exit negative probes for the stable runtime supervisor."""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(sys.argv[1]).resolve()
COMPILER = sys.argv[2]
APP = ROOT / 'firmware/main'
H = 'runtime_root.hpp'
CASES = [
    (H, 'if (owner_ || protection_.load', 'if (protection_.load', 28),
    (H, 'budget_.reserve(c.envelope,now,expires)', 'budget_.reserve(*cost.get(),now,expires)', 5),
    (H, 'destroy_graph();return release_charge(Status::ok);', 'auto r=release_charge(Status::ok);destroy_graph();return r;', 30),
    (H, 'charge_.reset();domain_.release(this);return result;', 'charge_.reset();return result;', 5),
    (H, ' || c.peer.transport!=peer_.transport', '', 8),
    (H, ' ||\n                c.peer.session!=peer_.session', '', 57),
    (H, ' || c.peer.principal!=peer_.principal', '', 58),
    (H, ' || g.pending->local_session!=session', ' || (static_cast<void>(session),false)', 59),
    (H, 'g.pending_startable=false;\n        const auto s=g.control->start_local', 'const auto s=g.control->start_local', 15),
    (H, 'r.status==Status::ok && !r.duplicate', 'r.status==Status::ok', 24),
    ('maintenance_interlock.hpp', 'return native_.verify_audio_unbound(g.lease,g.token);', 'return Status::ok;', 15),
    (H, 'g.pending_startable=false;close_gate();cleanup_pending(g);', 'g.pending_startable=false;cleanup_pending(g);', 27),
    (H, ' || g.safety.verify_quiescent(g.epoch)!=Status::ok', '', 63),
    (H, ' || now>=g.retire_deadline', '', 74),
    (H, 'g.control->protect();close_gate();return s;} // ambiguous native attach', 'g.control->protect();close_gate();destroy_graph();return release_charge(s);} // ambiguous native attach', 68),
    (H, 'Ledger,PresetReferences>;', 'Ledger,false>;', 130),
    (H, 'return graph_->control->reported_selection(epoch,generation);', '(void)epoch;(void)generation;const auto h=graph_->control->last_committed_selection();return h?h->preset:contracts::PresetReference{};', 147),
    (H, 'if (g.effect_key!=key) g.effect_origin_us=committed_at;', 'g.effect_origin_us=committed_at;', 143),
    ('runtime_control.hpp', 'static constexpr bool supports_manual_reference=PresetReferences;', 'static constexpr bool supports_manual_reference=false;', 189),
    ('luma/control/light_scene_owner.hpp', 'if (committed_) committed_->preset={};', '(void)committed_;', 191),
    ('runtime_control.hpp', 'if (!auth_.permits(p.command) || !permits_preset_reference<Commit>(auth_,p.command)) return Status::unauthorized;', 'if (!auth_.permits(p.command)) return Status::unauthorized;', 239),
    ('preset_catalog_access.hpp', 'if (auto s=final_gate(request,resolved.get()->patch());s!=Status::ok) return s;', '(void)final_gate;', 184),
    ('preset_catalog_access.hpp', 'if (!canonical.ok() || canonical.get()->view()!=token)', 'if (!canonical.ok())', 218),
    ('preset_catalog_access.hpp', 'if (auto s=check(request,CatalogAction::observe);s!=Status::ok) return R::failure(s);\n        const auto current=store_.stamp();', 'const auto current=store_.stamp();', 223),
]
# CMake owns four disjoint contiguous partitions. Never let an empty or
# out-of-bounds range masquerade as a zero-mutant PASS.
assert len(CASES)==24, f"Root mutation manifest drift: {len(CASES)}"
if len(sys.argv)==5:
    first,last=int(sys.argv[3]),int(sys.argv[4])
    assert 0<=first<last<=len(CASES), f"invalid mutant slice {first}:{last}"
    selected=CASES[first:last]
else:
    assert len(sys.argv)==3, "usage: script root compiler [first last]"
    selected=CASES
for header, old, new, expected in selected:
    source = ROOT/'firmware/components/control/include'/header if header.startswith('luma/') else APP/header
    original = source.read_text()
    if original.count(old)!=1:
        raise AssertionError(f'missing/ambiguous anchor: {old}')
    with tempfile.TemporaryDirectory(prefix='luma-root-mutant-') as tmp:
        work = pathlib.Path(tmp)
        for p in APP.glob('*.hpp'):
            (work/p.name).write_bytes(p.read_bytes())
        (work/header).parent.mkdir(parents=True,exist_ok=True)
        (work/header).write_text(original.replace(old,new,1))
        binary = work/'probe'
        cmd = [COMPILER,'-std=c++20','-Os','-fno-exceptions','-fno-rtti','-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror',
               '-fsanitize=undefined','-fno-sanitize-recover=all','-pthread','-I',str(work),'-I',str(APP)]
        for module in ('contracts','resources','control','platform','render','audio_dsp','domain','effects','storage'):
            cmd.extend(['-I',str(ROOT/'firmware/components'/module/'include')])
        cmd.extend([str(APP/'tests/runtime_root_test.cpp'),'-o',str(binary)])
        # Full Root fixture is expensive under concurrent compiler-backed mutants;
        # bounded compiler watchdog does not relax the exact assertion exit.
        subprocess.run(cmd,check=True,timeout=120)
        result = subprocess.run([str(binary)],capture_output=True,text=True,timeout=15)
        if result.returncode!=expected or result.stderr.strip()!=f'assertion {expected}':
            raise AssertionError(f'{old}: expected {expected}, got {result.returncode}: {result.stderr}')
        print(f'{header}: {old!r} rejected at {expected}',flush=True)
