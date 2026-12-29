"""Exact assertion exit probes of bootstrap sequencing and failure fences."""
import argparse
from pathlib import Path
import subprocess
import tempfile

p = argparse.ArgumentParser()
p.add_argument('--root', type=Path, required=True)
p.add_argument('--compiler', required=True)
a = p.parse_args()
root = a.root.resolve()
network = root / 'firmware/components/network/include'
contracts = root / 'firmware/components/contracts/include'
header = 'luma/network/mqtt_bootstrap.hpp'
source = (network / header).read_text()
test = root / 'tests/unit/mqtt_bootstrap_test.cpp'
mutants = (
    ('offline ordering', 'case Phase::offline:return kind==Kind::offline;', 'case Phase::offline:return kind==Kind::offline || kind==Kind::online;'),
    ('subscription ticket', 'ticket!=SubscriptionTicket{session_,sub_role()}', '(void(ticket),false)'),
    ('subscription packet', 'packet!=subscription_packet_', 'packet==0'),
    ('subscription qos', 'granted_qos!=1', 'granted_qos>1'),
    ('same version', 'bound_ && version!=version_', 'false'),
    ('publication freshness', 'if (bound_) {if (auto s=gate_.fresh(session_,version_);s!=Status::ok) return s;}', '(void)bound_;'),
    ('ACK scope', 'if (!gate_.verified(session_,topics_) || !gate_.permits_publish(session_,view.kind,topic.get()->view())) return Status::unauthorized;\n        if (!clock(gate_.now_us()))', 'if (!gate_.verified(session_,topics_)) return Status::unauthorized;\n        if (!clock(gate_.now_us()))'),
    ('post-validation deadline', 'return last_<expires_?Status::ok:Status::timeout;', 'return last_<=expires_?Status::ok:Status::timeout;'),
    ('native close proof', 'if (!gate_.closed(session)) return Status::busy;', '(void)session;'),
    ('online ACK readiness', 'phase_==Phase::ready && session==session_', '(phase_==Phase::ready || phase_==Phase::online) && session==session_'),
    ('readiness freshness', 'if (auto s=fresh();s!=Status::ok) return s;', '(void)bound_;'),
    ('native-copy deadline', 'if (owner.last_>=owner.expires_) return R::failure(Status::timeout);', '(void)owner;'),
    ('native-copy rollback', 'if (!owner.clock(owner.gate_.now_us())) return R::failure(Status::conflict);', '(void)owner.gate_.now_us();'),
    ('stage handoff clock', 'if (auto s=check(handoff);s!=Status::ok) return s;\n        // The bridge still supplies the immutable session expiry.', '// The bridge still supplies the immutable session expiry.'),
    ('service handoff clock', 'if (auto s=check(handoff);s!=Status::ok) return s;\n        const auto status=lane_.service', 'const auto status=lane_.service'),
    ('matched ACK clock', 'if (!clock(now)) return Status::conflict;\n            if (last_>=expires_) return Status::timeout;', '(void)now;'),
)
for label, old, new in mutants:
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        dest = tmp / header
        dest.parent.mkdir(parents=True)
        dest.write_text(source.replace(old, new, 1))
        exe = tmp / 'probe'
        subprocess.run([a.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', '-I', str(tmp), '-I', str(network), '-I', str(contracts), str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)', flush=True)
print(f'{len(mutants)} exact assertion detections')
