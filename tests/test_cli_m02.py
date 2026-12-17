"""Persistent CLI integration; all data is synthetic except the empty user-provided class test."""
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()
evidence = pathlib.Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None
count = failed = 0

def run(cwd, data):
    p = subprocess.run([str(exe)], input=data.encode('utf-8'), capture_output=True, cwd=cwd, timeout=30)
    if p.returncode or p.stderr:
        raise RuntimeError(f'CLI exit={p.returncode}; stderr={p.stderr!r}')
    return p.stdout.decode('utf-8').replace('\r\n', '\n')

def check(name, fn):
    global count, failed
    count += 1
    try:
        fn()
        print('PASS '+name)
    except Exception as exc:
        failed += 1
        print('FAIL '+name+': '+repr(exc))

def require(condition, context):
    if not condition:
        raise RuntimeError(context)

def contains(output, *tokens):
    require(all(t in output for t in tokens), (tokens, output))

def add(name, cat, watts, q, h):
    return f'1\n{name}\n{cat}\n{watts}\n{q}\n{h}\n'

def save_evidence(name, out):
    if evidence:
        (evidence / name).write_text(out, encoding='utf-8', newline='\n')

with tempfile.TemporaryDirectory(prefix='wattwise M02 ') as tmp:
    root = pathlib.Path(tmp)
    def fixture_a():
        out = run(root, '1\nfixture A\n1\n'+add('Fan','Cooling',75,2,8)+add('LED','Lighting',10,5,5)+add('Refrigerator','Kitchen',150,1,10)+add('Washing machine','Laundry',500,1,1)+'5\n6\n28\n6\n29\n6\n30\n6\n31\n8\n30\n7\n1\n100\n7\n1\n8\n30\n1\n7\n2\n100\n3\n50\n4\n100\n6\n8\n1\n8\n30\n1\n9\n0\n')
        contains(out,'Dataset: synthetic','Household total: 3.450 kWh','96.600 kWh','100.050 kWh','103.500 kWh','106.950 kWh','Estimated bill: N/A','Estimated bill: INR 824.50','Estimated bill: INR 628.00','Current files verified')
        save_evidence('fixture-a-cli.txt',out)
    check('fixture A energy and both tariffs',fixture_a)
    def fixture_b():
        out = run(root, '1\nfixture B\n1\n'+add('Bulbs','Lighting',10,4,6)+add('Fans','Cooling',75,3,8)+add('Laptop','Electronics',65,1,5)+add('TV','Electronics',100,1,4)+add('Heater','Other',2000,1,1)+'5\n6\n30\n7\n2\n100\n3\n100\n4\n200\n6\n8\n1\n8\n30\n1\n0\n')
        contains(out,'4.765 kWh','142.950 kWh','Electronics: 21.750 kWh','ID 5 | Heater: 60.000 kWh','ID 2 | Fans: 54.000 kWh','Estimated bill: INR 757.70')
        require(out.index('ID 5 | Heater: 60.000') < out.index('ID 2 | Fans: 54.000'),out)
        save_evidence('fixture-b-cli.txt',out)
    check('fixture B energy ranking category and tariff',fixture_b)
    def restart():
        out = run(root,'2\nfixture A\n6\n30\n8\n30\n1\n4\n4\n0\n')
        contains(out,'Dataset: synthetic','103.500 kWh','628.00','Removed ID 4; saved.')
        out2 = run(root,'2\nfixture A\n'+add('New','Other',10,1,1)+'2\n0\n')
        contains(out2,'Added ID 5; saved.','ID 5 | New')
        require('ID 4 | Washing machine' not in out2,out2)
        save_evidence('restart-cli.txt',out+out2)
    check('restart and deleted highest ID nonreuse',restart)
    def utf8():
        out=run(root,'1\nUTF8 dataset\n1\n'+add('Fan, "Hall"','कूलिंग',75,2,8)+'0\n')
        out+=run(root,'2\nUTF8 dataset\n2\n5\n0\n')
        contains(out,'Fan, "Hall"','कूलिंग','1.200 kWh')
        raw=(root/'UTF8 dataset'/'appliances.csv').read_bytes()
        require(b'"Fan, ""Hall"""' in raw and 'कूलिंग'.encode() in raw,raw)
        save_evidence('utf8-cli.txt',out)
        if evidence:
            (evidence/'utf8-appliances.csv').write_bytes(raw)
    check('UTF8 and escaped quotes persisted across restart',utf8)
    def zero_and_absent():
        out=run(root,'1\nzero dataset\n1\n8\n30\n7\n1\n-1e-999\n-0.0e10\n-1e-9999\n0\n1\n8\n30\n1\n0\n')
        contains(out,'Estimated bill: N/A','Estimated bill: INR 0.00')
        require(out.count('Invalid number;')==2,out)
        out=run(root,'2\nzero dataset\n8\n30\n1\n7\n0\n1\n8\n30\n0\n')
        contains(out,'Estimated bill: INR 0.00','Estimated bill: N/A')
    check('unconfigured and configured zero distinction with underflow retry',zero_and_absent)
    def underflow():
        out=run(root,'1\nnumeric dataset\n1\n'+add('A','B',10,1,'-1e-999\n-1e-9999\n-0.0e10')+'5\n3\n1\nNew\nB\n20\n1\n-1e-999\n:cancel\n2\n0\n')
        contains(out,'Added ID 1; saved.','ID 1 | A','0 h/day','0.000 kWh','Cancelled; no changes.')
        require(out.count('Invalid number;')==3 and '-0 h/day' not in out and '-0.000 kWh' not in out and 'Edited ID' not in out,out)
    check('WW-D004 addition edit cancellation persisted',underflow)
    def eof():
        out=run(root,'1\neof dataset\n1\n1\nA\nB\n10\n')
        require('Added ID' not in out,out)
        contains(run(root,'2\neof dataset\n2\n0\n'),'No appliances.')
    check('EOF during record entry does not save partial row',eof)
    check('EOF startup',lambda:require('Dataset:' not in run(root,''),'unexpected dataset'))
    def invalid():
        out=run(root,'1\ninvalid dataset\n1\n99\n1x\n1\nA\nB\n75W\n75\n2.5\n2\n25\n8\n5\n0\n')
        contains(out,'Invalid integer','Invalid number','Added ID 1; saved.','1.200 kWh')
    check('whole-token parsing retries',invalid)
    def household():
        out=run(root,'1\nempty household\n2\n2\n0\n')
        contains(out,'Dataset: household','not verified meter readings','No appliances.')
        contains(run(root,'2\nempty household\n2\n0\n'),'Dataset: household')
    check('explicit new household classification',household)
    def recover():
        p=root/'fixture A'; before=(p/'metadata.csv').read_bytes();(p/'appliances.csv').write_bytes(b'broken\n')
        out=run(root,'2\nfixture A\n0\n');contains(out,'Dataset operation rejected')
        require((p/'appliances.csv').read_bytes()==b'broken\n','original overwritten')
        out+=run(root,'3\nfixture A\n1\n2\n0\n');contains(out,'Appliance backup recovered','Dataset: synthetic')
        require((p/'metadata.csv').read_bytes()==before and (p/'appliances.csv.damaged').read_bytes()==b'broken\n','mark or original altered')
        save_evidence('recovery-cli.txt',out)
    check('explicit appliance backup recovery preserves authority',recover)
    def replacement():
        p=root/'fixture B';(p/'metadata.csv').write_bytes(b'broken\n');out=run(root,'2\nfixture B\n6\nfixture B\n0\n4\nfixture B\nreplacement B\n1\n1\n2\n0\n')
        contains(out,'Dataset operation rejected','Diagnostic only','provenance uncertain','Dataset: synthetic','ID 5 | Heater')
        require((p/'metadata.csv').read_bytes()==b'broken\n','corrupt original overwritten')
        save_evidence('replacement-cli.txt',out)
    check('fail closed metadata and explicit diagnostic replacement',replacement)
    def write_fail():
        run(root,'1\nwrite failure\n1\n0\n');p=root/'write failure';(p/'appliances.csv.bak').mkdir()
        out=run(root,'2\nwrite failure\n'+add('A','B',1,1,1)+'0\n')
        contains(out,'Operation rejected','Dataset frozen')
        require('Added ID 1; saved.' not in out and (p/'metadata.csv').read_bytes().endswith(b',synthetic,1\n') and (p/'appliances.csv.tmp').exists(),out)
        save_evidence('failure-cli.txt',out)
    check('forced write failure burns reserved ID without claiming success',write_fail)
print(f'{count-failed}/{count} passed')
raise SystemExit(bool(failed))
