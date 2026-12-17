"""One consolidated verification procedure for WattWise Visual Edition 1.1.0-rc3.
Run on Linux without arguments or native Windows with --windows. Python >=3.10.
The legacy snapshot is executed separately; current persistent tests use the final executable.
"""
import hashlib
import json
import os
import pathlib
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

root=pathlib.Path(__file__).resolve().parent.parent
windows=sys.argv[1:]==['--windows']
if sys.argv[1:] not in ([],['--windows']) or windows!=(os.name=='nt'):
    raise SystemExit('Use --windows on native Windows only; no arguments on Linux')
if sys.version_info<(3,10):raise SystemExit('Python 3.10 or newer required for verification tooling')
os.chdir(root)
out=root/('native-evidence/final' if windows else 'evidence/visual-cpp/run')
out.mkdir(parents=True,exist_ok=True)
log=[];summary={'release':'1.1.0-rc3','platform':platform.platform(),'status':'RUNNING','groups':{},'strict_builds':0,'compiler_diagnostics':0}
flags='-std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2'.split()

def flush():
    (out/'execution.txt').write_text('\n'.join(log)+'\n',encoding='utf-8')
    (out/'summary.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf-8')

def require(ok,message):
    log.append(('PASS ' if ok else 'FAIL ')+message);flush()
    if not ok:raise RuntimeError(message)

def run(name,argv,cwd=root,data=None,allow_stderr=False,timeout=240):
    args=[str(a) for a in argv]
    log.append(name+': '+json.dumps(args,ensure_ascii=False)+'\ncwd='+str(cwd));flush()
    p=subprocess.run(args,cwd=cwd,input=data,capture_output=True,timeout=timeout)
    (out/(name+'-stdout.txt')).write_bytes(p.stdout);(out/(name+'-stderr.txt')).write_bytes(p.stderr)
    log.append(f'{name} exit={p.returncode}; stdout_bytes={len(p.stdout)}; stderr_bytes={len(p.stderr)}');flush()
    if p.returncode or (p.stderr and not allow_stderr):raise RuntimeError(f'{name} failed; see raw logs')
    return p.stdout.replace(b'\r\n',b'\n')

def counts(data):
    line=data.decode('utf-8').splitlines()[-1];m=re.match(r'(\d+)/(\d+) passed(?:; (\d+) skipped; (\d+) failed)?',line)
    if not m:raise RuntimeError('Unexpected test summary '+line)
    passed,total,skipped,failed=m.groups();passed,total=int(passed),int(total);return {'passed':passed,'failed':int(failed or total-passed),'skipped':int(skipped or 0)}

def record(name,data,expected):
    c=counts(data);require(c['passed']+c['skipped']==expected and not c['failed'],name+' expected test count and no failures');summary['groups'][name]=c;flush()

def verify_sources():
    manifest=root/'RELEASE-SOURCES.sha256';lines=manifest.read_text(encoding='utf-8').splitlines();seen=set()
    for line in lines:
        expected,rel=line.split('  ',1);path=root/rel
        require(rel not in seen and path.is_file() and hashlib.sha256(path.read_bytes()).hexdigest()==expected,'source fingerprint '+rel);seen.add(rel)
    needed={p.relative_to(root).as_posix() for d in ('src','include','prototype','tests','dashboard') for p in (root/d).rglob('*') if p.is_file() and '__pycache__' not in p.parts and p.suffix not in ('.pyc',)}
    require(needed<=seen and 'historical/M02-R1-regression.zip' in seen,'manifest covers all source, tests and historical snapshot');summary['source_fingerprints']=len(seen)

