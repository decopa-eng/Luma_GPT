"""Exact assertion-exit probes for the portable MQTT topic boundary."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, required=True)
parser.add_argument('--compiler', required=True)
args = parser.parse_args()
root = args.root.resolve()
network = root / 'firmware/components/network/include'
contracts = root / 'firmware/components/contracts/include'
original = (network / 'luma/network/mqtt_topics.hpp').read_text()
test = root / 'tests/unit/mqtt_topics_test.cpp'
mutants = (
    ('zero identity', 'if (!nonzero || prefix.empty()', 'if ((!nonzero && prefix.empty()) || prefix.empty()'),
    ('prefix character', "|| c=='_' || c=='-'", "|| c=='_' || c=='-' || c=='#'"),
    ('exact topic', 'name!=expected.get()->view()', '!name.starts_with(expected.get()->view())'),
    ('retained command', 'retained || (role==TopicRole::preset_set', '(retained && role==TopicRole::birth) || (role==TopicRole::preset_set'),
    ('preset size', 'payload.size()>17', 'payload.size()>18'),
    ('ingress permission', 'if (!gate.permits_ingress(session,role,name)) return R::failure(Status::unauthorized);', '(void)gate.permits_ingress(session,role,name);'),
    ('publish permission', 'if (!gate_.permits_publish(view.ticket.session,view.kind,topic.get()->view())) return R::failure(Status::unauthorized);', '(void)gate_.permits_publish(view.ticket.session,view.kind,topic.get()->view());'),
    ('cleanup route', 'case PublicationKind::preset_config:case PublicationKind::preset_cleanup:return R::success(TopicRole::preset_config);', 'case PublicationKind::preset_config:case PublicationKind::preset_cleanup:return R::success(TopicRole::preset_state);'),
)
for label, old, new in mutants:
    assert original.count(old) == 1, label
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        dest = tmp / 'luma/network/mqtt_topics.hpp'
        dest.parent.mkdir(parents=True)
        dest.write_text(original.replace(old, new, 1))
        exe = tmp / 'probe'
        subprocess.run([args.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', '-I', str(tmp), '-I', str(network), '-I', str(contracts), str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)')
print(f'{len(mutants)} exact assertion detections')
