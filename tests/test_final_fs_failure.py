"""Actual permission failures in isolated synthetic directories; no elevation required.
Requires already-root Linux so the child can drop privileges. All other platforms skip.
"""
import os, pathlib, subprocess, sys, tempfile, json
exe=pathlib.Path(sys.argv[1]).resolve(); evidence=pathlib.Path(sys.argv[2]).resolve(); evidence.mkdir(parents=True,exist_ok=True)
if sys.platform!='linux' or os.geteuid()!=0:
    for name in ('history post-staging rename denial','report staging permission denial'):
        print('SKIP '+name+': requires already-root Linux sandbox to drop child privileges')
    print('0/0 passed; 2 skipped; 0 failed');raise SystemExit(0)
def call(root,name,text,drop=False):
    args={'user':65534,'group':65534,'extra_groups':[]} if drop else {}
    p=subprocess.run([str(exe)],cwd=root,input=text.encode(),capture_output=True,timeout=30,**args)
    (evidence/(name+'-stdout.txt')).write_bytes(p.stdout);(evidence/(name+'-stderr.txt')).write_bytes(p.stderr);(evidence/(name+'-status.json')).write_text(json.dumps({'input':text,'exit':p.returncode,'unprivileged_child':drop}),encoding='utf-8')
    if p.returncode or p.stderr:raise RuntimeError((p.returncode,p.stderr))
    return p.stdout.decode()
def require(ok,why):
    if not ok:raise RuntimeError(why)
def snap(path):return {p.name:p.read_bytes() for p in path.iterdir() if p.is_file()}
passed=failed=0
with tempfile.TemporaryDirectory(prefix='wattwise final denial ') as tmp:
    root=pathlib.Path(tmp);root.chmod(0o755)
    for name in ('history','report'):
        try:
            call(root,name+'-setup',f'8\n{name}\n1\n0\n');p=root/name;before=snap(p)
            if name=='history':
                p.chmod(0o1777);out=call(root,'history-denial','7\nhistory\n1\n0\n',True)
                require('Recovery not verified at retaining original' in out and '.recovery=present' in out and 'History backup recovered' not in out,out)
                require(snap(p)==dict(before,**{'history.csv.recovery':before['history.csv.bak']}),'originals changed');reopen=call(root,'history-denial-reopen','2\nhistory\n0\n');require('Unresolved write evidence' in reopen,reopen)
            else:
                dest=root/'unwritable';dest.mkdir();dest.chmod(0o555)
                out=call(root,'report-denial','2\nreport\n13\n2\nunwritable/result\n0\n',True)
                require('Operation rejected' in out and 'Report saved to new directory.' not in out,out);require(not list(dest.iterdir()) and snap(p)==before,'report/data mutated');dest.chmod(0o755)
            print('PASS '+name+' real OS permission denial; no false success; originals preserved');passed+=1
        except Exception as exc:
            print('FAIL '+name+': '+repr(exc));failed+=1
print(f'{passed}/{passed+failed} passed; 0 skipped; {failed} failed');raise SystemExit(bool(failed))
