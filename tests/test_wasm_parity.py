"""Native C++17 vs Browser WebAssembly vs Decimal Oracle vs Frozen RC4 JS parity suite."""
import hashlib
import json
import math
import pathlib
import subprocess
import sys
from decimal import Decimal as D
from playwright.sync_api import sync_playwright

root = pathlib.Path(__file__).resolve().parents[1]
out = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else root / 'wasm-evidence/parity'
out.mkdir(parents=True, exist_ok=True)
native_exe = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else root / 'build/native_parity_runner.exe'
rc4_root = pathlib.Path(sys.argv[3]) if len(sys.argv) > 3 else root / 'tests/reference/rc4-js'

results = []
errors = []
requests = []


def check(name, ok, detail=None):
    results.append({'name': name, 'passed': bool(ok), **({'detail': detail} if detail is not None else {})})
    print(('PASS ' if ok else 'FAIL ') + name, flush=True)


def close(a, b, rel=1e-12, abs_tol=1e-9):
    if a is None and b is None:
        return True
    if a is None or b is None:
        return False
    return math.isclose(float(a), float(b), rel_tol=rel, abs_tol=abs_tol)


def native_batch(calls):
    payload = '\n'.join(f'{op}\t{json.dumps(req)}' for op, req in calls) + '\n'
    proc = subprocess.run([str(native_exe)], input=payload, text=True, capture_output=True, check=True)
    out_rows = []
    for line in proc.stdout.splitlines():
        rc_s, body_s = line.split('\t', 1)
        out_rows.append((int(rc_s), json.loads(body_s)))
    return out_rows


COMPREHENSIVE_APPLIANCES = [
    {'id': 1, 'name': 'LED bulbs', 'category': 'Lighting', 'power': 10.0, 'quantity': 4, 'hours': 6.0},
    {'id': 2, 'name': 'Fans', 'category': 'Cooling', 'power': 75.0, 'quantity': 3, 'hours': 8.0},
    {'id': 3, 'name': 'Laptop', 'category': 'Electronics', 'power': 65.0, 'quantity': 1, 'hours': 5.0},
    {'id': 4, 'name': 'Television', 'category': 'Electronics', 'power': 100.0, 'quantity': 1, 'hours': 4.0},
    {'id': 5, 'name': 'Water heater', 'category': 'Heating', 'power': 2000.0, 'quantity': 1, 'hours': 1.0},
]
COMPREHENSIVE_TARIFF = {
    'mode': 'progressive',
    'fixed': 100.0,
    'slabs': [{'upper': 100.0, 'rate': 4.0}, {'upper': 200.0, 'rate': 6.0}, {'upper': None, 'rate': 8.0}],
}
COMPREHENSIVE_HISTORY = [
    {'granularity': 'monthly', 'period': '2026-09', 'source': 'user_entered_estimate', 'kwh': 120.0},
    {'granularity': 'monthly', 'period': '2026-10', 'source': 'user_entered_estimate', 'kwh': 150.0},
    {'granularity': 'monthly', 'period': '2026-11', 'source': 'user_entered_estimate', 'kwh': 180.0},
]

