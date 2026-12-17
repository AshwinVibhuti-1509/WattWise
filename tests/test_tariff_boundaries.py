"""WW-D011 real Chromium regression (optional developer tooling)."""
from pathlib import Path
import json, shutil
from playwright.sync_api import sync_playwright
root=Path(__file__).resolve().parents[1];out=root/'evidence/visual-rc3';out.mkdir(parents=True,exist_ok=True)
results=[];errors=[];requests=[]
def check(name,ok):
    results.append({'name':name,'passed':bool(ok)});print(('PASS ' if ok else 'FAIL ')+name,flush=True)
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path=shutil.which('chromium') or None,headless=True,args=['--no-sandbox']);ctx=browser.new_context(offline=True,viewport={'width':1440,'height':940},reduced_motion='reduce');page=ctx.new_page();page.set_default_timeout(8000)
    def observe(pg):
        pg.on('pageerror',lambda e:errors.append(str(e)));pg.on('console',lambda e:errors.append(e.text) if e.type=='error' else None);pg.on('request',lambda r:requests.append(r.url) if r.url.startswith(('http:','https:')) else None)
    observe(page);delivery='file URL'
    try:page.goto((root/'dashboard/index.html').as_uri(),timeout=8000)
    except Exception as e:
        if 'ERR_BLOCKED_BY_ADMINISTRATOR' not in str(e):raise
        delivery='exact standalone HTML in memory; file URL blocked by managed policy';page.close();page=ctx.new_page();observe(page);page.set_default_timeout(8000);page.set_content((root/'dashboard/index.html').read_text())
    def nav(key):
        page.evaluate('(k)=>location.hash=k',key);page.wait_for_function('(k)=>document.querySelector("nav a[aria-current=page]").getAttribute("href")==="#"+k',arg=key)
    def text():return page.locator('#view').inner_text()
    def snapshot():return page.evaluate('''()=>({mode:document.querySelector('[aria-label="Model"]').value,fields:[...document.querySelectorAll('#view input')].map(x=>[x.getAttribute('aria-label'),x.value]),bill:[...document.querySelectorAll('.metric strong')].map(x=>x.textContent),rows:[...document.querySelectorAll('tbody tr')].map(x=>x.innerText)})''')
    nav('tariff');add=page.get_by_role('button',name='Add finite slab');remove=page.get_by_role('button',name='Remove',exact=True);threshold=page.get_by_label('Cumulative upper kWh',exact=True)
    check('ordinary progressive tariff bill','757.70' in text());add.click();check('successful addition below capacity',threshold.count()==3 and add.is_enabled())
    for _ in range(60):add.click()
    check('64 slabs including unlimited',threshold.count()==63 and remove.count()==63);check('capacity button disabled',add.is_disabled());check('accessible capacity feedback',page.locator('#slab-capacity').is_visible() and 'Maximum 64 slabs' in page.locator('#slab-capacity').inner_text() and add.get_attribute('aria-describedby')=='slab-capacity')
    prior=snapshot();add.scroll_into_view_if_needed();box=add.bounding_box();page.mouse.click(box['x']+box['width']/2,box['y']+box['height']/2);check('disabled 65th click preserves tariff',snapshot()==prior)
    add.dispatch_event('click');check('guarded 65th dispatch preserves tariff and bill',snapshot()==prior and 'previous tariff retained' in text());check('no uncaught error at capacity',not errors);remove.last.click();check('remove at capacity re-enables addition',threshold.count()==62 and add.is_enabled());add.click();check('addition succeeds again',threshold.count()==63 and add.is_disabled())
    page.get_by_role('button',name='Restore fixture tariff').click();threshold.nth(1).fill('1e308');threshold.nth(1).press('Tab');check('large threshold accepted',float(threshold.nth(1).input_value())==1e308);prior=snapshot();add.click();check('unrepresentable increment rejected',threshold.count()==2 and snapshot()==prior);check('visible numeric boundary feedback','strictly greater finite threshold' in text() and page.locator('.notice.error').is_visible());check('correct bill after rejection','757.70' in text());check('no uncaught error at numeric boundary',not errors)
    threshold.nth(1).fill('200');threshold.nth(1).press('Tab');add.click();check('adjust threshold then add',threshold.count()==3);remove.last.click();check('ordinary removal',threshold.count()==2)
    model=page.get_by_label('Model',exact=True);model.select_option('flat');check('flat bill retained','1,100.65' in text());model.select_option('zero');check('zero charge retained','₹0.00' in text());model.select_option('none');check('absent tariff retained','Tariff unconfigured.' in text());model.select_option('progressive');check('progressive bill restored','757.70' in text())
    nav('scenario');details=page.locator('details.assumptions');check('projection assumptions collapsed by default',not details.evaluate('(e)=>e.open'));details.locator('summary').focus();page.keyboard.press('Enter');check('keyboard opens assumptions',details.evaluate('(e)=>e.open'));page.get_by_role('button',name='Optimization preset').click();check('projection assumptions collapse on fresh render',not details.evaluate('(e)=>e.open'));details.locator('summary').click();page.get_by_text('Treat 28–31-day period as representative monthly usage').click();check('expanded annual projection works','522.00' in text());check('no network requests',not requests);check('no browser console/page errors',not errors)
    report={'browser':browser.version,'delivery':delivery,'results':results,'passed':sum(x['passed'] for x in results),'failed':sum(not x['passed'] for x in results),'errors':errors,'external_requests':requests};(out/'tariff-boundaries.json').write_text(json.dumps(report,indent=2));browser.close()
print(f"{report['passed']}/{len(results)} passed");raise SystemExit(bool(report['failed']))
