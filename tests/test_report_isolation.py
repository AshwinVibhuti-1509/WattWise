"""WW-D007: test actual console exports, full tree snapshots, writes and restart."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

exe = Path(sys.argv[1]).resolve()
evidence = Path(sys.argv[2]).resolve()
evidence.mkdir(parents=True, exist_ok=True)
passed = failed = skipped = 0

def require(ok, detail):
    if not ok:
        raise AssertionError(detail)

def snapshot(root):
    result = {}
    for p in sorted(root.rglob('*')):
        rel = p.relative_to(root).as_posix()
        if p.is_symlink():
            result[rel] = ['link', os.readlink(p)]
        elif p.is_dir():
            result[rel] = ['directory']
        else:
            result[rel] = ['file', hashlib.sha256(p.read_bytes()).hexdigest()]
    return result

def run(root, name, inputs):
    p = subprocess.run([str(exe)], cwd=root, input=inputs.encode(), capture_output=True, timeout=30)
    for suffix, data in [('input',inputs.encode()),('stdout',p.stdout),('stderr',p.stderr),('exit',str(p.returncode).encode())]:
        (evidence/f'd007-{name}-{suffix}.txt').write_bytes(data)
    require(p.returncode == 0 and not p.stderr, (p.returncode,p.stderr))
    return p.stdout.decode('utf-8')

def check(name, action):
    global passed, failed
    try:
        action(); passed += 1; print('PASS '+name)
    except Exception as e:
        failed += 1; print('FAIL '+name+': '+repr(e))

def request(kind, destination):
    if kind=='history': return f'13\n2\n{destination}\n'
    if kind=='analysis': return f'13\n1\n{destination}\n30\n1\n'
    if kind=='forecast': return f'11\n2\n1\n2026-12-11\n3\n1\n1\n{destination}\n'
    if kind=='scenario': return f'12\n30\n1\n2\n6\n1\n1\n{destination}\n'
    raise AssertionError(kind)

success = ('Report saved to new directory.', 'Forecast report saved.', 'Scenario report saved.')
with tempfile.TemporaryDirectory(prefix='WattWise D007 ') as temp:
    root = Path(temp).resolve()
    require('Fresh synthetic demo created and verified' in run(root,'setup','8\ndata\n2\n0\n'), 'setup failed')
    require('Fresh synthetic demo created and verified' in run(root,'other','8\nother\n1\n0\n'), 'second dataset failed')
    (root/'data'/'child').mkdir(); (root/'separate').mkdir(); (root/'existing').mkdir(); (root/'existing'/'keep.txt').write_text('keep'); (root/'collision.staging').mkdir(); (root/'collision.staging'/'keep').write_text('staging evidence')
    def reject(name, kind, dest):
        before = snapshot(root)
        out = run(root,name,'2\ndata\n'+request(kind,dest)+'9\n0\n')
        after = snapshot(root)
        (evidence/f'd007-{name}-snapshot.json').write_text(json.dumps({'before':before,'after':after},indent=2))
        require(before==after,'filesystem changed')
        require('Operation rejected:' in out and 'Current files verified' in out and not any(s in out for s in success) and 'Dataset frozen' not in out,out)
    for kind in ('history','analysis','forecast','scenario'):
        for filename in ('history.csv.tmp','metadata.csv.pending','tariff.csv.bak'):
            name=kind+'-'+filename
            check(name,lambda n=name,k=kind,f=filename:reject(n,k,'data/'+f))
    def reserved_matrix():
        for base in ('metadata.csv','appliances.csv','tariff.csv','history.csv'):
            for suffix in ('','.tmp','.bak','.pending','.recovery','.damaged','.abandoned'):
                name=base+suffix
                reject('reserved-'+name,'history',name)
    check('all 28 reserved names outside dataset also rejected',reserved_matrix)
    aliases=[('equal','data'),('child','data/report'),('nested','data/child/report'),('absolute',str(root/'data'/'history.csv.tmp')),('dot','./data/./history.csv.tmp'),('parent','separate/../data/history.csv.tmp'),('repeat','data//history.csv.tmp'),('other','other/report'),('other-absolute',str(root/'other'/'history.csv.tmp')),('case-reserved','HISTORY.CSV.TMP'),('existing','existing'),('stage','collision')]
    for name,dest in aliases:
        check(name,lambda n=name,d=dest:reject(n,'history',d))
    try:
        (root/'linked').symlink_to(root/'data',target_is_directory=True)
    except (OSError,NotImplementedError) as e:
        for name in ('linked ancestor','linked traversal'):
            print('SKIP '+name+': '+str(e));skipped+=1
    else:
        check('linked ancestor',lambda:reject('link','history','linked/new'))
        check('linked traversal',lambda:reject('link-parent','history','linked/../new'))
    if os.name=='nt':
        check('Windows case alias',lambda:reject('win-case','history','DATA/history.csv.tmp'))
    else:
        # Same logical check on Linux via absolute path; no Windows behavior claimed.
        check('absolute canonical alias',lambda:reject('canonical','history',str(root/'data'/'child'/'../history.csv.tmp')))
    def good(kind,dest):
        before=snapshot(root/'data');out=run(root,'valid-'+kind,'2\ndata\n'+request(kind,dest)+'9\n0\n');require(any(s in out for s in success) and 'Current files verified' in out,out);require((root/dest/'report_metadata.csv').is_file() and before==snapshot(root/'data'),'export or baseline mismatch')
    for kind,dest in [('history','history report'),('analysis','separate/analysis'),('forecast','forecast report'),('scenario','scenario report')]:
        check('valid '+kind,lambda k=kind,d=dest:good(k,d))
    def writes():
        before=(root/'data'/'metadata.csv').read_text();out=run(root,'subsequent-writes','2\ndata\n1\nTest\nOther\n10\n1\n1\n10\n1\n2\n2026-08\n1\n2026-12-11\n20\n7\n1\n10\n7\n1\n9\n0\n');require(all(s in out for s in ('Added ID 6','History saved.','Tariff configuration saved.','Current files verified')),out)
        after=(root/'data'/'metadata.csv').read_text();require(before.rsplit(',',1)[0]==after.rsplit(',',1)[0] and after.strip().endswith(',6'),(before,after));out=run(root,'reopen','2\ndata\n9\n0\n');require('Current files verified' in out,out)
    check('subsequent appliance history tariff writes and reopen',writes)
print(f'{passed}/{passed+failed} passed; {skipped} skipped; {failed} failed')
raise SystemExit(bool(failed))
