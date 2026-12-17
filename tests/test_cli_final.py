"""End-to-end tests of the final executable; all fixture values are synthetic.
Captures exact inputs/stdout/stderr and verified CSV reports for academic charts.
"""
import csv
import json
import pathlib
import random
import re
import shutil
import subprocess
import sys
import tempfile
from decimal import Decimal as D

exe = pathlib.Path(sys.argv[1]).resolve()
evidence = pathlib.Path(sys.argv[2]).resolve()
evidence.mkdir(parents=True, exist_ok=True)
passed = failed = skipped = 0
comparisons = 0
oracle_lines = []

def require(ok, detail):
    if not ok:
        raise RuntimeError(str(detail))

def run(root, name, text):
    p = subprocess.run([str(exe)], cwd=root, input=text.encode('utf-8'), capture_output=True, timeout=60)
    (evidence/(name+'-input.txt')).write_text(text, encoding='utf-8')
    (evidence/(name+'-stdout.txt')).write_bytes(p.stdout)
    (evidence/(name+'-stderr.txt')).write_bytes(p.stderr)
    (evidence/(name+'-exit.txt')).write_text(str(p.returncode), encoding='utf-8')
    require(p.returncode == 0 and not p.stderr, (name,p.returncode,p.stderr))
    return p.stdout.decode('utf-8').replace('\r\n','\n')

def check(name, fn):
    global passed, failed
    try:
        fn()
        passed += 1
        print('PASS '+name)
    except Exception as exc:
        failed += 1
        print('FAIL '+name+': '+repr(exc))

def contains(out,*tokens):
    require(all(t in out for t in tokens), [t for t in tokens if t not in out])

def rows(path):
    with path.open(encoding='utf-8',newline='') as f:
        return list(csv.DictReader(f))

def near(label, actual, expected):
    global comparisons
    actual, expected = D(str(actual)), D(str(expected))
    require(abs(actual-expected) <= D('1e-10')*max(D(1),abs(expected)), (label,actual,expected))
    comparisons += 1
    oracle_lines.append(f'{label}: actual={actual} expected={expected} PASS')

def file_snapshot(path):
    return {p.name:p.read_bytes() for p in path.iterdir() if p.is_file()}

def add_history(period,value,source=1):
    return f'10\n1\n2\n{period}\n{source}\n2026-12-11\n{value}\n'

def bill(kwh,thresholds,rates,fixed=D(100)):
    total=fixed; lower=D(0)
    for threshold,rate in zip(thresholds,rates):
        upper=kwh if threshold is None else min(kwh,threshold)
        total += max(D(0),upper-lower)*rate
        if threshold is None or kwh<=threshold:
            break
        lower=threshold
    return total