# Build test cases: (label, op, payload)
PARITY_CASES = [
    ('estimate 75W fan 30d', 'estimate_consumption', {'power': 75, 'quantity': 2, 'hours': 8, 'days': 30}),
    ('estimate 30W BLDC fan 30d', 'estimate_consumption', {'power': 30, 'quantity': 2, 'hours': 8, 'days': 30}),
    ('estimate 365d annual', 'estimate_consumption', {'power': 75, 'quantity': 2, 'hours': 8, 'days': 365}),
    ('estimate 366d leap max', 'estimate_consumption', {'power': 1000000, 'quantity': 1000, 'hours': 24, 'days': 366}),
    ('estimate signed zero', 'estimate_consumption', {'power': 75, 'quantity': 2, 'hours': -0.0, 'days': 30}),
    ('analyze comprehensive 30d', 'analyze_household', {'classification': 'synthetic', 'days': 30, 'appliances': COMPREHENSIVE_APPLIANCES}),
    ('analyze non-sequential IDs', 'analyze_household', {
        'classification': 'household', 'days': 30,
        'appliances': [
            {'id': 400, 'name': 'B', 'category': 'Lighting', 'power': 50, 'quantity': 1, 'hours': 2},
            {'id': 12, 'name': 'A', 'category': 'Cooling', 'power': 50, 'quantity': 1, 'hours': 2},
        ],
    }),
    ('analyze zero hours', 'analyze_household', {
        'classification': 'household', 'days': 30,
        'appliances': [{'id': 1, 'name': 'Idle', 'category': 'Other', 'power': 100, 'quantity': 1, 'hours': 0}],
    }),
    ('billing progressive 142.95', 'billing', {'tariff': COMPREHENSIVE_TARIFF, 'energy': 142.95}),
    ('billing progressive 99.45', 'billing', {'tariff': COMPREHENSIVE_TARIFF, 'energy': 99.45}),
    ('billing progressive slab 100', 'billing', {'tariff': COMPREHENSIVE_TARIFF, 'energy': 100}),
    ('billing progressive slab 200', 'billing', {'tariff': COMPREHENSIVE_TARIFF, 'energy': 200}),
    ('billing flat 103.5', 'billing', {'tariff': {'mode': 'flat', 'fixed': 100, 'rate': 7}, 'energy': 103.5}),
    ('billing configured zero', 'billing', {'tariff': {'mode': 'flat', 'fixed': 0, 'rate': 0}, 'energy': 100}),
    ('billing unconfigured', 'billing', {'tariff': {'mode': 'none'}, 'energy': 100}),
    ('efficiency 75 vs 30 progressive', 'compare_efficiency', {
        'appliance': {'power': 75, 'quantity': 2, 'hours': 8}, 'alternativePower': 30,
        'days': 30, 'householdKwh': 142.95, 'tariff': COMPREHENSIVE_TARIFF, 'comparable': True,
    }),
    ('efficiency cross-slab 110', 'compare_efficiency', {
        'appliance': {'power': 75, 'quantity': 2, 'hours': 8}, 'alternativePower': 30,
        'days': 30, 'householdKwh': 110, 'tariff': COMPREHENSIVE_TARIFF, 'comparable': True,
    }),
    ('reconcile 142.95 vs 180', 'reconcile_household', {'estimated': 142.95, 'reported': 180, 'days': 30}),
    ('reconcile zero denominator', 'reconcile_household', {'estimated': 0, 'reported': 180, 'days': 30}),
    ('compare_energy elevated', 'compare_energy', {'expected': 54, 'observed': 63, 'low': 10, 'high': 25}),
    ('compare_energy significant', 'compare_energy', {'expected': 60, 'observed': 85, 'low': 10, 'high': 25}),
    ('compare_energy below_reference', 'compare_energy', {'expected': 100, 'observed': 80, 'low': 10, 'high': 25}),
    ('assess_appliance incompatible days', 'assess_appliance', {
        'appliance': {
            'id': 1, 'name': 'Fan', 'category': 'Cooling', 'power': 75, 'quantity': 2, 'hours': 8,
            'observation': {'energy': 40, 'days': 29, 'quantity': 2, 'hours': 8, 'source': 'Meter'},
        },
        'days': 30, 'low': 10, 'high': 25,
    }),
    ('scenario comprehensive preset', 'scenario_compare', {
        'classification': 'synthetic', 'datasetId': 'f9746de73a7374832543ca2802639d6d',
        'days': 30, 'appliances': COMPREHENSIVE_APPLIANCES, 'tariff': COMPREHENSIVE_TARIFF,
        'overrides': {'2': 6, '5': 0.5},
    }),
    ('scenario increased consumption', 'scenario_compare', {
        'classification': 'synthetic', 'datasetId': 'f9746de73a7374832543ca2802639d6d',
        'days': 30, 'appliances': COMPREHENSIVE_APPLIANCES, 'tariff': COMPREHENSIVE_TARIFF,
        'overrides': {'2': 10},
    }),
    ('project_savings monthly + factor', 'project_savings', {
        'scenario': {'original': 142.95, 'revised': 99.45, 'bill': 757.7, 'newBill': 497.8},
        'days': 30, 'representativeMonth': True, 'factor': 0.5,
    }),
    ('forecast monthly window 3', 'forecast', {
        'rows': COMPREHENSIVE_HISTORY, 'granularity': 'monthly',
        'source': 'user_entered_estimate', 'asOf': '2026-12-01', 'window': 3,
    }),
    ('forecast monthly window 2', 'forecast', {
        'rows': COMPREHENSIVE_HISTORY, 'granularity': 'monthly',
        'source': 'user_entered_estimate', 'asOf': '2026-12-01', 'window': 2,
    }),
    ('backtest monthly window 2', 'backtest', {
        'rows': COMPREHENSIVE_HISTORY, 'granularity': 'monthly',
        'source': 'user_entered_estimate', 'asOf': '2026-12-01', 'window': 2,
    }),
    ('backtest daily with gap & zero actual', 'backtest', {
        'rows': [
            {'granularity': 'daily', 'period': '2024-02-28', 'source': 'user_reported_meter_derived', 'kwh': 4.0},
            {'granularity': 'daily', 'period': '2024-02-29', 'source': 'user_reported_meter_derived', 'kwh': 6.0},
            {'granularity': 'daily', 'period': '2024-03-01', 'source': 'user_reported_meter_derived', 'kwh': 0.0},
            {'granularity': 'daily', 'period': '2024-03-02', 'source': 'user_reported_meter_derived', 'kwh': 8.0},
            {'granularity': 'daily', 'period': '2024-03-04', 'source': 'user_reported_meter_derived', 'kwh': 10.0},
        ],
        'granularity': 'daily', 'source': 'user_reported_meter_derived', 'asOf': '2024-03-05', 'window': 2,
    }),
    ('previous_period leap year', 'previous_period', {'granularity': 'daily', 'period': '2024-03-01'}),
    ('previous_period non-leap year', 'previous_period', {'granularity': 'daily', 'period': '2025-03-01'}),
]