try:
    verify_sources();version=run('compiler-version',['g++','--version']);target=run('compiler-target',['g++','-dumpmachine'])
    summary['compiler']=version.decode('utf-8').splitlines()[0];summary['target']=target.decode().strip();summary['python']=sys.version.split()[0];flush()
    if windows:require(b'mingw' in target.lower(),'native MinGW target')
    with tempfile.TemporaryDirectory(prefix='WattWise verification ') as scratch:
        work=pathlib.Path(scratch)
        if os.name!='nt':work.chmod(0o755)
        legacy=work/'frozen M02-R1';legacy.mkdir()
        with zipfile.ZipFile(root/'historical/M02-R1-regression.zip') as z:
            # This is the signed release source snapshot, not an arbitrary user archive.
            for info in z.infolist():
                path=pathlib.PurePosixPath(info.filename)
                if path.is_absolute() or '..' in path.parts:raise RuntimeError('Unsafe historical snapshot path')
            z.extractall(legacy)
        # Separate exact historical workflow. Include raw old-interface evidence in final audit folder.
        try:
            old=run('historical-runner',[sys.executable,'tests/verify_m02_r1.py',*(['--windows'] if windows else [])],cwd=legacy,timeout=360)
        finally:
            old_evidence=legacy/('native-evidence/m02-r1' if windows else 'evidence/m02-r1/run')
            if old_evidence.exists():shutil.copytree(old_evidence,out/'historical-m02-r1',dirs_exist_ok=True)
        require(b'376 original checks/cases; 68 new C++ checks;' in old and b'14 separate Decimal comparisons passed.' in old,'historical runner completed all baseline gates')
        old_cli=counts((out/'historical-m02-r1/cli-m02-r1-stdout.txt').read_bytes());old_fs=counts((out/'historical-m02-r1/recovery-fs-failure-stdout.txt').read_bytes());summary['historical_only']={'passed':444+old_cli['passed']+old_fs['passed'],'failed':0,'skipped':old_cli['skipped']+old_fs['skipped'],'strict_builds':6,'decimal_comparisons':14};flush()
        # The same M02 unit and persistent CLI tests now exercise the CURRENT repository and UI.
        base=['src/'+x+'.cpp' for x in ('appliance','appliance_catalog','energy_calculator','input_reader','tariff','analytics','csv_codec','repositories','history','forecast','forecast_evaluation','scenario','sustainability','presentation')]
        allsrc=base+['src/report_writer.cpp']
        def executable(name):return work/(name+('.exe' if windows else ''))
        objects={};summary['strict_translation_units']=0
        def build(name,sources):
            dst=executable(name);linked=[]
            for source in sources:
                if source not in objects:
                    tag=source.replace('/','-').removesuffix('.cpp');obj=work/(tag+'.o')
                    raw=run(tag+'-compile',['g++',*flags,'-Iinclude','-c',source,'-o',obj]);require(not raw,tag+' zero compiler output/diagnostics');objects[source]=obj;summary['strict_translation_units']+=1;flush()
                linked.append(objects[source])
            raw=run(name+'-build',['g++',*flags,*linked,'-o',dst]);require(not raw,name+' zero link output/diagnostics');summary['strict_builds']+=1;flush();return dst
        # Distinct service checkpoint build, without linking the report writer.
        m03=build('m03-checkpoint',base+['tests/test_m03_checkpoint.cpp']);m03_data=work/'m03-data';m03_data.mkdir();m03_out=run('m03-checkpoint',[m03,m03_data]);summary['m03_checkpoint_repeat']=counts(m03_out);require(not summary['m03_checkpoint_repeat']['failed'],'M03 service-only checkpoint passed (overlaps final checks)')
        current=build('wattwise',allsrc+['src/main.cpp']);old_current=build('current-m02-tests',allsrc+['tests/test_m02.cpp','tests/test_m02_r1.cpp']);final=build('final-tests',allsrc+['tests/test_final.cpp']);
        record('current_m02_units',run('current-m02-tests',[old_current]),196)
        current_dir=out/'current-m02';current_dir.mkdir(exist_ok=True)
        record('current_m02_cli',run('current-m02-cli',[sys.executable,'tests/test_cli_m02.py',current,current_dir]),13)
        record('current_m02_r1_cli',run('current-m02-r1-cli',[sys.executable,'tests/test_cli_m02_r1.py',current,current_dir]),13)
        record('current_m02_fs_failure',run('current-m02-fs-failure',[sys.executable,'tests/test_recovery_fs_failure.py',current,current_dir]),2)
        final_data=work/'final-data';final_data.mkdir();new_unit=run('final-tests',[final,final_data]);record('new_final_units',new_unit,85)
        final_cli=out/'current-final-cli';final_cli.mkdir(exist_ok=True);record('new_final_cli',run('final-cli',[sys.executable,'tests/test_cli_final.py',current,final_cli]),12)
        record('new_final_real_fs',run('final-fs-failure',[sys.executable,'tests/test_final_fs_failure.py',current,final_cli]),2)
        d007=out/'ww-d007';d007.mkdir(exist_ok=True);record('ww_d007',run('ww-d007',[sys.executable,'tests/test_report_isolation.py',current,d007]),33)
        visual=build('visual-tests',allsrc+['tests/test_visual.cpp']);visual_data=work/'visual-data';visual_data.mkdir();record('visual_units',run('visual-tests',[visual,visual_data]),50)
        visual_cli=out/'visual-cli';visual_cli.mkdir(exist_ok=True);record('visual_cli',run('visual-cli',[sys.executable,'tests/test_cli_visual.py',current,visual_cli]),13)
        overflow_ref=build('browser-overflow-reference',base+['tests/test_browser_overflow_reference.cpp'])
        summary['browser_overflow_reference']=counts(run('browser-overflow-reference',[overflow_ref]));require(summary['browser_overflow_reference']['passed']==2 and not summary['browser_overflow_reference']['failed'],'D009 C++ reference checks passed (separate from current total)')
        summary['final_decimal_comparisons']=json.loads((final_cli/'final-cli-summary.json').read_text())['decimal_comparisons']
        # Keep a runnable build outside the disposable verifier workspace, including on Windows.
        build_dir=root/'build';build_dir.mkdir(exist_ok=True);shutil.copy2(current,build_dir/current.name)
        summary['current_totals']={k:sum(v[k] for v in summary['groups'].values()) for k in ('passed','failed','skipped')}
        summary['status']='PASS';flush()
except Exception as exc:
    summary['status']='FAIL';summary['error']=str(exc);flush();print('Verification failed:',exc,file=sys.stderr);raise SystemExit(1)
print(json.dumps(summary,indent=2))
