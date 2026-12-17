from pathlib import Path
from decimal import Decimal as D
import csv, hashlib, json, subprocess, sys, tempfile, shutil
exe=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve();out.mkdir(parents=True,exist_ok=True);passed=failed=0

def check(name,cond):
    global passed,failed
    if cond:passed+=1;print('PASS '+name)
    else:failed+=1;print('FAIL '+name)

def run(cwd,tag,text):
    r=subprocess.run([str(exe)],input=text.encode(),capture_output=True,cwd=cwd,timeout=60)
    (out/(tag+'-stdout.txt')).write_bytes(r.stdout);(out/(tag+'-stderr.txt')).write_bytes(r.stderr)
    (out/(tag+'-exit.txt')).write_text(str(r.returncode))
    if r.returncode or r.stderr:raise RuntimeError(tag+' failed')
    return r.stdout.decode('utf-8')

def snapshot(p):return {str(x.relative_to(p)):hashlib.sha256(x.read_bytes()).hexdigest() for x in p.rglob('*') if x.is_file()}
def read(p):
    with p.open(encoding='utf-8',newline='') as f:return list(csv.DictReader(f))
with tempfile.TemporaryDirectory(prefix='WattWise visual CLI ') as tmp:
    p=Path(tmp)
    text=run(p,'guided','9\nFaculty demo\n1\nAnalysis report\nForecast report\nScenario report\n0\n')
    check('guided synthetic workflow',all(x in text for x in ['GUIDED DEMONSTRATION','142.950 kWh','757.70','150','99.45 kWh','259.90','Analysis report saved.','Forecast report saved.','Scenario report saved.','No external program was launched.']))
    check('guided fixture classified synthetic',read(p/'Faculty demo/metadata.csv')[0]['dataset_class']=='synthetic')
    before=snapshot(p/'Faculty demo')
    check('guided forecast report',D(read(p/'Forecast report/forecast.csv')[0]['forecast_kwh'])==D(150))
    s=read(p/'Scenario report/scenario_summary.csv')[0];check('guided scenario Decimal oracle',abs(D(s['saved_kwh'])-D('43.50'))<D('0.000000001') and abs(D(s['saved_cost_inr'])-D('259.90'))<D('0.000000001'))
    text=run(p,'evaluation','2\nFaculty demo\n14\n2\n1\n2026-12-01\n2\n1\nEvaluation report\n0\n');check('evaluation console',all(x in text for x in ['actual 180.000','predicted 135.000','MAE: 45.000','RMSE: 45.000','MAPE: 25.00%','Evaluation report saved.']))
    e=read(p/'Evaluation report/evaluation_summary.csv')[0];check('evaluation Decimal oracle',D(e['mae_kwh'])==D(45) and D(e['rmse_kwh'])==D(45) and D(e['mape_percent'])==D(25))
    text=run(p,'evaluation-protected','2\nFaculty demo\n14\n2\n1\n2026-12-01\n2\n1\nFaculty demo/history.csv.tmp\n9\n0\n');check('evaluation report isolation','Evaluation report saved.' not in text and 'Operation rejected:' in text and 'Current files verified' in text and not (p/'Faculty demo/history.csv.tmp').exists());check('evaluation isolation exact bytes',snapshot(p/'Faculty demo')==before)
    text=run(p,'projections','2\nFaculty demo\n15\n30\n2\n2\n6\n5\n0.5\n1\n1\n1\n0.5\nIllustrative user factor\nDemo region\n2026\n0\n');check('projection console and source',all(x in text for x in ['Annualized energy: 522.000 kWh','Annualized cost: 3118.800 INR','Emissions saved: 21.750 kg CO2e','Illustrative user factor','Demo region','Original records unchanged.']));check('projections nonmutation',snapshot(p/'Faculty demo')==before)
    text=run(p,'guided-existing','9\nFaculty demo\n0\n');check('guided existing directory rejected','Dataset operation rejected:' in text and 'GUIDED DEMONSTRATION' not in text and snapshot(p/'Faculty demo')==before)
    text=run(p,'insufficient','2\nFaculty demo\n14\n2\n1\n2026-12-01\n3\n0\n');check('backtest insufficient data','Insufficient evaluation' in text)
    text=run(p,'cancel-eof','2\nFaculty demo\n15\n30\n1\n2\n-1e-999\n:cancel\n14\n');check('negative underflow cancellation and EOF','Invalid number;' in text and 'Session ended.' in text and snapshot(p/'Faculty demo')==before)
    for n in ['Analysis report','Forecast report','Scenario report','Evaluation report']:
        shutil.copytree(p/n,out/'cpp-demo-reports'/n,dirs_exist_ok=True)
print(f'{passed}/{passed+failed} passed');raise SystemExit(bool(failed))
