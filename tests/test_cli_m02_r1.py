"""Focused WW-D005/D006 console regressions; synthetic fixtures only."""
import hashlib
import json
import os
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()
evidence = pathlib.Path(sys.argv[2]).resolve()
evidence.mkdir(parents=True, exist_ok=True)
passed = failed = skipped = calls = 0
execution = []


def require(condition, context):
    if not condition:
        raise RuntimeError(context)


def run(cwd, data):
    global calls
    calls += 1
    result = subprocess.run([str(exe)], input=data.encode('utf-8'), capture_output=True,
                            cwd=cwd, timeout=30)
    name = f'r1-cli-process-{calls:02d}'
    (evidence / (name + '-stdout.txt')).write_bytes(result.stdout)
    (evidence / (name + '-stderr.txt')).write_bytes(result.stderr)
    execution.append({'process': name, 'cwd': str(cwd), 'exit': result.returncode,
                      'input': data, 'stdout_bytes': len(result.stdout),
                      'stderr_bytes': len(result.stderr)})
    (evidence / 'r1-cli-processes.json').write_text(json.dumps(execution, indent=2), encoding='utf-8')
    require(result.returncode == 0 and not result.stderr, (result.returncode, result.stderr))
    return result.stdout.decode('utf-8').replace('\r\n', '\n')


def snapshot(path):
    return {p.name: ('directory' if p.is_dir() else 'file', p.read_bytes() if p.is_file() else b'')
            for p in path.iterdir()}


def fingerprint(snap):
    return {name: [kind, hashlib.sha256(data).hexdigest()] for name, (kind, data) in sorted(snap.items())}


def check(name, fn, skip_reason=None):
    global passed, failed, skipped
    if skip_reason is not None:
        skipped += 1
        print(f'SKIP {name}: {skip_reason}')
        return
    try:
        fn()
        passed += 1
        print('PASS ' + name)
    except Exception as exc:
        failed += 1
        print(f'FAIL {name}: {exc!r}')


def add(name):
    return f'1\n{name}\nCategory\n1000\n1\n5\n'


def no_success(out):
    require('Dataset operation rejected:' in out and 'backup recovered.' not in out, out)


