"""Runtime verification: engine indicator, diagnostics, routing, failure no-fallback, offline & static HTTP hosting."""
import functools
import hashlib
import http.server
import json
import pathlib
import socketserver
import sys
import threading
from playwright.sync_api import sync_playwright

root = pathlib.Path(__file__).resolve().parents[1]
out = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else root / 'wasm-evidence/runtime'
out.mkdir(parents=True, exist_ok=True)
shots_dir = out / 'screenshots'
shots_dir.mkdir(parents=True, exist_ok=True)

wasm_sha256 = hashlib.sha256((root / 'dashboard/wasm/wattwise_wasm.wasm').read_bytes()).hexdigest()
offline_html = (root / 'dashboard/index.html').read_text(encoding='utf-8')
website_dir = root / 'website'

results = []
errors = []
external_requests = []
screenshots = []


def check(name, ok, detail=None):
    results.append({'name': name, 'passed': bool(ok), **({'detail': detail} if detail is not None else {})})
    print(('PASS ' if ok else 'FAIL ') + name, flush=True)


def shot(page, name, full_page=True):
    p = shots_dir / f'{name}.png'
    page.screenshot(path=str(p), full_page=full_page, animations='disabled')
    screenshots.append(p.name)


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        '.wasm': 'application/wasm',
        '.js': 'application/javascript',
        '.css': 'text/css',
        '.html': 'text/html',
    }

    def log_message(self, fmt, *args):
        pass