ERROR_CASES = [
    ('reject negative underflow parse_number', 'parse_number', {'text': '-1e-999', 'min': 0}, 1),
    ('reject overflow parse_number', 'parse_number', {'text': '1e309', 'min': 0}, 2),
    ('reject NaN estimate', 'estimate_consumption', {'power': 'NaN', 'quantity': 2, 'hours': 8, 'days': 30}, 1),
    ('reject 32 days in analyze', 'analyze_household', {'classification': 'household', 'days': 32, 'appliances': []}, 1),
    ('reject duplicate IDs in analyze', 'analyze_household', {
        'classification': 'household', 'days': 30,
        'appliances': [
            {'id': 1, 'name': 'A', 'category': 'Other', 'power': 10, 'quantity': 1, 'hours': 1},
            {'id': 1, 'name': 'B', 'category': 'Other', 'power': 10, 'quantity': 1, 'hours': 1},
        ],
    }, 1),
    ('reject >64 slabs', 'billing', {
        'tariff': {
            'mode': 'progressive', 'fixed': 0,
            'slabs': [{'upper': None if i == 64 else i + 1, 'rate': 1} for i in range(65)],
        },
        'energy': 1,
    }, 1),
    ('reject billing overflow', 'billing', {'tariff': {'mode': 'flat', 'fixed': 0, 'rate': 2}, 'energy': 1.7976931348623157e+308}, 2),
    ('reject subnormal compare_energy overflow', 'compare_energy', {'expected': 1e-310, 'observed': 1}, 2),
    ('reject unconfirmed efficiency', 'compare_efficiency', {
        'appliance': {'power': 75, 'quantity': 2, 'hours': 8}, 'alternativePower': 30,
        'days': 30, 'householdKwh': 100, 'tariff': {'mode': 'none'}, 'comparable': False,
    }, 1),
    ('reject non-leap Feb 29', 'validate_period', {'granularity': 'daily', 'period': '2025-02-29'}, 1),
    ('reject <28d representative annualization', 'project_savings', {
        'scenario': {'original': 100, 'revised': 80, 'bill': None, 'newBill': None},
        'days': 27, 'representativeMonth': True, 'factor': None,
    }, 1),
]