with tempfile.TemporaryDirectory(prefix='wattwise M02 R1 ') as tmp:
    root = pathlib.Path(tmp)
    target = root / 'real dataset'
    setup = run(root, '1\nreal dataset\n1\n' + add('A') + add('B') +
                '7\n1\n100\n7\n1\n7\n2\n200\n2\n100\n4\n6\n1\n0\n')
    require('Added ID 2; saved.' in setup and setup.count('Tariff configuration saved.') == 2, setup)
    before = snapshot(target)
    link = root / 'linked dataset'
    skip = None
    try:
        link.symlink_to(target, target_is_directory=True)
        require(link.is_symlink(), 'symlink creation did not produce a symlink')
    except (OSError, NotImplementedError) as exc:
        if os.name != 'nt' or (isinstance(exc, OSError) and getattr(exc, 'winerror', None) not in (1, 5, 50, 1314)):
            raise
        skip = f'Windows directory symbolic-link creation unavailable: {exc}'

    def link_case(mode, path, tail):
        out = run(root, f'{mode}\n{path}\n{tail}0\n')
        no_success(out)
        require('Dataset: synthetic' not in out, out)
        require(snapshot(target) == before, 'canonical/backup/evidence bytes changed')

    check('D006 appliance symlink recovery leaves all files unchanged',
          lambda: link_case(3, link, '1\n'), skip)
    check('D006 tariff symlink recovery leaves all files unchanged',
          lambda: link_case(5, link, '1\n'), skip)
    check('D006 trailing separator cannot bypass recovery path policy',
          lambda: link_case(3, str(link) + '/', '1\n'), skip)
    check('D006 dot suffix cannot bypass recovery path policy',
          lambda: link_case(5, str(link) + '/.', '1\n'), skip)
    check('D006 ordinary open uses identical symlink policy',
          lambda: link_case(2, link, ''), skip)
    check('D006 diagnostics use identical symlink policy',
          lambda: link_case(6, link, '0\n'), skip)

    def replacement_link():
        dest = root / 'unwanted replacement'
        link_case(4, link, f'{dest}\n1\n1\n')
        require(not dest.exists(), 'rejected replacement created a directory')
    check('D006 replacement source uses identical symlink policy', replacement_link, skip)

    def parent_link():
        child = target / 'nested'
        child.mkdir()
        try:
            out = run(root, f'1\n{link / "nested" / "new dataset"}\n1\n0\n')
            no_success(out)
            require(not (child / 'new dataset').exists(), 'rejected create mutated target')
        finally:
            child.rmdir()
        require(snapshot(target) == before, 'parent-link operation changed target')
    check('D006 linked ancestor creation rejected before writing', parent_link, skip)
    (evidence / 'r1-symlink-file-comparison.json').write_text(json.dumps({
        'before': fingerprint(before), 'after': fingerprint(snapshot(target)),
        'platform_skip': skip}, indent=2), encoding='utf-8')

    def invalid_path():
        out = run(root, '3\nmissing dataset\n1\n5\nreal dataset/metadata.csv\n1\n0\n')
        require(out.count('Dataset operation rejected:') == 2 and 'backup recovered.' not in out, out)
        require(not (root / 'missing dataset').exists() and snapshot(target) == before, 'invalid path wrote files')
    check('D006 missing and non-directory paths rejected without writes', invalid_path)

    def appliance_recovery():
        out = run(root, '3\nreal dataset\n1\n2\n9\n0\n')
        require('Appliance backup recovered.' in out and 'Dataset operation rejected:' not in out and
                'Current files verified' in out and 'ID 1 | A' in out and 'ID 2 | B' not in out, out)
        require((target / 'appliances.csv').read_bytes() == before['appliances.csv.bak'][1] and
                (target / 'appliances.csv.damaged').read_bytes() == before['appliances.csv'][1] and
                (target / 'metadata.csv').read_bytes() == before['metadata.csv'][1], 'record recovery mismatch')
        (evidence / 'r1-appliance-recovery.txt').write_text(out, encoding='utf-8')
    check('D006 ordinary appliance recovery verified before success', appliance_recovery)

    def tariff_recovery():
        out = run(root, '5\nreal dataset\n1\n8\n30\n1\n9\n0\n')
        require('Tariff backup recovered.' in out and 'Dataset operation rejected:' not in out and
                'Current files verified' in out and 'Estimated bill: INR 1150.00' in out, out)
        require((target / 'tariff.csv').read_bytes() == before['tariff.csv.bak'][1] and
                (target / 'tariff.csv.damaged').read_bytes() == before['tariff.csv'][1] and
                (target / 'metadata.csv').read_bytes() == before['metadata.csv'][1], 'tariff recovery mismatch')
        out2 = run(root, '2\nreal dataset\n8\n30\n1\n0\n')
        require('Estimated bill: INR 1150.00' in out2, out2)
        (evidence / 'r1-tariff-recovery.txt').write_text(out + out2, encoding='utf-8')
    check('D006 ordinary tariff recovery verified and restart bill correct', tariff_recovery)

    def retained_evidence():
        snap = snapshot(target)
        out = run(root, '3\nreal dataset\n1\n5\nreal dataset\n1\n0\n')
        require(out.count('Dataset operation rejected:') == 2 and 'backup recovered.' not in out, out)
        require(snapshot(target) == snap, 'retained evidence changed')
    check('D006 existing diagnostic evidence preserved and no false success', retained_evidence)

    def tariff_roundtrip():
        out = run(root, '2\nreal dataset\n7\n2\n100\n2\n100\n4\n6\n1\n8\n30\n1\n0\n')
        require('Tariff configuration saved.' in out and 'Estimated bill: INR 800.00' in out, out)
        out2 = run(root, '2\nreal dataset\n8\n30\n1\n0\n')
        require('Estimated bill: INR 800.00' in out2, out2)
        (evidence / 'r1-progressive-restart.txt').write_text(out + out2, encoding='utf-8')
    check('D005 progressive configured bill agrees after restart', tariff_roundtrip)

print(f'{passed}/{passed + failed} passed; {skipped} skipped; {failed} failed')
raise SystemExit(bool(failed))