with sync_playwright() as p:
    browser = p.chromium.launch(headless=True, args=['--no-sandbox'])

    # 1. Offline file:// delivery check + offline context runtime/routing/diagnostics/screenshots.
    ctx = browser.new_context(offline=True, viewport={'width': 1440, 'height': 940}, reduced_motion='reduce')
    page = ctx.new_page()
    page.set_default_timeout(8000)
    page.on('pageerror', lambda e: errors.append(f'offline pageerror: {e}'))
    page.on('console', lambda m: errors.append(f'offline console: {m.text}') if m.type == 'error' else None)
    page.on('request', lambda r: external_requests.append(r.url) if r.url.startswith(('http:', 'https:')) else None)

    file_delivery = 'file URL'
    try:
        page.goto((root / 'dashboard/index.html').as_uri(), timeout=10000)
    except Exception as exc:
        file_delivery = f'fallback in-memory ({exc})'
        page.close()
        page = ctx.new_page()
        page.set_default_timeout(8000)
        page.on('pageerror', lambda e: errors.append(f'offline pageerror: {e}'))
        page.on('console', lambda m: errors.append(f'offline console: {m.text}') if m.type == 'error' else None)
        page.on('request', lambda r: external_requests.append(r.url) if r.url.startswith(('http:', 'https:')) else None)
        page.set_content(offline_html)

    page.wait_for_function('() => window.WWWasm && window.WWWasm.isActive()')
    status_text = page.locator('#engine-status-text').inner_text()
    check('offline engine status shows C++17 / WebAssembly — Active', status_text == 'C++17 / WebAssembly — Active', status_text)

    # Diagnostic panel verification.
    page.get_by_role('button', name='Engine diagnostics', exact=True).click()
    page.wait_for_timeout(100)
    diag_text = page.locator('#view').inner_text()
    check('diagnostics shows 2.0.0-rc2 and ABI v2', '2.0.0-rc2' in diag_text and 'ABI v2' in diag_text)
    check('diagnostics shows exact .wasm SHA-256', wasm_sha256 in diag_text, wasm_sha256)
    check('diagnostics shows 21 C++ capabilities', 'Verified C++ capabilities (21)' in diag_text)
    before_ping = page.evaluate('() => WWWasm.getState().callCount')
    page.get_by_role('button', name='Verify C++ Engine Ping', exact=True).click()
    after_ping = page.evaluate('() => WWWasm.getState().callCount')
    check('Verify C++ Engine Ping increments real C++ call count', after_ping >= before_ping + 2, {'before': before_ping, 'after': after_ping})
    shot(page, 'diagnostics-light')

    # Browser-to-WASM routing across all migrated UI flows.
    page.evaluate("() => location.hash = 'overview'")
    page.wait_for_timeout(80)
    page.get_by_role('button', name='Explore demonstration home', exact=True).click()
    page.wait_for_timeout(120)
    shot(page, 'overview-light')

    # Switch to dark theme and capture overview + savings + health + forecast + tariff.
    page.evaluate("() => location.hash = 'settings'")
    page.get_by_label('Theme', exact=True).select_option('dark')
    page.evaluate("() => location.hash = 'overview'")
    page.wait_for_timeout(100)
    shot(page, 'overview-dark')

    counts_before_health = page.evaluate('() => WWWasm.getState().operationCounts')
    page.evaluate("() => location.hash = 'health'")
    page.wait_for_timeout(100)
    page.get_by_label('Efficiency appliance').select_option('2')
    page.get_by_label('Comparable appliance service confirmed').check()
    page.get_by_role('button', name='Calculate efficiency comparison', exact=True).click()
    page.get_by_text('Reconcile household electricity bill', exact=True).click()
    page.get_by_label('Reported household consumption (kWh)').fill('180')
    page.get_by_label('Household bill source').fill('Synthetic test')
    page.get_by_role('button', name='Reconcile bill', exact=True).click()
    counts_after_health = page.evaluate('() => WWWasm.getState().operationCounts')
    check('Health UI routed efficiency & reconciliation & screening to C++ WASM',
          counts_after_health.get('compare_efficiency', 0) > counts_before_health.get('compare_efficiency', 0)
          and counts_after_health.get('reconcile_household', 0) > counts_before_health.get('reconcile_household', 0)
          and counts_after_health.get('assess_appliance', 0) > counts_before_health.get('assess_appliance', 0),
          counts_after_health)
    shot(page, 'health-dark')

    counts_before_scenario = page.evaluate('() => WWWasm.getState().operationCounts')
    page.evaluate("() => location.hash = 'scenario'")
    page.wait_for_timeout(100)
    page.get_by_role('button', name='Optimization preset', exact=True).click()
    page.wait_for_timeout(100)
    counts_after_scenario = page.evaluate('() => WWWasm.getState().operationCounts')
    check('Savings Studio routed scenario_compare & project_savings to C++ WASM',
          counts_after_scenario.get('scenario_compare', 0) > counts_before_scenario.get('scenario_compare', 0)
          and counts_after_scenario.get('project_savings', 0) > counts_before_scenario.get('project_savings', 0),
          counts_after_scenario)
    shot(page, 'scenario-dark')

    counts_before_forecast = page.evaluate('() => WWWasm.getState().operationCounts')
    page.evaluate("() => location.hash = 'forecast'")
    page.wait_for_timeout(100)
    page.get_by_label('Moving-average window').fill('2')
    page.get_by_label('Moving-average window').press('Tab')
    counts_after_forecast = page.evaluate('() => WWWasm.getState().operationCounts')
    check('Forecast Lab routed forecast & backtest to C++ WASM',
          counts_after_forecast.get('forecast', 0) > counts_before_forecast.get('forecast', 0)
          and counts_after_forecast.get('backtest', 0) > counts_before_forecast.get('backtest', 0),
          counts_after_forecast)
    shot(page, 'forecast-dark')

    counts_before_tariff = page.evaluate('() => WWWasm.getState().operationCounts')
    page.evaluate("() => location.hash = 'tariff'")
    page.wait_for_timeout(100)
    counts_after_tariff = page.evaluate('() => WWWasm.getState().operationCounts')
    check('Tariff Explorer routed billing & tariff_curve to C++ WASM',
          counts_after_tariff.get('billing', 0) > counts_before_tariff.get('billing', 0)
          and counts_after_tariff.get('tariff_curve', 0) > counts_before_tariff.get('tariff_curve', 0),
          counts_after_tariff)
    shot(page, 'tariff-dark')

    # Mobile responsive screenshot.
    page.set_viewport_size({'width': 390, 'height': 844})
    page.evaluate("() => location.hash = 'overview'")
    page.wait_for_timeout(100)
    check('mobile 390px zero horizontal overflow', page.evaluate('document.documentElement.scrollWidth <= innerWidth'))
    shot(page, 'mobile-390-dark', full_page=False)

    final_allocs = page.evaluate('() => WWWasm.getState().activeAllocations')
    check('zero leaked WASM heap allocations after full UI tour', final_allocs == 0, final_allocs)
    ctx.close()

    # 2. Initialization failure & no hidden JS fallback tests (corrupted embedded WASM hash in HTML).
    fail_ctx = browser.new_context(offline=True, viewport={'width': 1280, 'height': 800})
    fail_page = fail_ctx.new_page()
    corrupted_html = offline_html.replace(wasm_sha256, '0' * 64)
    # Recompute CSP hash for the modified inline manifest script so CSP executes it and tests real SHA-256 rejection.
    import base64 as _b64, re as _re
    m_old = _re.search(r"<script>('use strict';\nwindow\.WW_EXPECTED_WASM_SHA256 = '[^']+';\nwindow\.WW_EMBEDDED_WASM_B64 = '[^']+';\n)</script>", offline_html)
    m_new = _re.search(r"<script>('use strict';\nwindow\.WW_EXPECTED_WASM_SHA256 = '[^']+';\nwindow\.WW_EMBEDDED_WASM_B64 = '[^']+';\n)</script>", corrupted_html)
    assert m_old and m_new
    h_old = _b64.b64encode(hashlib.sha256(m_old.group(1).encode('utf-8')).digest()).decode('ascii')
    h_new = _b64.b64encode(hashlib.sha256(m_new.group(1).encode('utf-8')).digest()).decode('ascii')
    corrupted_html = corrupted_html.replace(f"'sha256-{h_old}'", f"'sha256-{h_new}'")
    fail_page.set_content(corrupted_html)
    fail_page.wait_for_function('() => window.WWWasm && window.WWWasm.getState().status === "failed"')
    fail_status = fail_page.locator('#engine-status-text').inner_text()
    check('failure state never labels engine as Active',
          'Active' not in fail_status and fail_status == 'C++17 / WebAssembly — Unavailable', fail_status)
    fail_view = fail_page.locator('#view').inner_text()
    check('failure UI blocks migrated flows immediately with explicit no-fallback message',
          'failed to initialize' in fail_view and 'No silent JavaScript fallback' in fail_view and '142.95' not in fail_view)
    no_fallback = fail_page.evaluate('''() => {
        const fns = [
            () => WW.analyze([{id:1,name:'Fan',category:'Cooling',power:75,quantity:2,hours:8}], 30),
            () => WW.billing({mode:'flat',fixed:100,rate:7}, 100),
            () => WWStudio.estimate(75, 2, 8, 30),
            () => WWStudio.efficiency({power:75,quantity:2,hours:8}, 30, 30, 36, {mode:'none'}, true),
            () => WW.forecast([], 'monthly', 'user_entered_estimate', '2026-12-01', 2),
        ];
        return fns.every(fn => { try { fn(); return false; } catch (e) { return /unavailable/i.test(e.message); } });
    }''')
    check('all migrated JS entrypoints fail closed when WASM unavailable', no_fallback)
    shot(fail_page, 'init-failure-no-fallback', full_page=False)
    fail_ctx.close()

    # 3. Real Static-Hosted HTTP distribution test (dist/website).
    handler = functools.partial(QuietHandler, directory=str(website_dir))
    with socketserver.TCPServer(('127.0.0.1', 0), handler) as httpd:
        port = httpd.server_address[1]
        t = threading.Thread(target=httpd.serve_forever, daemon=True)
        t.start()
        try:
            http_ctx = browser.new_context(offline=False, viewport={'width': 1440, 'height': 940})
            http_page = http_ctx.new_page()
            http_errors = []
            http_reqs = []
            wasm_responses = []
            http_page.on('pageerror', lambda e: http_errors.append(str(e)))
            http_page.on('console', lambda m: http_errors.append(m.text) if m.type == 'error' else None)
            http_page.on('request', lambda r: http_reqs.append(r.url))
            http_page.on('response', lambda r: wasm_responses.append((r.url, r.status)) if r.url.endswith('.wasm') else None)

            http_page.goto(f'http://127.0.0.1:{port}/index.html', timeout=10000)
            http_page.wait_for_function('() => window.WWWasm && window.WWWasm.isActive()')
            http_state = http_page.evaluate('() => WWWasm.getState()')
            check('static-hosted site fetches .wasm with HTTP 200',
                  len(wasm_responses) == 1 and wasm_responses[0][1] == 200, wasm_responses)
            check('static-hosted site activates C++17 / WebAssembly with matching SHA-256',
                  http_state['status'] == 'active' and http_state['wasmSha256'] == wasm_sha256
                  and 'Same-origin HTTP/HTTPS fetch' in (http_state['deliveryMode'] or ''), http_state['deliveryMode'])
            check('static-hosted site makes zero external requests',
                  all(u.startswith(f'http://127.0.0.1:{port}/') for u in http_reqs), http_reqs)

            http_page.get_by_role('button', name='Explore demonstration home', exact=True).click()
            http_page.wait_for_timeout(120)
            http_view = http_page.locator('#view').inner_text()
            check('static-hosted UI displays C++ comprehensive 142.95 kWh & ₹757.70',
                  '142.95 kWh' in http_view and '757.70' in http_view)
            check('static-hosted site zero console/page errors', not http_errors, http_errors)
            http_ctx.close()

            # 3b. Nested repository URL static hosting (e.g., GitHub Pages /wattwise-studio/index.html).
            nested_dir = out / 'nested-host-root'
            nested_sub = nested_dir / 'wattwise-studio'
            if nested_sub.exists():
                import shutil as _sh
                _sh.rmtree(nested_sub)
            import shutil as _sh2
            nested_dir.mkdir(parents=True, exist_ok=True)
            _sh2.copytree(website_dir, nested_sub, dirs_exist_ok=True)
            nested_handler = functools.partial(QuietHandler, directory=str(nested_dir))
            with socketserver.TCPServer(('127.0.0.1', 0), nested_handler) as nhttpd:
                nport = nhttpd.server_address[1]
                nt = threading.Thread(target=nhttpd.serve_forever, daemon=True)
                nt.start()
                try:
                    n_ctx = browser.new_context(offline=False, viewport={'width': 1440, 'height': 940})
                    n_page = n_ctx.new_page()
                    n_errors = []
                    n_reqs = []
                    n_page.on('pageerror', lambda e: n_errors.append(str(e)))
                    n_page.on('console', lambda m: n_errors.append(m.text) if m.type == 'error' else None)
                    n_page.on('request', lambda r: n_reqs.append(r.url))
                    n_page.goto(f'http://127.0.0.1:{nport}/wattwise-studio/index.html', timeout=10000)
                    n_page.wait_for_function('() => window.WWWasm && window.WWWasm.isActive()')
                    n_st = n_page.evaluate('() => WWWasm.getState()')
                    check('nested repo URL loads WASM under /wattwise-studio/',
                          n_st['status'] == 'active' and n_st['wasmSha256'] == wasm_sha256
                          and any(u.endswith('/wattwise-studio/wasm/wattwise_wasm.wasm') for u in n_reqs)
                          and not n_errors,
                          {'reqs': n_reqs, 'errors': n_errors})
                    n_ctx.close()
                finally:
                    nhttpd.shutdown()

            # 4. Missing .wasm on static site fails closed.
            bad_ctx = browser.new_context(offline=False, viewport={'width': 1280, 'height': 800})
            bad_page = bad_ctx.new_page()
            bad_page.route('**/wattwise_wasm.wasm', lambda route: route.fulfill(status=404, body='Not Found'))
            bad_page.goto(f'http://127.0.0.1:{port}/index.html', timeout=10000)
            bad_page.wait_for_function('() => window.WWWasm && window.WWWasm.getState().status === "failed"')
            bad_st = bad_page.evaluate('() => WWWasm.getState()')
            check('static-hosted HTTP 404 .wasm fails closed',
                  bad_st['status'] == 'failed' and 'HTTP 404' in (bad_st['error'] or ''), bad_st['error'])
            bad_ctx.close()
        finally:
            httpd.shutdown()

    browser.close()

check('offline run zero browser console/page errors', not errors, errors)
check('offline run zero external HTTP(S) requests', not external_requests, external_requests)

summary = {
    'file_delivery': file_delivery,
    'wasm_sha256': wasm_sha256,
    'passed': sum(r['passed'] for r in results),
    'failed': sum(not r['passed'] for r in results),
    'total': len(results),
    'screenshots': screenshots,
    'errors': errors,
    'external_requests': external_requests,
    'results': results,
}
(out / 'runtime-results.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
print(f"{summary['passed']}/{summary['total']} passed", flush=True)
raise SystemExit(1 if summary['failed'] else 0)
