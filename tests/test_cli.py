"""Offline integration checks; Python stdlib only, not a runtime dependency."""
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()
fixture = '1\n1\nFan\nCooling\n75\n2\n8\n1\nLED\nLighting\n10\n5\n5\n1\nRefrigerator\nKitchen\n150\n1\n10\n1\nWashing machine\nLaundry\n500\n1\n1\n5\n6\n28\n6\n29\n6\n30\n6\n31\n0\n'
independent = '1\n1\nBulbs\nLighting\n10\n4\n6\n1\nFans\nCooling\n75\n3\n8\n1\nLaptop\nOffice\n65\n1\n5\n1\nTV\nEntertainment\n100\n1\n4\n1\nHeater\nOther\n2000\n1\n1\n5\n6\n30\n0\n'
cases = [
    ('synthetic reference', fixture, ['Dataset: synthetic', 'appliance_estimate', 'Household total: 3.450 kWh','Household total: 96.600 kWh','Household total: 100.050 kWh','Household total: 103.500 kWh','Household total: 106.950 kWh'], ['Dataset: household']),
    ('auditor reference', independent, ['Dataset: synthetic','Household total: 4.765 kWh','Household total: 142.950 kWh'], ['Dataset: household']),
    ('household empty', '2\n2\n5\n6\n31\n0\n', ['Dataset: household','not verified meter readings','No appliances.','Household total: 0.000 kWh'], ['Dataset: synthetic']),
    ('invalid selection and token', '9\n1abc\n2\n99\n1x\n5\n0\n', ['Invalid integer','Dataset: household','Household total: 0.000 kWh'], ['Added ID']),
    ('numeric retry', '1\n1\nA\nB\n75W\nnan\ninf\n75\n2.5\n2\n8abc\n25\n8\n5\n0\n', ['Invalid number','Invalid integer','Added ID 1.','Household total: 1.200 kWh'], ['Added ID 2']),
    ('cancel add', '1\n1\nA\nB\n75\n2\n:cancel\n2\n0\n', ['Record entry cancelled; no changes.','No appliances.'], ['Added ID']),
    ('CRUD and no reuse', '1\n1\nA\nB\n10\n1\n1\n3\n1\nEdited\nB\n20\n1\n2\n2\n4\n1\n1\nNew\nB\n10\n1\n1\n2\n4\n999\n0\n', ['Added ID 1.','Edited ID 1.','ID 1 | Edited','Removed ID 1.','Added ID 2.','ID 2 | New','Unknown ID.'], []),
    ('rejected edit intact', '1\n1\nA\nB\n10\n1\n1\n3\n1\n\nB\n20\n1\n2\n2\n5\n0\n', ['Operation rejected','ID 1 | A','Household total: 0.010 kWh'], ['Edited ID']),
    ('cancel edit intact', '1\n1\nA\nB\n10\n1\n1\n3\n1\nNew\n:cancel\n2\n0\n', ['Record entry cancelled; no changes.','ID 1 | A'], ['Edited ID']),
    ('invalid period and retry', '1\n6\n0\n32\n2.5\n31\n0\n', ['Invalid integer','Period: 31 day(s)','Household total: 0.000 kWh'], []),
    ('EOF startup', '', ['No dataset created. Nothing saved.'], ['Added ID']),
    ('EOF menu', '1\n', ['Dataset: synthetic','Session ended. Records not saved.'], ['Added ID']),
    ('EOF input', '1\n1\nA\nB\n10\n', ['Record entry cancelled; no changes.','Session ended. Records not saved.'], ['Added ID']),
    ('EOF edit', '1\n1\nA\nB\n10\n1\n1\n3\n1\nNew\n', ['Record entry cancelled; no changes.','Session ended. Records not saved.'], ['Edited ID']),
    ('cancel startup', ':cancel\n', ['No dataset created. Nothing saved.'], ['Dataset: synthetic']),
    ('cancel menu', '1\n:cancel\n0\n', ['Cancelled.','Session ended. Records not saved.'], []),
    ('UTF8 and punctuation', '1\n1\nFan, "Hall"\nकूलिंग\n75\n2\n8\n2\n0\n', ['Fan, "Hall"','कूलिंग','Added ID 1.'], []),
    ('CRLF', '1\r\n1\r\nA\r\nB\r\n10\r\n1\r\n1\r\n5\r\n0\r\n', ['Added ID 1.','Household total: 0.010 kWh'], []),
    ('restart session only', '1\n2\n0\n', ['session-only','No appliances.','Records not saved.'], ['Added ID']),
]
failed = 0
with tempfile.TemporaryDirectory() as cwd:
    for name, data, required, forbidden in cases:
        p = subprocess.run([str(exe)], input=data.encode('utf-8'), capture_output=True, cwd=cwd, timeout=10)
        output = p.stdout.decode('utf-8', errors='replace')
        ok = p.returncode == 0 and not p.stderr and all(s in output for s in required) and not any(s in output for s in forbidden) and not list(pathlib.Path(cwd).iterdir())
        print(('PASS ' if ok else 'FAIL ') + name)
        if not ok:
            print(repr(output), repr(p.stderr), p.returncode)
            failed += 1
print(f'{len(cases)-failed}/{len(cases)} passed')
raise SystemExit(bool(failed))