native_ok = native_batch([(op, req) for _, op, req in PARITY_CASES])
native_err = native_batch([(op, req) for _, op, req, _ in ERROR_CASES])

with sync_playwright() as p:
    browser = p.chromium.launch(headless=True, args=['--no-sandbox'])
    ctx = browser.new_context(offline=True, viewport={'width': 1280, 'height': 900})
    page = ctx.new_page()
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.on('console', lambda m: errors.append(m.text) if m.type == 'error' else None)
    page.on('request', lambda r: requests.append(r.url) if r.url.startswith(('http:', 'https:')) else None)
    page.set_content((root / 'dashboard/index.html').read_text(encoding='utf-8'))
    page.wait_for_function('() => window.WWWasm && window.WWWasm.isActive()')

    wasm_ok = page.evaluate('''(cases) => cases.map(([op, req]) => {
        try { return { code: 0, body: window.WWWasm.invoke(op, req) }; }
        catch (e) { return { code: e.wasmCode || 4, error: e.message }; }
    })''', [[op, req] for _, op, req in PARITY_CASES])

    wasm_err = page.evaluate('''(cases) => cases.map(([op, req]) => {
        try { return { code: 0, body: window.WWWasm.invoke(op, req) }; }
        catch (e) { return { code: e.wasmCode || 4, error: e.message }; }
    })''', [[op, req] for _, op, req, _ in ERROR_CASES])

    # Repeated execution & memory ownership check in browser WASM (1000 calls).
    mem_check = page.evaluate('''() => {
        for (let i = 0; i < 1000; i++) {
            WW.energy({ power: 75, quantity: 2, hours: 8 }, 30);
            try { WW.billing({ mode: 'flat', fixed: 0, rate: 2 }, Number.MAX_VALUE); } catch {}
        }
        return window.WWWasm.getState();
    }''')
    check('browser WASM 2000 calls zero memory leak', mem_check['activeAllocations'] == 0 and mem_check['callCount'] >= 2000,
          {'activeAllocations': mem_check['activeAllocations'], 'callCount': mem_check['callCount']})

    browser.close()


def deep_close(a, b, path=''):
    if isinstance(a, dict) and isinstance(b, dict):
        if set(a.keys()) != set(b.keys()):
            return False, f'{path} keys {set(a)} != {set(b)}'
        for k in a:
            ok, msg = deep_close(a[k], b[k], f'{path}.{k}')
            if not ok:
                return False, msg
        return True, ''
    if isinstance(a, list) and isinstance(b, list):
        if len(a) != len(b):
            return False, f'{path} len {len(a)} != {len(b)}'
        for i, (x, y) in enumerate(zip(a, b)):
            ok, msg = deep_close(x, y, f'{path}[{i}]')
            if not ok:
                return False, msg
        return True, ''
    if isinstance(a, (int, float)) and isinstance(b, (int, float)) and not isinstance(a, bool) and not isinstance(b, bool):
        if close(a, b):
            return True, ''
        return False, f'{path}: {a} != {b}'
    if a != b:
        return False, f'{path}: {a!r} != {b!r}'
    return True, ''


for (label, op, _), (nrc, nbody), wres in zip(PARITY_CASES, native_ok, wasm_ok):
    ok = (nrc == 0 and wres['code'] == 0)
    detail = ''
    if ok:
        ok, detail = deep_close(nbody, wres['body'])
    check(f'Native vs WASM parity: {label}', ok, detail or None)

