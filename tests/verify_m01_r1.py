"""Strict offline evidence collection; run in an extracted working copy.
Native Windows: execute with --windows on Windows 11 and native MinGW-w64.
Python is a developer verification dependency only. No network operations.
"""
import os
import pathlib
import platform
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parent.parent
os.chdir(root)
windows = sys.argv[1:] == ['--windows']
if windows != (os.name == 'nt') or sys.argv[1:] not in ([], ['--windows']):
    raise SystemExit('Use --windows only on native Windows; no argument on Linux.')
p = root / ('native-evidence' if windows else 'evidence/m01-r1')
p.mkdir(parents=True, exist_ok=True)
b = root / 'build'
b.mkdir(exist_ok=True)
flags = '-std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2'.split()
log = ['platform=' + platform.platform(), 'python=' + sys.version, 'cwd=' + str(root)]
(p/'execution.txt').write_text('\n'.join(log)+'\n', encoding='utf-8')

def run(name, args, data=None):
    r = subprocess.run([str(a) for a in args], input=data, capture_output=True, timeout=120)
    (p/(name+'-stdout.txt')).write_bytes(r.stdout)
    (p/(name+'-stderr.txt')).write_bytes(r.stderr)
    log.append(f'{name}: {args!r}\nexit={r.returncode}, stdout_bytes={len(r.stdout)}, stderr_bytes={len(r.stderr)}')
    (p/'execution.txt').write_text('\n'.join(log)+'\n', encoding='utf-8')
    if r.returncode or r.stderr:
        raise SystemExit(f'{name} failed or diagnostics present: {r.stderr!r}')
    return r.stdout

suffix = '.exe' if windows else ''
def executable(name):
    return str(b/(name+suffix))

def build(name, sources):
    stdout = run(name+'-build', ['g++', *flags, *sources, '-o', executable(name)])
    if stdout:
        raise SystemExit(f'Unexpected compiler stdout: {name}')

def require(ok, message):
    if not ok:
        raise SystemExit('Verification failure: '+message)
    log.append('PASS '+message)
    (p/'execution.txt').write_text('\n'.join(log)+'\n', encoding='utf-8')

def normalized(data):
    return data.replace(b'\r\n', b'\n') if windows else data

run('compiler-version', ['g++','--version'])
target = run('compiler-target', ['g++','-dumpmachine'])
if windows:
    require(b'mingw' in target.lower(), 'native Windows MinGW target')
build('wattwise', ['-Iinclude','src/appliance.cpp','src/appliance_catalog.cpp','src/energy_calculator.cpp','src/input_reader.cpp','src/main.cpp'])
build('tests', ['-Iinclude','src/appliance.cpp','src/appliance_catalog.cpp','src/energy_calculator.cpp','src/input_reader.cpp','tests/test_main.cpp','tests/test_appliance.cpp','tests/test_energy.cpp','tests/test_numeric_zero.cpp'])
build('prototype-tests', ['-Iprototype/include','prototype/src/feasibility.cpp','prototype/tests/test_feasibility.cpp'])
build('prototype-demo', ['-Iprototype/include','prototype/src/feasibility.cpp','prototype/src/demo.cpp'])
unit = normalized(run('tests',[executable('tests')]))
old_unit = (root/'evidence/m01/tests-stdout.txt').read_bytes().splitlines()
require(unit.splitlines()[:117] == old_unit[:117] and unit.splitlines()[-1] == b'147/147 passed', '117 baseline unit output lines unchanged; 147/147 checks passed')
for name, script, expected in [('cli-tests','tests/test_cli.py',b'19/19 passed'),('cli-numeric-zero','tests/test_cli_numeric_zero.py',b'13/13 passed')]:
    result = normalized(run(name,[sys.executable,script,executable('wattwise')]))
    require(result.splitlines()[-1] == expected, name+' expected count')
for name, baseline in [('prototype-tests','evidence/test-results.txt'),('prototype-demo','evidence/demo-output.txt')]:
    result = normalized(run(name,[executable(name)]))
    require(result == (root/baseline).read_bytes(), name+(' normalized CRLF equality' if windows else ' exact byte equality'))
for name, fixture, expected in [
    ('fixture-cli-demo','fixture-synthetic.txt',[b'3.450 kWh',b'96.600 kWh',b'100.050 kWh',b'103.500 kWh',b'106.950 kWh']),
    ('independent-cli-demo','independent-synthetic.txt',[b'4.765 kWh',b'142.950 kWh']),
    ('ww-d004-demo','ww-d004-synthetic.txt',[b'Added ID 1.',b'0 h/day',b'ID 1 | A: 0.000 kWh']),
    ('utf8-demo','ww-d004-utf8.txt',['कूलिंग'.encode('utf-8'),b'Fan, "Hall"',b'1.200 kWh'])]:
    output = normalized(run(name,[executable('wattwise')],(root/'tests/fixtures'/fixture).read_bytes()))
    require(all(x in output for x in expected) and b'Dataset: synthetic' in output, name+' fixture expectations')
    if name in ('fixture-cli-demo','independent-cli-demo'):
        old = (root/'evidence/m01'/(name+'.txt')).read_bytes().replace(b'0.1.0-dev',b'0.1.1-dev',1)
        require(output == old, name+' matches M01 except version banner')
    if name == 'ww-d004-demo':
        require(output.count(b'Invalid number;') == 2 and b'-0 h/day' not in output and b'-0.000 kWh' not in output, 'WW-D004 native-compatible regression demonstration')
print('147 production unit checks, 19 original CLI cases, 13 corrective CLI cases, 56 prototype checks passed.')
