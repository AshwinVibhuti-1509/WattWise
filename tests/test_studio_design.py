"""RC2 visual/interaction evidence. Playwright development tooling only."""
import json, pathlib, shutil, sys, math
from playwright.sync_api import sync_playwright
root=pathlib.Path(__file__).resolve().parents[1]
out=pathlib.Path(sys.argv[1]) if len(sys.argv)>1 else root/'evidence/studio-design'
out.mkdir(parents=True,exist_ok=True)
widths=[int(x) for x in sys.argv[2:]] or [320,390,768,1024,1440]
results=[]; errors=[]; requests=[]; ratios=[]; shots=[]
def check(name,ok):
    results.append({'name':name,'passed':bool(ok)});print(('PASS ' if ok else 'FAIL ')+name,flush=True)
def luminance(h):
    c=[int(h[i:i+2],16)/255 for i in (1,3,5)]
    c=[x/12.92 if x<=0.04045 else ((x+0.055)/1.055)**2.4 for x in c]
    return sum(a*b for a,b in zip(c,[.2126,.7152,.0722]))
def ratio(a,b):
    a,b=sorted([luminance(a),luminance(b)]);return (b+.05)/(a+.05)
html=(root/'dashboard/index.html').read_text(encoding='utf-8')
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path=shutil.which('chromium') or None,headless=True,args=['--no-sandbox'])
    ctx=browser.new_context(offline=True,viewport={'width':1440,'height':940},reduced_motion='reduce')
    def page_new():
        page=ctx.new_page();page.set_default_timeout(6000)
        page.on('pageerror',lambda e:errors.append(str(e)))
        page.on('console',lambda m:errors.append(m.text) if m.type=='error' else None)
        page.on('request',lambda r:requests.append(r.url) if r.url.startswith(('http:','https:')) else None)
        return page
    page=page_new();delivery='file URL'
    try:page.goto((root/'dashboard/index.html').as_uri(),timeout=10000)
    except Exception as e:
        if 'ERR_BLOCKED_BY_ADMINISTRATOR' not in str(e):raise
        delivery='exact standalone HTML in memory; managed file navigation blocked';page.close();page=page_new();page.set_content(html)
    def nav(key):
        page.evaluate('(k)=>location.hash=k',key);page.wait_for_timeout(60)
    def click(label):page.get_by_role('button',name=label,exact=True).click()
    def theme(t):
        nav('settings');page.get_by_label('Theme',exact=True).select_option(t)
    def shot(name):
        page.evaluate('window.scrollTo(0,0)');path=out/(name+'.png');page.screenshot(path=str(path),animations='disabled',full_page=False);shots.append(path.name)
    def layout(name):
        check(name,page.evaluate('document.documentElement.scrollWidth<=innerWidth'))
    try:
        # Capture initial experience before activation.
        for w in widths:
            page.set_viewport_size({'width':w,'height':940})
            for t in ('light','dark'):
                theme(t);nav('overview');layout(f'{w} {t} onboarding');shot(f'{w}-{t}-onboarding')
        page.set_viewport_size({'width':1440,'height':940});theme('light');nav('overview');click('Build my home');nav('overview')
        check('empty Home estimate and unavailable screening','0.00 kWh' in page.locator('#view').inner_text() and 'No comparable observations yet.' in page.locator('#view').inner_text())
        click('Add appliance');page.wait_for_selector('.editor-panel');check('Home primary Add opens actual editor',page.get_by_label('Appliance name').is_visible());check('Home editor focus',page.get_by_label('Appliance name').evaluate('(e)=>e===document.activeElement'))
        for label,value in [('Appliance name','Draft device'),('Rated power (W)','100'),('Quantity','2'),('Effective hours/day','3')]:page.get_by_label(label,exact=True).fill(value)
        check('valid draft preview uses existing energy equation','18.00 kWh' in page.locator('.editor-summary').inner_text())
        page.get_by_label('Effective hours/day').fill('-1e-999');check('invalid draft unavailable','N/A' in page.locator('.editor-summary').inner_text());click('Save appliance');check('invalid draft rejected','Not saved' in page.locator('.editor-panel').inner_text());page.get_by_label('Effective hours/day').fill('3');click('Cancel');check('cancel preserves empty home','0 records' in page.locator('#view').inner_text())
        # Representative synthetic evidence and real user workflow, no fabricated observations.
        nav('reports');page.get_by_label('Import household profile').set_input_files(str(root/'demos/studio-screening.json'));page.wait_for_selector('.library-item')
        nav('overview');check('Home screening summary uses evidence','3 comparable assessment(s)' in page.locator('#view').inner_text() and '2 elevated or significant' in page.locator('#view').inner_text());check('Home cost agrees with sample','757.70' in page.locator('.home-cost').inner_text())
        disclosure=page.locator('.disclosure-card');check('Home ranking starts collapsed',not disclosure.evaluate('(e)=>e.open'));disclosure.locator('summary').press('Enter');check('keyboard opens Home ranking',disclosure.evaluate('(e)=>e.open'))
        nav('health');ex=page.locator('.health-comparison details').first;ex.locator('summary').press('Enter');check('health explanation opens by keyboard',ex.evaluate('(e)=>e.open'));check('health shows evidence and paired energy',page.locator('.health-comparison .paired').count()>=3 and 'not authenticated' in ex.inner_text())
        nav('scenario');click('Optimization preset');check('scenario calculation remains available','Energy saved' in page.locator('#view').inner_text() and page.get_by_role('button',name='Save comparison').is_enabled());click('Save comparison');check('scenario save retained','Scenario 1' in page.locator('#view').inner_text());check('reduced motion stops fill transition',page.locator('.fill').first.evaluate('(e)=>getComputedStyle(e).transitionDuration')=='0s')
        # Explicitly validate text/controls and plots against actual computed theme tokens.
        pairs=[('ink','bg',4.5),('ink','panel',4.5),('ink','panel2',4.5),('muted','bg',4.5),('muted','panel',4.5),('muted','panel2',4.5),('accent','bg',4.5),('accent','panel',4.5),('accent-strong','panel2',4.5),('on-brand','brand',4.5),('nav-ink','side',4.5),('nav-muted','side',4.5),('nav-ink','nav-active',4.5),('hero-muted','hero-bg',4.5),('brand','hero-bg',4.5),('error','error-bg',4.5),('amber','warning-bg',4.5),('success','success-bg',4.5),('below','below-bg',4.5),('error','panel',4.5),('cyan','panel',4.5),('control-line','panel2',3),('control-line','panel',3),('plot-primary','panel2',3)]
        for t in ('light','dark'):
            theme(t)
            for a,b,threshold in pairs:
                colors=page.evaluate('([a,b])=>[a,b].map(k=>getComputedStyle(document.documentElement).getPropertyValue("--"+k).trim())',[a,b]);value=ratio(*colors);ratios.append({'theme':t,'foreground':a,'background':b,'colors':colors,'ratio':round(value,3),'minimum':threshold});check(f'{t} contrast {a}/{b}',value>=threshold)
            nav('analytics');bg=page.locator('.donut').evaluate('(e)=>getComputedStyle(e).backgroundImage');check(t+' chart palette resolved',bg.startswith('conic-gradient(') and 'var(' not in bg)
        # Responsive screenshots: 10 requested views including editor, plus onboarding above.
        for w in widths:
            page.set_viewport_size({'width':w,'height':940})
            for t in ('light','dark'):
                theme(t)
                if w<=900:
                    page.locator('#menu').press('Enter');check(f'{w} {t} keyboard mobile menu opens',page.locator('#menu').get_attribute('aria-expanded')=='true');page.keyboard.press('Escape');check(f'{w} {t} mobile Escape returns focus',page.locator('#menu').get_attribute('aria-expanded')=='false' and page.locator('#menu').evaluate('(e)=>e===document.activeElement'))
                for key in ('overview','appliances','health','analytics','scenario','advanced','reports','settings'):
                    nav(key);layout(f'{w} {t} {key}');shot(f'{w}-{t}-{key}')
                nav('appliances');click('Add custom appliance');layout(f'{w} {t} editor');shot(f'{w}-{t}-editor');click('Cancel')
        check('no HTTP(S) requests',not requests);check('no page or console errors',not errors)
    except Exception as e:
        check('design run completed',False);print(repr(e),flush=True);shot('failure')
    finally:
        (out/'design-results.json').write_text(json.dumps({'browser':browser.version,'delivery':delivery,'widths':widths,'passed':sum(x['passed'] for x in results),'failed':sum(not x['passed'] for x in results),'results':results,'contrast':ratios,'screenshots':shots,'errors':errors,'requests':requests},indent=2));browser.close()
print(f'{sum(x["passed"] for x in results)}/{len(results)} passed');raise SystemExit(any(not x['passed'] for x in results))
