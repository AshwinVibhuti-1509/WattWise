"""Run M02-R1 strict builds and reproducible evidence on Linux or native MinGW Windows."""
import os
import pathlib
import platform
import subprocess
import sys
from decimal import Decimal

root = pathlib.Path(__file__).resolve().parent.parent
os.chdir(root)
windows = sys.argv[1:] == ['--windows']
if windows != (os.name == 'nt') or sys.argv[1:] not in ([], ['--windows']):
    raise SystemExit('Use --windows only on native Windows; no arguments on Linux')
p = root / ('native-evidence/m02-r1' if windows else 'evidence/m02-r1/run')
p.mkdir(parents=True, exist_ok=True)
b = root/'build'; b.mkdir(exist_ok=True)
flags = '-std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2'.split()
log = [f'platform={platform.platform()}',f'python={sys.version}',f'cwd={root}']

def flush():
    (p/'execution.txt').write_text('\n'.join(log)+'\n', encoding='utf-8')

def run(name, args, data=None):
    r = subprocess.run([str(a) for a in args], input=data, capture_output=True, timeout=180)
    (p/(name+'-stdout.txt')).write_bytes(r.stdout)
    (p/(name+'-stderr.txt')).write_bytes(r.stderr)
    log.append(f'{name}: {args!r}\nexit={r.returncode}, stdout_bytes={len(r.stdout)}, stderr_bytes={len(r.stderr)}'); flush()
    if r.returncode or r.stderr:
        raise SystemExit(f'{name} failed: {r.stderr!r}; see evidence')
    return r.stdout.replace(b'\r\n',b'\n') if windows else r.stdout

def require(condition, label):
    if not condition:
        log.append('FAIL '+label); flush(); raise SystemExit(label)
    log.append('PASS '+label); flush()

def exe(name):
    return str(b/(name+('.exe' if windows else '')))

def build(name, include, sources):
    require(not run(name+'-build',['g++',*flags,'-I'+include,*sources,'-o',exe(name)]),name+' zero compiler stdout')

run('compiler-version',['g++','--version']); target=run('compiler-target',['g++','-dumpmachine'])
if windows:
    require(b'mingw' in target.lower(),'native MinGW target')
base=['src/'+x+'.cpp' for x in ('appliance','appliance_catalog','energy_calculator','input_reader')]
new=['src/'+x+'.cpp' for x in ('tariff','analytics','csv_codec','repositories')]
build('wattwise','include',base+new+['src/main.cpp'])
build('tests-m02','include',base+new+['tests/test_m02.cpp','tests/test_m02_r1.cpp'])
build('wattwise-m01','include',base+['src/main_m01.cpp'])
build('tests-m01','include',base+['tests/test_main.cpp','tests/test_appliance.cpp','tests/test_energy.cpp','tests/test_numeric_zero.cpp'])
build('prototype-tests','prototype/include',['prototype/src/feasibility.cpp','prototype/tests/test_feasibility.cpp'])
build('prototype-demo','prototype/include',['prototype/src/feasibility.cpp','prototype/src/demo.cpp'])
for name, old in [('tests-m01','evidence/m01-r1/tests-stdout.txt'),('prototype-tests','evidence/test-results.txt'),('prototype-demo','evidence/demo-output.txt')]:
    require(run(name,[exe(name)])==(root/old).read_bytes().replace(b'\r\n',b'\n'),name+' baseline stdout match')
for name, script, expected in [('cli-m01','tests/test_cli.py',b'19/19 passed'),('cli-zero-m01','tests/test_cli_numeric_zero.py',b'13/13 passed')]:
    require(run(name,[sys.executable,script,exe('wattwise-m01')]).splitlines()[-1]==expected,name+' historical workflow')
for name, fixture in [('fixture-cli-demo','fixture-synthetic.txt'),('independent-cli-demo','independent-synthetic.txt'),('ww-d004-demo','ww-d004-synthetic.txt'),('utf8-demo','ww-d004-utf8.txt')]:
    out=run('m01-'+name,[exe('wattwise-m01')],(root/'tests/fixtures'/fixture).read_bytes())
    require(out==(root/'evidence/m01-r1'/(name+'-stdout.txt')).read_bytes().replace(b'\r\n',b'\n'),name+' historic baseline stdout match')
unit=run('tests-m02',[exe('tests-m02')]);require(unit.splitlines()[-1]==b'196/196 passed','128 original and 68 corrective M02 unit checks')
original=(root/'evidence/m02/run/tests-m02-stdout.txt').read_bytes().replace(b'\r\n',b'\n').splitlines()
require(original[-1]==b'128/128 passed' and unit.splitlines()[:128]==original[:-1], 'all 128 original M02 unit output lines match')
cli=run('cli-m02',[sys.executable,'tests/test_cli_m02.py',exe('wattwise'),p]);require(cli.splitlines()[-1]==b'13/13 passed','new CLI count')
corrective=run('cli-m02-r1',[sys.executable,'tests/test_cli_m02_r1.py',exe('wattwise'),p]);summary=corrective.splitlines()[-1]
require(summary==b'13/13 passed; 0 skipped; 0 failed' or (windows and summary==b'5/5 passed; 8 skipped; 0 failed'), 'corrective CLI results (Windows privilege skips explicitly counted)')
require(sum(line.startswith(b'SKIP ') for line in corrective.splitlines())==(8 if b'8 skipped' in summary else 0), 'explicit corrective skip records')
fs_failure=run('recovery-fs-failure',[sys.executable,'tests/test_recovery_fs_failure.py',exe('wattwise'),p]);fs_summary=fs_failure.splitlines()[-1]
require(fs_summary in (b'2/2 passed; 0 skipped; 0 failed',b'0/0 passed; 2 skipped; 0 failed'), 'supplementary real filesystem failure or explicit platform skip')
require(sum(line.startswith(b'SKIP ') for line in fs_failure.splitlines())==(2 if b'2 skipped' in fs_summary else 0), 'explicit filesystem-denial skip records')
D=Decimal
# Independently calculate both sets of inputs rather than using C++ formulas' output as expected values.
lines=[]
for label, loads, expected in [('A',[(75,2,8),(10,5,5),(150,1,10),(500,1,1)],D('3.45')),('B',[(10,4,6),(75,3,8),(65,1,5),(100,1,4),(2000,1,1)],D('4.765'))]:
    e=sum(D(w)*q*h/1000 for w,q,h in loads);require(e==expected,label+' Decimal daily reference');lines.append(f'{label} daily {e} monthly {e*30}')
for kwh, expected in [('0','100'),('50','300'),('99.99','499.96'),('100','500'),('100.01','500.06'),('142.95','757.70'),('200','1100'),('200.01','1100.08'),('250','1500'),('300','1900')]:
    e=D(kwh); bill=D(100)+4*min(e,100)+6*max(0,min(e-100,100))+8*max(0,e-200);require(bill==D(expected),'Decimal B '+kwh);lines.append(f'B {kwh} kWh = INR {bill}')
require(D('103.5')*7+100==D('824.50'),'Decimal A flat');require(100+50*4+50*6+D('3.5')*8==628,'Decimal A progressive');lines.extend(['A flat 824.50','A progressive 628.00']);(p/'decimal-reference.txt').write_text('\n'.join(lines)+'\n',encoding='utf-8')
print('376 original checks/cases; 68 new C++ checks; corrective CLI: '+summary.decode('ascii')+'; 14 separate Decimal comparisons passed.')
print('Supplementary filesystem-denial checks: '+fs_summary.decode('ascii'))
