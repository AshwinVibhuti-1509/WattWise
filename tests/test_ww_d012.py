"""WW-D012 corrective regression tests: imported household validation & state preservation."""
import json
import pathlib
import subprocess
import sys
from playwright.sync_api import sync_playwright

root = pathlib.Path(__file__).resolve().parents[1]
out = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else root / 'wasm-evidence/ww-d012'
out.mkdir(parents=True, exist_ok=True)
oracle_dir = root / 'tests/reference/rc4-js'

results = []
errors = []
requests = []


def check(name, ok, detail=None):
    results.append({'name': name, 'passed': bool(ok), **({'detail': detail} if detail is not None else {})})
    print(('PASS ' if ok else 'FAIL ') + name, flush=True)


BASE_PROFILE = {
    'schema': 'wattwise-household-1',
    'id': '0123456789abcdef0123456789abcdef',
    'classification': 'household',
    'highWater': '2',
    'label': 'My home',
    'appliances': [
        {
            'id': '1',
            'name': 'Ceiling fan',
            'category': 'Cooling',
            'power': '75',
            'quantity': '2',
            'hours': '8',
            'room': 'Living room',
            'model': '',
            'reference': None,
            'observation': None,
        },
        {
            'id': '2',
            'name': 'LED bulb',
            'category': 'Lighting',
            'power': '10',
            'quantity': '4',
            'hours': '6',
            'room': '',
            'model': '',
            'reference': None,
            'observation': None,
        },
    ],
    'tariff': {'mode': 'none'},
    'history': [],
}


def make_variant(mutator):
    p = json.loads(json.dumps(BASE_PROFILE))
    mutator(p)
    return json.dumps(p)


MALFORMED_CASES = [
    ('missing appliance id', lambda p: p['appliances'][0].pop('id')),
    ('null appliance id', lambda p: p['appliances'][0].__setitem__('id', None)),
    ('boolean false appliance id', lambda p: p['appliances'][0].__setitem__('id', False)),
    ('zero appliance id', lambda p: p['appliances'][0].__setitem__('id', '0')),
    ('boolean false observation', lambda p: p['appliances'][0].__setitem__('observation', False)),
    ('boolean false reference', lambda p: p['appliances'][0].__setitem__('reference', False)),
    ('string zero observation', lambda p: p['appliances'][0].__setitem__('observation', '0')),
    ('string bad reference', lambda p: p['appliances'][0].__setitem__('reference', 'bad')),
    ('array observation', lambda p: p['appliances'][0].__setitem__('observation', [])),
    ('empty object observation', lambda p: p['appliances'][0].__setitem__('observation', {})),
    ('empty object reference', lambda p: p['appliances'][0].__setitem__('reference', {})),
    ('boolean false tariff slab', lambda p: p.__setitem__('tariff', {'mode': 'progressive', 'fixed': '0', 'slabs': [False]})),
    ('boolean false history row', lambda p: p.__setitem__('history', [False])),
]

# Verify frozen RC4 oracle ALSO rejects every single malformed case.
rc4_node = f'''
const fs = require('fs'), vm = require('vm');
global.window = global;
const dir = {json.dumps(str(oracle_dir))};
for (const n of ['fixtures', 'core', 'studio']) vm.runInThisContext(fs.readFileSync(dir + '/' + n + '.js', 'utf8'));
const cases = {json.dumps([(label, make_variant(fn)) for label, fn in MALFORMED_CASES])};
console.log(JSON.stringify(cases.map(([label, raw]) => {{
    try {{ WWStudio.decode(raw); return {{label, rejected: false}}; }}
    catch (e) {{ return {{label, rejected: true, msg: e.message}}; }}
}})));
'''
rc4_checks = json.loads(subprocess.check_output(['node', '-e', rc4_node], text=True))
for item in rc4_checks:
    check(f"RC4 reference rejects: {item['label']}", item['rejected'], item.get('msg'))