with tempfile.TemporaryDirectory(prefix='wattwise final ') as temp:
    root=pathlib.Path(temp)
    def fixture(label, fixture_num, loads, revised, history, thresholds):
        dataset='demo '+label; report='analysis '+label; forecast='forecast '+label; scenario='scenario '+label
        inp=(f'8\n{dataset}\n{fixture_num}\n2\n6\n30\n8\n30\n1\n10\n2\n2026-12-11\n'
             f'11\n2\n1\n2026-12-11\n3\n1\n1\n{forecast}\n'
             f'12\n30\n{len(revised)}\n'+''.join(f'{i}\n{h}\n' for i,h in revised.items())+f'1\n1\n{scenario}\n13\n1\n{report}\n30\n1\n9\n0\n')
        out=run(root,'fixture-'+label,inp)
        contains(out,'Fresh synthetic demo created and verified','Dataset: synthetic','Forecast report saved.','Scenario report saved.','Report saved to new directory.','Current files verified')
        m=rows(root/dataset/'metadata.csv')[0]; require(m['dataset_class']=='synthetic',m)
        snapshot=file_snapshot(root/dataset)
        second=run(root,'restart-'+label,f'2\n{dataset}\n2\n10\n2\n2026-12-11\n6\n30\n0\n')
        contains(second,'Dataset: synthetic','2026-09','2026-10','2026-11');require(file_snapshot(root/dataset)==snapshot,'read-only restart mutated files')
        energies={i:D(w)*D(q)*D(str(h))*30/1000 for i,(w,q,h) in enumerate(loads,1)}
        new={i:D(w)*D(q)*D(str(revised.get(i,h)))*30/1000 for i,(w,q,h) in enumerate(loads,1)}
        base=sum(energies.values());after=sum(new.values());rates=[D(4),D(6),D(8)];cost=bill(base,thresholds,rates);newcost=bill(after,thresholds,rates)
        a=rows(root/report/'report_metadata.csv')[0];s=rows(root/scenario/'scenario_summary.csv')[0];f=rows(root/forecast/'forecast.csv')[0]
        for directory in (report,forecast,scenario):
            for file in (root/directory).glob('*.csv'):
                if file.name=='tariff.csv':continue
                for row in rows(file):require(row['dataset_id']==m['dataset_id'] and row['dataset_class']=='synthetic',(file,row))
        near(label+' analysis kWh',a['total_kwh'],base);near(label+' analysis INR',a['total_cost_inr'],cost)
        for row in rows(root/report/'category_summary.csv'):
            category=row['category']; matched=[q for q in rows(root/report/'appliance_summary.csv') if q['category']==category];near(label+' category '+category,row['period_kwh'],sum(energies[int(q['id'])] for q in matched));near(label+' category share '+category,row['share_percent'],100*sum(energies[int(q['id'])] for q in matched)/base)
        for row in rows(root/report/'appliance_summary.csv'):
            i=int(row['id']);near(label+' appliance '+str(i),row['period_kwh'],energies[i]);near(label+' contribution '+str(i),row['share_percent'],100*energies[i]/base)
        for key,val in [('baseline_kwh',base),('revised_kwh',after),('saved_kwh',base-after),('baseline_cost_inr',cost),('revised_cost_inr',newcost),('saved_cost_inr',cost-newcost),('reduction_percent',100*(base-after)/base)]:near(label+' '+key,s[key],val)
        for row in rows(root/scenario/'scenario.csv'):
            i=int(row['id']);near(label+' scenario row '+str(i),row['revised_period_kwh'],new[i]);near(label+' row saving '+str(i),row['saved_kwh'],energies[i]-new[i])
        near(label+' forecast',f['forecast_kwh'],sum(map(D,history))/D(len(history)))
        fm=rows(root/forecast/'report_metadata.csv')[0];near(label+' forecast bill',fm['total_cost_inr'],bill(sum(map(D,history))/D(len(history)),thresholds,rates));require(fm['tariff_mode']=='progressive','forecast tariff snapshot missing')
        require(f['history_source']=='user_entered_estimate' and f['target_period']=='2026-12',f)
        dest=evidence/'demo-results'/label;dest.mkdir(parents=True,exist_ok=True)
        for name in (report,forecast,scenario,dataset):
            shutil.copytree(root/name,dest/name,dirs_exist_ok=True)
    check('standard fixture end-to-end exports, restart and independent Decimal oracle',lambda:fixture('A',1,[(75,2,8),(10,5,5),(150,1,10),(500,1,1)],{1:4},[90,105,120],[D(50),D(100),None]))
    check('comprehensive fixture tariff-boundary scenario and exports',lambda:fixture('B',2,[(10,4,6),(75,3,8),(65,1,5),(100,1,4),(2000,1,1)],{2:6,5:0.5},[120,150,180],[D(100),D(200),None]))
    def additional_reference():
        out=run(root,'fixture-A-flat','8\nflat reference\n1\n7\n1\n100\n7\n1\n12\n30\n1\n1\n4\n1\n1\nflat scenario\n0\n');contains(out,'Scenario report saved.');a=rows(root/'flat scenario'/'scenario_summary.csv')[0]
        for key,value in [('baseline_kwh','103.5'),('revised_kwh','85.5'),('saved_kwh','18'),('baseline_cost_inr',str(D('103.5')*7+100)),('revised_cost_inr',str(D('85.5')*7+100)),('saved_cost_inr','126')]:near('A flat '+key,a[key],value)
        out=run(root,'fixture-C-forecast','1\nforecast C\n1\n'+add_history('2026-09',140)+add_history('2026-10',130)+add_history('2026-11',160)+'11\n2\n1\n2026-12-11\n3\n1\nforecast C report\n0\n');contains(out,'Forecast report saved.','Estimated forecast bill: N/A');f=rows(root/'forecast C report'/'forecast.csv')[0];near('C forecast',f['forecast_kwh'],D(430)/3)
    check('flat scenario A and forecast C reference exports',additional_reference)
    def history_crud():
        out=run(root,'history-crud','1\nhistory case\n1\n'+add_history('2026-09','-1e-999\n-0.0e10')+add_history('2026-10',105)+add_history('2026-11',120)+add_history('2026-11',9)+'10\n3\n2\n2026-09\n1\n2026-12-11\n90\n10\n4\n2\n2026-10\n1\n1\n10\n2\n2026-12-11\n0\n')
        contains(out,'Invalid number;','Duplicate history key','History removed; saved.','2026-09 | user_entered_estimate | 90.000 kWh')
        data=rows(root/'history case'/'history.csv');require([r['period'] for r in data]==['2026-09','2026-11'],data)
        out=run(root,'history-gap','2\nhistory case\n11\n2\n1\n2026-12-11\n3\n0\n');contains(out,'Missing consecutive completed history')
        old=(root/'history case'/'history.csv').read_bytes();out=run(root,'history-eof','2\nhistory case\n10\n1\n2\n2026-08\n1\n2026-12-11\n');require((root/'history case'/'history.csv').read_bytes()==old,'EOF saved partial')
    check('history CRUD, numeric underflow, duplicate, gap and EOF',history_crud)
    def future_and_sources():
        out=run(root,'history-future','2\nhistory case\n'+add_history('2026-12',1)+add_history('2026-10',100,2)+'11\n2\n1\n2026-12-11\n3\n0\n');contains(out,'not completed','Missing consecutive completed history')
        data=rows(root/'history case'/'history.csv');require(all(r['period']!='2026-12' for r in data),data);require(any(r['source']=='user_reported_meter_derived' for r in data),data)
    check('future history rejected; different source cannot fill gap',future_and_sources)
    def recovery():
        p=root/'history case';meta=(p/'metadata.csv').read_bytes();backup=(p/'history.csv.bak').read_bytes();(p/'history.csv').write_bytes(b'broken\n');out=run(root,'history-corrupt','2\nhistory case\n0\n');contains(out,'Dataset operation rejected');require((p/'history.csv').read_bytes()==b'broken\n','corruption overwritten')
        out=run(root,'history-recovery','7\nhistory case\n1\n9\n0\n');contains(out,'History backup recovered and verified','Current files verified');require((p/'history.csv').read_bytes()==backup and (p/'metadata.csv').read_bytes()==meta and (p/'history.csv.damaged').read_bytes()==b'broken\n','recovery mismatch')
    check('history backup recovery retains damage and high-water mark',recovery)
    def absent_and_zero():
        p=root/'no tariff';out=run(root,'optional-absent','1\nno tariff\n1\n1\nA\nB\n100\n1\n2\n12\n30\n1\n1\n1\n1\nabsent report\n0\n');contains(out,'financial savings: N/A','Scenario report saved.');r=rows(root/'absent report'/'scenario_summary.csv')[0];require(r['saved_cost_inr']=='','absent cost should be empty');near('absent energy saved',r['saved_kwh'],3)
        out=run(root,'optional-zero','2\nno tariff\n7\n1\n0\n0\n1\n12\n30\n1\n1\n1\n1\n1\nzero report\n0\n');contains(out,'Baseline bill: INR 0.00','Scenario report saved.');r=rows(root/'zero report'/'scenario_summary.csv')[0];near('zero cost saved',r['saved_cost_inr'],0)
        before=file_snapshot(p);out=run(root,'scenario-reject','2\nno tariff\n12\n30\n2\n1\n2\n1\n12\n30\n1\n1\n-1e-999\n:cancel\n0\n');contains(out,'duplicate override ID','Invalid number;');require(file_snapshot(p)==before,'scenario mutated files')
    check('optional billing, signed/underflow input, duplicate and cancel',absent_and_zero)
    def report_failure():
        before=file_snapshot(root/'analysis A');out=run(root,'report-existing','2\ndemo A\n13\n1\nanalysis A\n30\n1\n0\n');contains(out,'Report destination already exists');require('Report saved to new directory.' not in out and file_snapshot(root/'analysis A')==before,'report overwritten')
    check('existing report is never overwritten',report_failure)
    def fresh_identity():
        out=run(root,'fresh-copy','8\nfresh demo\n1\n0\n');contains(out,'Fresh synthetic demo created');require(rows(root/'fresh demo'/'metadata.csv')[0]['dataset_id']!=rows(root/'demo A'/'metadata.csv')[0]['dataset_id'],'copied identity')
    check('fresh synthetic demo has new identity',fresh_identity)
    def utf8():
        out=run(root,'utf8-final','1\nUTF8 final\n1\n1\nFan, "Hall"\nकूलिंग\n75\n2\n-1e-999\n-0.0e10\n0\n');contains(out,'Invalid number;','Added ID 1');out=run(root,'utf8-final-restart','2\nUTF8 final\n2\n5\n0\n');contains(out,'Fan, "Hall"','कूलिंग','0 h/day','0.000 kWh');require('-0 h/day' not in out and '-0.000 kWh' not in out,'negative zero display')
    check('final redirected UTF-8 and signed zero restart',utf8)
    def randomized():
        rng=random.Random(260211);p=root/'demo B';before=file_snapshot(p)
        inp='2\ndemo B\n';expected=[]
        for i in range(64):
            fan=D(rng.randint(0,240))/10;heater=D(rng.randint(0,240))/10;days=rng.randint(1,31)
            baseline=D('4.765')*days;after=(D('0.965')+D('0.225')*fan+2*heater)*days
            # 0.965 is bulbs + laptop + television (0.24 + 0.325 + 0.4).
            thresholds=[D(100),D(200),None];rates=[D(4),D(6),D(8)]
            expected.append((baseline,after,baseline-after,bill(baseline,thresholds,rates),bill(after,thresholds,rates),bill(baseline,thresholds,rates)-bill(after,thresholds,rates)))
            inp+=f'12\n{days}\n2\n2\n{fan}\n5\n{heater}\n1\n1\nrandom {i}\n'
        inp+='0\n';out=run(root,'random-scenarios',inp);require(out.count('Scenario report saved.')==64,'random export count')
        for i,expect in enumerate(expected):
            data=rows(root/f'random {i}'/'scenario_summary.csv')[0]
            for key,value in zip(('baseline_kwh','revised_kwh','saved_kwh','baseline_cost_inr','revised_cost_inr','saved_cost_inr'),expect):near(f'random {i} {key}',data[key],value)
        require(file_snapshot(p)==before,'random scenarios changed baseline')
    check('64 deterministic randomized scenarios vs independent Decimal oracle',randomized)
    # Platform-dependent directory symlink test (same policy as WW-D006).
    try:
        (root/'link history').symlink_to(root/'history case',target_is_directory=True)
    except OSError as exc:
        skipped+=1;print('SKIP history symlink recovery: '+str(exc))
    else:
        def symlink():
            p=root/'history case';before=file_snapshot(p);out=run(root,'history-symlink','7\nlink history\n1\n0\n');contains(out,'Dataset operation rejected');require('History backup recovered' not in out and file_snapshot(p)==before,'symlink mutated data')
        check('history symlink recovery rejected without mutation',symlink)
(evidence/'decimal-oracle.txt').write_text('\n'.join(oracle_lines)+'\n',encoding='utf-8')
(evidence/'final-cli-summary.json').write_text(json.dumps({'passed':passed,'failed':failed,'skipped':skipped,'decimal_comparisons':comparisons},indent=2),encoding='utf-8')
print(f'{passed}/{passed+failed} passed; {skipped} skipped; {failed} failed; {comparisons} separate Decimal comparisons')
raise SystemExit(bool(failed))
