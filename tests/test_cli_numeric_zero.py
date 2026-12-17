"""WW-D004 CLI regressions; independent of the unchanged M01 integration suite."""
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()
add = '1\n1\nA\nB\n10\n1\n'
edit = add + '2\n3\n1\nNew\nC\n20\n1\n'
zero_output = ['ID 1 | A | B | 10 W | quantity 1 | 0 h/day', 'ID 1 | A: 0.000 kWh', 'Household total: 0.000 kWh']
original = ['ID 1 | A | B | 10 W | quantity 1 | 2 h/day', 'Household total: 0.020 kWh']
negative_zero = ['-0 h/day', '-0.000 kWh']
cases = [
    ('negative underflow add retry', add + '-1e-999\n-1e-9999\n-0.25\n0.5\n2\n5\n0\n', ['Added ID 1.', '0.5 h/day', 'Household total: 0.005 kWh'], negative_zero, 3),
    ('negative underflow add cancel', add + '-1e-999\n:cancel\n2\n0\n', ['Record entry cancelled; no changes.', 'No appliances.'], ['Added ID'], 1),
    ('negative underflow edit cancel', edit + '-1e-9999\n:cancel\n2\n5\n0\n', original + ['Record entry cancelled; no changes.'], ['Edited ID', 'ID 1 | New'], 1),
    ('negative underflow edit EOF', edit + '-1e-999\n', ['Record entry cancelled; no changes.', 'Session ended. Records not saved.'], ['Edited ID'], 1),
    ('negative underflow edit retry', edit + '-1e-999\n-0.0e10\n2\n5\n6\n31\n0\n', ['Edited ID 1.', 'ID 1 | New | C | 20 W | quantity 1 | 0 h/day', 'ID 1 | New: 0.000 kWh'], negative_zero + ['Added ID 2'], 1),
    ('numeric full token and hours bounds', add + '-0junk\n-0e\n24.001\n2.4e1\n2\n5\n0\n', ['24 h/day', 'Household total: 0.240 kWh'], negative_zero, 3),
    ('positive underflow documented', add + '1e-999\n2\n5\n0\n', zero_output, negative_zero, 0),
    ('negative underflow power retry', '1\n1\nA\nB\n-1e-999\n-0\n10\n1\n0\n2\n5\n0\n', zero_output, negative_zero, 2),
]
for token in ('0', '+0', '-0', '-0.0e10', '-00.00E-9999'):
    cases.append(('canonical zero ' + token, add + token + '\n2\n5\n6\n31\n0\n', zero_output, negative_zero, 0))
failed = 0
with tempfile.TemporaryDirectory() as cwd:
    for name, data, required, forbidden, invalid_count in cases:
        p = subprocess.run([str(exe)], input=data.encode('utf-8'), capture_output=True, cwd=cwd, timeout=10)
        output = p.stdout.decode('utf-8', errors='strict')
        ok = (p.returncode == 0 and not p.stderr and all(s in output for s in required)
              and not any(s in output for s in forbidden) and output.count('Invalid number;') == invalid_count
              and not list(pathlib.Path(cwd).iterdir()))
        print(('PASS ' if ok else 'FAIL ') + name)
        if not ok:
            failed += 1
            print(repr(output), repr(p.stderr), p.returncode)
print(f'{len(cases)-failed}/{len(cases)} passed')
raise SystemExit(bool(failed))