with sync_playwright() as p:
    browser = p.chromium.launch(headless=True, args=['--no-sandbox'])
    ctx = browser.new_context(offline=True, viewport={'width': 1440, 'height': 940})
    page = ctx.new_page()
    page.set_default_timeout(8000)
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.on('console', lambda m: errors.append(m.text) if m.type == 'error' else None)
    page.on('request', lambda r: requests.append(r.url) if r.url.startswith(('http:', 'https:')) else None)
    page.set_content((root / 'dashboard/index.html').read_text(encoding='utf-8'))
    page.wait_for_function('() => window.WWWasm && window.WWWasm.isActive()')

    # 1. Direct WWStudio.decode / WWStudio.appliance / WW.analyze / WW.scenario checks.
    decode_res = page.evaluate('''(cases) => cases.map(([label, raw]) => {
        try { WWStudio.decode(raw); return { label, rejected: false }; }
        catch (e) { return { label, rejected: true, msg: e.message }; }
    })''', [(label, make_variant(fn)) for label, fn in MALFORMED_CASES])
    for item in decode_res:
        check(f"Studio 2.0 decode rejects: {item['label']}", item['rejected'], item.get('msg'))

    direct_api = page.evaluate('''() => {
        const mustThrow = (fn) => { try { fn(); return false; } catch { return true; } };
        const base = { id: 1, name: 'Fan', category: 'Cooling', power: 75, quantity: 2, hours: 8 };
        return {
            analyzeMissingId: mustThrow(() => WW.analyze([{ name: 'Fan', category: 'Cooling', power: 75, quantity: 2, hours: 8 }], 30)),
            analyzeNullId: mustThrow(() => WW.analyze([{ ...base, id: null }], 30)),
            scenarioMissingId: mustThrow(() => WW.scenario([{ name: 'Fan', category: 'Cooling', power: 75, quantity: 2, hours: 8 }], 30, { mode: 'none' }, {})),
            applianceMissingId: mustThrow(() => WWStudio.appliance({ name: 'Fan', category: 'Cooling', power: 75, quantity: 2, hours: 8 })),
            applianceNullId: mustThrow(() => WWStudio.appliance({ ...base, id: null })),
            applianceFalseObs: mustThrow(() => WWStudio.appliance({ ...base, observation: false })),
            applianceFalseRef: mustThrow(() => WWStudio.appliance({ ...base, reference: false })),
            applianceZeroObs: mustThrow(() => WWStudio.appliance({ ...base, observation: 0 })),
            applianceOmittedObsValid: WWStudio.appliance(base).observation === null,
            applianceNullObsValid: WWStudio.appliance({ ...base, observation: null, reference: null }).observation === null,
        };
    }''')
    for k, ok in direct_api.items():
        check(f'Direct API contract: {k}', ok)

    # 2. Legitimate UI new-appliance creation workflow still assigns sequential IDs cleanly.
    page.get_by_role('button', name='Build my home', exact=True).click()
    page.wait_for_timeout(120)
    page.get_by_role('button', name='Add custom appliance', exact=True).click()
    page.get_by_label('Appliance name', exact=True).fill('Desk Fan')
    page.get_by_label('Category name', exact=True).fill('Cooling')
    page.get_by_label('Rated power (W)', exact=True).fill('50')
    page.get_by_label('Quantity', exact=True).fill('1')
    page.get_by_label('Effective hours/day', exact=True).fill('4')
    page.get_by_role('button', name='Save appliance', exact=True).click()
    check('explicit new-appliance UI workflow creates ID 1 record',
          '1 records' in page.locator('#view').inner_text() and 'Desk Fan' in page.locator('#view').inner_text())

    # 3. Committed-state preservation across rejected file imports via UI.
    page.evaluate("() => location.hash = 'reports'")
    page.wait_for_timeout(100)
    page.get_by_label('Import household profile').set_input_files({
        'name': 'valid-2.json',
        'mimeType': 'application/json',
        'buffer': json.dumps(BASE_PROFILE).encode('utf-8'),
    })
    page.wait_for_timeout(150)
    check('valid 2-appliance import establishes committed personal state',
          '2 records' in page.locator('#view').inner_text() and 'Ceiling fan' in page.locator('#view').inner_text())

    page.evaluate("() => location.hash = 'reports'")
    page.wait_for_timeout(100)
    for label, mut in [
        ('missing id UI import', lambda p: p['appliances'][0].pop('id')),
        ('null id UI import', lambda p: p['appliances'][0].__setitem__('id', None)),
        ('boolean false observation UI import', lambda p: p['appliances'][0].__setitem__('observation', False)),
        ('boolean false reference UI import', lambda p: p['appliances'][0].__setitem__('reference', False)),
        ('string observation UI import', lambda p: p['appliances'][0].__setitem__('observation', 'bad')),
    ]:
        page.get_by_label('Import household profile').set_input_files({
            'name': 'bad.json',
            'mimeType': 'application/json',
            'buffer': make_variant(mut).encode('utf-8'),
        })
        page.wait_for_timeout(100)
        rejected_msg = 'Import rejected:' in page.locator('#view').inner_text()
        page.evaluate("() => location.hash = 'appliances'")
        page.wait_for_timeout(80)
        state_preserved = ('2 records' in page.locator('#view').inner_text()
                           and 'Ceiling fan' in page.locator('#view').inner_text()
                           and 'LED bulb' in page.locator('#view').inner_text())
        check(f'{label} rejected & committed 2-appliance state preserved', rejected_msg and state_preserved)
        page.evaluate("() => location.hash = 'reports'")
        page.wait_for_timeout(80)

    browser.close()

check('zero browser console/page errors', not errors, errors)
check('zero HTTP(S) requests', not requests, requests)

summary = {
    'passed': sum(r['passed'] for r in results),
    'failed': sum(not r['passed'] for r in results),
    'total': len(results),
    'errors': errors,
    'requests': requests,
    'results': results,
}
(out / 'ww-d012-results.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
print(f"{summary['passed']}/{summary['total']} passed", flush=True)
raise SystemExit(1 if summary['failed'] else 0)
