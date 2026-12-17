"""Consolidated Studio verification. C++ standard library only; Playwright optional --browser."""
import argparse, hashlib, json, os, pathlib, shutil, subprocess, sys, tempfile, zipfile
root=pathlib.Path(__file__).resolve().parents[1]
a=argparse.ArgumentParser();a.add_argument('--windows',action='store_true');a.add_argument('--browser',action='store_true');a.add_argument('--wasm',action='store_true');args=a.parse_args()
if args.windows!=(os.name=='nt'):a.error('Use --windows only on native Windows')
out=root/('native-evidence/studio' if args.windows else 'evidence/studio-run');out.mkdir(parents=True,exist_ok=True);log=[]
flags='-std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2'.split()
def run(name,command,cwd=root,env=None):
    argv=[str(x) for x in command];p=subprocess.run(argv,cwd=cwd,capture_output=True,env=env,timeout=900);(out/(name+'-stdout.txt')).write_bytes(p.stdout);(out/(name+'-stderr.txt')).write_bytes(p.stderr);log.append({'name':name,'argv':argv,'exit':p.returncode,'stderr_bytes':len(p.stderr)});(out/'execution.json').write_text(json.dumps(log,indent=2));print(name, 'exit',p.returncode,flush=True)
    if p.returncode:raise SystemExit(p.returncode)
    return p.stdout
for l in (root/'RELEASE-SOURCES.sha256').read_text().splitlines():
    h,n=l.split('  ',1)
    if hashlib.sha256((root/n).read_bytes()).hexdigest()!=h:raise SystemExit('Source fingerprint mismatch: '+n)
if args.wasm:
    if args.windows:
        run('wasm-build',['powershell','-ExecutionPolicy','Bypass','-File',root/'build_wasm.ps1'])
    else:
        run('wasm-build',['sh',root/'build_wasm.sh'])
run('compiler-version',['g++','--version']);run('compiler-target',['g++','-dumpmachine'])
run('preserved-cpp',[sys.executable,'tests/verify_final.py',*(['--windows'] if args.windows else [])]);build=root/'build';build.mkdir(exist_ok=True);exe=lambda n:build/(n+('.exe' if args.windows else ''))
common=['src/'+s+'.cpp' for s in ('appliance','appliance_catalog','energy_calculator','csv_codec','tariff','consumption_comparison','consumption_estimator')]
run('studio-unit-build',['g++',*flags,'-Iinclude',*common,'tests/test_studio.cpp','-o',exe('test_studio')]);run('studio-unit',[exe('test_studio')]);run('studio-tool-build',['g++',*flags,'-Iinclude',*common,'src/history.cpp','src/repositories.cpp','src/studio_tool.cpp','-o',exe('studio_tool')]);run('studio-tool-reference',[exe('studio_tool'),'compare','36','42'])
run('intelligence-unit-build',['g++',*flags,'-Iinclude',*common,'tests/test_intelligence.cpp','-o',exe('test_intelligence')]);run('intelligence-unit',[exe('test_intelligence')])
run('intelligence-estimate-reference',[exe('studio_tool'),'estimate','75','2','8','30']);run('intelligence-efficiency-reference',[exe('studio_tool'),'efficiency','75','2','8','30','30','36','--comparable','none']);run('intelligence-reconcile-reference',[exe('studio_tool'),'reconcile','142.95','180','30'])
wasm_common=['src/'+s+'.cpp' for s in ('appliance','appliance_catalog','energy_calculator','csv_codec','tariff','tariff_breakdown','analytics','consumption_comparison','consumption_estimator','history','scenario','forecast','forecast_evaluation','sustainability','wasm_bridge')]
run('wasm-bridge-unit-build',['g++',*flags,'-Iinclude',*wasm_common,'tests/test_wasm_bridge.cpp','-o',exe('test_wasm_bridge')]);run('wasm-bridge-unit',[exe('test_wasm_bridge')])
run('native-parity-runner-build',['g++',*flags,'-Iinclude',*wasm_common,'tests/native_parity_runner.cpp','-o',exe('native_parity_runner')])
if args.browser:
    frozen=root/'historical/Visual-RC3-clean.zip'
    if hashlib.sha256(frozen.read_bytes()).hexdigest()!='fee3f4e1386ff1518308a19e9446539768d48e374a856536a72aef1045d93229':raise SystemExit('Frozen RC3 fingerprint mismatch')
    with tempfile.TemporaryDirectory(prefix='WattWise frozen browser ') as temp:
        legacy=pathlib.Path(temp)
        with zipfile.ZipFile(frozen) as z:z.extractall(legacy)
        (legacy/'tools').mkdir(exist_ok=True)
        for f in ('verify_browser_visual.py','verify_layout_assertions_only.py'):shutil.copy2(root/'tools'/f,legacy/'tools'/f)
        for n,p,extra in [('base','tests/test_dashboard.py',[]),('extended','tools/verify_browser_visual.py',['--interactions']),('corrections','tests/test_browser_corrections.py',[]),('boundaries','tests/test_tariff_boundaries.py',[]),('layout','tools/verify_layout_assertions_only.py',['--screenshots','320','390','768','1024','1440'])]:run('frozen-browser-'+n,[sys.executable,p,*extra],legacy)
        shutil.copytree(legacy/'evidence/visual',out/'frozen-browser-evidence',dirs_exist_ok=True)
    run('studio-browser',[sys.executable,'tests/test_studio_browser.py',out/'browser',exe('studio_tool')],env={**os.environ,'WW_NO_SCREENSHOTS':'1'})
    run('studio-design',[sys.executable,'tests/test_studio_design.py',out/'design'])
    run('studio-intelligence-browser',[sys.executable,'tests/test_studio_intelligence.py',out/'intelligence-browser',exe('studio_tool')])
    run('studio-visualization',[sys.executable,'tests/test_studio_visualization.py',out/'visualization-browser'])
    run('static-website-build',[sys.executable,'dashboard/build_website.py'])
    run('wasm-parity',[sys.executable,'tests/test_wasm_parity.py',out/'wasm-parity',exe('native_parity_runner')])
    run('wasm-runtime',[sys.executable,'tests/test_wasm_runtime.py',out/'wasm-runtime'])
    run('ww-d012-regression',[sys.executable,'tests/test_ww_d012.py',out/'ww-d012'])
else:print('Browser phase not requested; explicitly pending in this run.')
print('Studio requested phases completed. Inspect raw evidence and platform-dependent skips; this is not independent certification.')