for (label, op, _, expected_code), (nrc, nbody), wres in zip(ERROR_CASES, native_err, wasm_err):
    ok = (nrc == expected_code and wres['code'] == expected_code)
    check(f'Native vs WASM error code {expected_code}: {label}', ok, {'native': nrc, 'wasm': wres['code']})

RC4_ORACLE_HASHES = {
    'fixtures.js': '121a7b554fdca690ce20e9beacc4c991ae74d4fd5455345d7be725c5c4ec882c',
    'core.js': '221c6a9221acd844ea584b8de0409ea5900da4f7e3ca72e294f287cd79bc6642',
    'studio.js': '280335ca94ff1c53467fefff02b989c29e553f2ea1302366df03731f50d4c96d',
}
oracle_dir = rc4_root / 'dashboard/scripts' if (rc4_root / 'dashboard/scripts').is_dir() else rc4_root
for fname, expected_sha in RC4_ORACLE_HASHES.items():
    fpath = oracle_dir / fname
    if not fpath.is_file():
        raise SystemExit(f'Missing frozen RC4 JavaScript reference oracle: {fpath}')
    actual_sha = hashlib.sha256(fpath.read_bytes()).hexdigest()
    if actual_sha != expected_sha:
        raise SystemExit(f'Frozen RC4 oracle SHA-256 mismatch for {fname}: {actual_sha} != {expected_sha}')
check('Frozen RC4 JS reference oracle verified (SHA-256)', True, RC4_ORACLE_HASHES)

node_script = f'''
const fs = require('fs'), vm = require('vm');
global.window = global;
const oracleDir = {json.dumps(str(oracle_dir))};
for (const n of ['fixtures', 'core', 'studio']) vm.runInThisContext(fs.readFileSync(oracleDir + '/' + n + '.js', 'utf8'));
const d = WW_FIXTURES.comprehensive, t = d.tariff, a = d.appliances;
const f = {{id: 1, name: 'Fan', category: 'Cooling', power: 75, quantity: 2, hours: 8}};
const ef = WWStudio.efficiency(f, 30, 30, 142.95, t, true);
const sc = WW.scenario(a, 30, t, {{2: 6, 5: 0.5}});
const rec = WWStudio.reconcile(142.95, 180, 30);
const args = [d.history, 'monthly', 'user_entered_estimate', '2026-12-01'];
const bt = WW.backtest(...args, 2);
const proj = WW.projection(sc, 30, true, 0.5);
console.log(JSON.stringify({{
  fan: WWStudio.estimate(75, 2, 8, 30),
  bldc: ef.alternative,
  effSaved: ef.saved,
  effPct: ef.reduction,
  household: sc.base.total,
  bill: WW.billing(t, sc.base.total).total,
  optimized: sc.revised.total,
  optBill: sc.newBill,
  saved: sc.saved,
  financial: sc.cost,
  reconcileDiff: rec.difference,
  reconcilePct: rec.deviation,
  forecast3: WW.forecast(...args, 3).kwh,
  forecast2: WW.forecast(...args, 2).kwh,
  mae: bt.mae, rmse: bt.rmse, mape: bt.mape,
  annualEnergy: proj.annualEnergy, annualCost: proj.annualCost, emissionsSaved: proj.savedEmissions
}}));
'''
rc4_js = json.loads(subprocess.check_output(['node', '-e', node_script], text=True))

