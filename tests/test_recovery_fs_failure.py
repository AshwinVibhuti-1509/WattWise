"""Supplementary real Linux sticky-directory rename failure, no production fault hooks.
Only runs where the verifier is already root; child CLI drops to an unprivileged UID.
Never elevate privileges to run this test. Windows and ordinary Linux users skip it.
"""
import json
import os
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()
evidence = pathlib.Path(sys.argv[2]).resolve()
if sys.platform != 'linux' or os.geteuid() != 0:
    for kind in ('appliance', 'tariff'):
        print(f'SKIP {kind} post-staging filesystem denial: requires an already-root Linux test sandbox to drop child privileges')
    print('0/0 passed; 2 skipped; 0 failed')
    raise SystemExit(0)


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def cli(cwd, label, data, unprivileged=False):
    # Absolute path and argument-based invocation; no shell. Restrict privileges
    # only for the child, operating on disposable synthetic fixtures.
    options = {'user': 65534, 'group': 65534, 'extra_groups': []} if unprivileged else {}
    result = subprocess.run([str(exe)], input=data.encode('utf-8'), capture_output=True,
                            cwd=cwd, timeout=30, **options)
    (evidence / (label + '-stdout.txt')).write_bytes(result.stdout)
    (evidence / (label + '-stderr.txt')).write_bytes(result.stderr)
    (evidence / (label + '-status.json')).write_text(json.dumps({'exit': result.returncode,
        'unprivileged_child': unprivileged, 'input': data}, indent=2), encoding='utf-8')
    require(result.returncode == 0 and not result.stderr, (result.returncode, result.stderr))
    return result.stdout.decode('utf-8')


passed = failed = 0
with tempfile.TemporaryDirectory(prefix='wattwise recovery failure ') as tmp:
    root = pathlib.Path(tmp)
    root.chmod(0o755)
    for kind, mode, canonical in (('appliance', 3, 'appliances.csv'), ('tariff', 5, 'tariff.csv')):
        try:
            setup = cli(root, f'fs-denial-{kind}-setup', f'1\n{kind}\n1\n1\nA\nB\n10\n1\n1\n1\nC\nB\n20\n1\n1\n7\n1\n100\n7\n1\n7\n1\n200\n8\n1\n0\n')
            require('Added ID 2; saved.' in setup and setup.count('Tariff configuration saved.') == 2, setup)
            path = root / kind
            originals = {p.name: p.read_bytes() for p in path.iterdir()}
            # Sticky root-owned directory allows creating staging as nobody but
            # denies renaming root-owned canonical files. This is an actual OS denial.
            path.chmod(0o1777)
            out = cli(root, f'fs-denial-{kind}', f'{mode}\n{kind}\n1\n0\n', True)
            require('Recovery not verified at retaining original' in out and 'canonical=present' in out and
                    '.bak=present' in out and '.recovery=present' in out and '.damaged=missing' in out and
                    'backup recovered.' not in out, out)
            after = {p.name: p.read_bytes() for p in path.iterdir()}
            require(after == dict(originals, **{canonical + '.recovery': originals[canonical + '.bak']}), 'unexpected filesystem changes')
            # Reopen must fail closed because retained staging is unresolved.
            reopened = cli(root, f'fs-denial-{kind}-reopen', f'2\n{kind}\n0\n')
            require('Unresolved write evidence' in reopened and 'Dataset: synthetic' not in reopened, reopened)
            print(f'PASS {kind} actual post-staging rename denial; original and backup retained, staging retained, reopen blocked')
            passed += 1
        except Exception as exc:
            print(f'FAIL {kind} post-staging denial: {exc!r}')
            failed += 1
print(f'{passed}/{passed + failed} passed; 0 skipped; {failed} failed')
raise SystemExit(bool(failed))
