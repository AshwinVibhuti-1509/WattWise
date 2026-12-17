import pathlib, subprocess, shlex, sys
p=pathlib.Path('evidence/m01'); b=pathlib.Path('build').resolve(); b.mkdir(exist_ok=True); flags='-std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2'.split()
log=[]
def run(name,args):
    r=subprocess.run(args,capture_output=True)
    (p/(name+'-stdout.txt')).write_bytes(r.stdout); (p/(name+'-stderr.txt')).write_bytes(r.stderr)
    log.append(f'{name}: {shlex.join(args)}\nexit={r.returncode}, stdout_bytes={len(r.stdout)}, stderr_bytes={len(r.stderr)}')
    (p/'execution.txt').write_text('\n'.join(log)+'\n')
    if r.returncode or r.stderr: sys.exit(f'{name} failed or diagnostics present: {r.stderr!r}')
    return r.stdout
run('compiler-version',['g++','--version'])
run('cli-build',['g++',*flags,'-Iinclude',*[str(x) for x in sorted(pathlib.Path('src').glob('*.cpp'))],'-o',str(b/'wattwise')])
run('tests-build',['g++',*flags,'-Iinclude','src/appliance.cpp','src/appliance_catalog.cpp','src/energy_calculator.cpp','tests/test_main.cpp','tests/test_appliance.cpp','tests/test_energy.cpp','-o',str(b/'tests')])
run('prototype-tests-build',['g++',*flags,'-Iprototype/include','prototype/src/feasibility.cpp','prototype/tests/test_feasibility.cpp','-o',str(b/'prototype-tests')])
run('prototype-demo-build',['g++',*flags,'-Iprototype/include','prototype/src/feasibility.cpp','prototype/src/demo.cpp','-o',str(b/'prototype-demo')])
run('tests',[str(b/'tests')]); run('cli-tests',[sys.executable,'tests/test_cli.py',str(b/'wattwise')]);
assert run('prototype-tests',[str(b/'prototype-tests')])==pathlib.Path('evidence/test-results.txt').read_bytes()
assert run('prototype-demo',[str(b/'prototype-demo')])==pathlib.Path('evidence/demo-output.txt').read_bytes()
log.append('Prototype stdout exact byte equality: both passed'); (p/'execution.txt').write_text('\n'.join(log)+'\n')