wasm_by_label = {label: res['body'] for (label, _, _), res in zip(PARITY_CASES, wasm_ok)}
decimal_refs = [
    ('Decimal/RC4 vs WASM: 75W fan 30d', wasm_by_label['estimate 75W fan 30d']['kwh'], D(75) * 2 * 8 * 30 / 1000, rc4_js['fan']),
    ('Decimal/RC4 vs WASM: 30W BLDC 30d', wasm_by_label['estimate 30W BLDC fan 30d']['kwh'], D(30) * 2 * 8 * 30 / 1000, rc4_js['bldc']),
    ('Decimal/RC4 vs WASM: efficiency saved', wasm_by_label['efficiency 75 vs 30 progressive']['saved'], D(36) - D('14.4'), rc4_js['effSaved']),
    ('Decimal/RC4 vs WASM: efficiency %', wasm_by_label['efficiency 75 vs 30 progressive']['reduction'], (D(36) - D('14.4')) / D(36) * 100, rc4_js['effPct']),
    ('Decimal/RC4 vs WASM: comprehensive household', wasm_by_label['analyze comprehensive 30d']['total'], D('7.2') + 54 + D('9.75') + 12 + 60, rc4_js['household']),
    ('Decimal/RC4 vs WASM: progressive bill', wasm_by_label['billing progressive 142.95']['total'], D(100) + 100 * 4 + D('42.95') * 6, rc4_js['bill']),
    ('Decimal/RC4 vs WASM: optimized household', wasm_by_label['scenario comprehensive preset']['revised']['total'], D('99.45'), rc4_js['optimized']),
    ('Decimal/RC4 vs WASM: optimized bill', wasm_by_label['billing progressive 99.45']['total'], D(100) + D('99.45') * 4, rc4_js['optBill']),
    ('Decimal/RC4 vs WASM: scenario saved kWh', wasm_by_label['scenario comprehensive preset']['saved'], D('142.95') - D('99.45'), rc4_js['saved']),
    ('Decimal/RC4 vs WASM: scenario saved INR', wasm_by_label['scenario comprehensive preset']['cost'], D('757.7') - D('497.8'), rc4_js['financial']),
    ('Decimal/RC4 vs WASM: reconciliation diff', wasm_by_label['reconcile 142.95 vs 180']['difference'], D(180) - D('142.95'), rc4_js['reconcileDiff']),
    ('Decimal/RC4 vs WASM: reconciliation %', wasm_by_label['reconcile 142.95 vs 180']['deviation'], (D(180) - D('142.95')) / D('142.95') * 100, rc4_js['reconcilePct']),
    ('Decimal/RC4 vs WASM: forecast w=3', wasm_by_label['forecast monthly window 3']['kwh'], (D(120) + 150 + 180) / 3, rc4_js['forecast3']),
    ('Decimal/RC4 vs WASM: forecast w=2', wasm_by_label['forecast monthly window 2']['kwh'], (D(150) + 180) / 2, rc4_js['forecast2']),
    ('Decimal/RC4 vs WASM: backtest MAE', wasm_by_label['backtest monthly window 2']['mae'], D(45), rc4_js['mae']),
    ('Decimal/RC4 vs WASM: backtest RMSE', wasm_by_label['backtest monthly window 2']['rmse'], D(45), rc4_js['rmse']),
    ('Decimal/RC4 vs WASM: backtest MAPE', wasm_by_label['backtest monthly window 2']['mape'], D(25), rc4_js['mape']),
    ('Decimal/RC4 vs WASM: annual energy', wasm_by_label['project_savings monthly + factor']['annualEnergy'], D('43.5') * 12, rc4_js['annualEnergy']),
    ('Decimal/RC4 vs WASM: annual cost', wasm_by_label['project_savings monthly + factor']['annualCost'], D('259.9') * 12, rc4_js['annualCost']),
    ('Decimal/RC4 vs WASM: emissions saved', wasm_by_label['project_savings monthly + factor']['savedEmissions'], D('43.5') * D('0.5'), rc4_js['emissionsSaved']),
]

for label, wval, dval, jval in decimal_refs:
    ok = close(wval, dval) and close(wval, jval)
    check(label, ok, {'wasm': wval, 'decimal': str(dval), 'rc4_js': jval})

check('zero browser errors in parity run', not errors)
check('zero HTTP(S) requests in offline parity run', not requests)

summary = {
    'passed': sum(r['passed'] for r in results),
    'failed': sum(not r['passed'] for r in results),
    'total': len(results),
    'errors': errors,
    'requests': requests,
    'results': results,
}
(out / 'parity-results.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
print(f"{summary['passed']}/{summary['total']} passed", flush=True)
raise SystemExit(1 if summary['failed'] else 0)
