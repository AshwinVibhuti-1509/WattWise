"""Development-only Chromium tests. Run: python tests/test_dashboard.py [--screenshots]."""
from pathlib import Path
from playwright.sync_api import sync_playwright
import json, sys, tempfile, time, shutil
root=Path(__file__).resolve().parents[1]; out=root/'evidence/visual'; out.mkdir(parents=True,exist_ok=True)
results=[]; errors=[]; requests=[]; screenshots=[]
def check(name,cond):
    results.append({'name':name,'passed':bool(cond)}); print(('PASS ' if cond else 'FAIL ')+name,flush=True)
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path=shutil.which('chromium') or None,headless=True,args=['--no-sandbox'])
    context=browser.new_context(viewport={'width':1440,'height':960},offline=True,accept_downloads=True,reduced_motion='reduce'); page=context.new_page()
    page.on('pageerror',lambda e:errors.append(str(e)))
    page.on('console',lambda m:errors.append(m.text) if m.type=='error' else None)
    page.on('request',lambda r:requests.append(r.url) if r.url.startswith(('http:','https:')) else None)
    delivery='file-url'
    try: page.goto((root/'dashboard/index.html').as_uri(),timeout=10000)
    except Exception as ex:
        if 'ERR_BLOCKED_BY_ADMINISTRATOR' not in str(ex):raise
        # The managed Chromium policy prohibits URL navigation. Test the exact standalone
        # local document as in-memory authored content without changing browser policy.
        delivery='in-memory standalone HTML; managed browser blocks file URL navigation'
        page.close();page=context.new_page();page.on('pageerror',lambda e:errors.append(str(e)));page.on('console',lambda m:errors.append(m.text) if m.type=='error' else None);page.on('request',lambda r:requests.append(r.url) if r.url.startswith(('http:','https:')) else None);page.set_content((root/'dashboard/index.html').read_text(encoding='utf-8'))
    page.wait_for_selector('h1')
    def nav(key):
        page.evaluate('(k)=>location.hash=k',key);page.wait_for_function('(k)=>document.querySelector("nav a[aria-current=page]").getAttribute("href")==="#"+k',arg=key)
    check('standalone document loads correct overview','142.95' in page.locator('#view').inner_text() and '757.70' in page.locator('#view').inner_text())
    nav('appliances');page.get_by_label('Search',exact=True).fill('Water');page.get_by_label('Search',exact=True).press('Tab');check('search filters appliance',page.locator('tbody tr').count()==1);page.get_by_role('button',name='Reset',exact=True).click();check('reset restores five appliances',page.locator('tbody tr').count()==5)
    page.get_by_label('Category',exact=True).select_option('Electronics');check('category filter',page.locator('tbody tr').count()==2);page.get_by_role('button',name='Reset',exact=True).click();page.get_by_label('Sort by').select_option('power');check('power sort', 'Water heater' in page.locator('tbody tr').first.inner_text());page.get_by_role('button',name='Descending ↓').click();check('ascending sort','LED bulbs' in page.locator('tbody tr').first.inner_text())
    nav('scenario');page.get_by_role('button',name='Optimization preset').click();text=page.locator('#view').inner_text();check('scenario fixture B exact displayed outputs',all(v in text for v in ['43.50','99.45','259.90','497.80','757.70']));page.get_by_role('button',name='Save comparison').click();check('save comparison','Scenario 1' in page.locator('#view').inner_text());page.get_by_label('Fans revised hours').fill('10');page.get_by_label('Fans revised hours').press('Tab');check('numeric scenario recalculates','16.50' in page.locator('#view').inner_text());page.get_by_role('button',name='Reset all').click();check('scenario reset','142.95' in page.locator('#view').inner_text());page.get_by_role('button',name='Optimization preset').click();page.get_by_text('Advanced projection assumptions',exact=True).click();page.get_by_text('Treat 28–31-day period as representative monthly usage').click();check('annualized projection','522.00' in page.locator('#view').inner_text());page.get_by_label('Emission factor kg CO₂e/kWh (blank = N/A)').fill('0.5');page.get_by_label('Emission factor kg CO₂e/kWh (blank = N/A)').press('Tab');check('carbon factor','21.75 kg CO₂e' in page.locator('#view').inner_text())
    nav('tariff');page.get_by_label('Model',exact=True).select_option('none');check('absent tariff N/A','Tariff unconfigured' in page.locator('#view').inner_text());page.get_by_label('Model',exact=True).select_option('zero');check('zero tariff numeric zero','₹0.00' in page.locator('#view').inner_text());page.get_by_label('Model',exact=True).select_option('progressive');page.get_by_label('Consumption kWh',exact=True).fill('200.01');page.get_by_label('Consumption kWh',exact=True).press('Tab');check('progressive boundary','1,100.08' in page.locator('#view').inner_text())
    nav('history');page.get_by_label('Granularity').select_option('daily');check('daily empty state','No compatible historical records' in page.locator('#view').inner_text());page.get_by_label('Granularity').select_option('monthly');check('monthly history three rows',page.locator('tbody tr').count()==3)
    nav('forecast');check('forecast 150','150.00 kWh' in page.locator('#view').inner_text());page.get_by_label('Moving-average window').fill('2');page.get_by_label('Moving-average window').press('Tab');check('forecast window 2 and backtest',all(s in page.locator('#view').inner_text() for s in ['165.00 kWh','45.00 kWh','25.00%']));page.get_by_label('Moving-average window').fill('5');page.get_by_label('Moving-average window').press('Tab');check('insufficient forecast','Insufficient completed history' in page.locator('#view').inner_text());page.get_by_label('Moving-average window').fill('3');page.get_by_label('Moving-average window').press('Tab')
    # use genuine C++ reports when available; hostile text supplied as a bounded fixture
    nav('reports');header='dataset_id,dataset_class,id,name,category,power_w,quantity,daily_hours,daily_kwh,period_kwh,share_percent\n';identity='0123456789abcdef0123456789abcdef,synthetic,'
    page.get_by_label('Import C++ CSV reports').set_input_files({'name':'appliance_summary.csv','mimeType':'text/csv','buffer':(header+identity+'1,"<img src=x onerror=alert(1)>","=2+2",10,1,1,0.01,0.3,100\n').encode()});page.wait_for_selector('tbody tr');check('hostile HTML rendered as text',page.locator('tbody img').count()==0 and '<img src=x' in page.locator('tbody').inner_text());
    try:
        with page.expect_download(timeout=5000) as d:page.get_by_role('button',name='Download browser preview CSV').click()
        check('browser export download',d.value.suggested_filename=='browser-preview-appliance_summary.csv' and "'=2+2" in Path(d.value.path()).read_text())
    except Exception as ex:
        if delivery=='file-url':raise
        print('SKIP managed browser download: '+str(ex),flush=True)
        check('browser CSV formula escaping',page.evaluate("()=>WWReports.csv(['category'],[['=2+2']]).includes(\"'=2+2\")"))
    page.get_by_role('button',name='Reset imported data').click();check('reset import','No reports imported' in page.locator('#view').inner_text());page.get_by_label('Import C++ CSV reports').set_input_files({'name':'appliance_summary.csv','mimeType':'text/csv','buffer':(header+identity+'1,A,B,10,1,-1e-999,0,0,100\n').encode()});page.wait_for_selector('.notice.error');check('negative underflow import rejected','Negative' in page.locator('.notice.error').inner_text())
    nav('architecture');page.locator('summary').nth(1).click();check('architecture details expand',page.locator('details').nth(1).get_attribute('open') is not None)
    nav('settings');page.get_by_label('Theme',exact=True).select_option('light');check('light theme',page.locator('html').get_attribute('data-theme')=='light');page.get_by_label('Theme',exact=True).select_option('dark');check('dark theme',page.locator('html').get_attribute('data-theme')=='dark')
    # Mathematical tests in real Chromium JS runtime.
    maths=page.evaluate('''()=>{const F=WW_FIXTURES.comprehensive,close=(a,b)=>Math.abs(a-b)<1e-8,throws=f=>{try{f();return false}catch{return true}},r={};r.fixtureA=close(WW.analyze(WW_FIXTURES.standard.appliances,30).total,103.5);r.fixtureB=close(WW.analyze(F.appliances,30).total,142.95);r.scenarioA=close(WW.scenario(WW_FIXTURES.standard.appliances,30,WW_FIXTURES.standard.tariff,{1:4}).cost,115);r.scenarioB=close(WW.scenario(F.appliances,30,F.tariff,{2:6,5:.5}).cost,259.9);const b=WW.scenario(F.appliances,30,{mode:'none'},{2:6});r.absent=b.cost===null;r.zero=WW.scenario(F.appliances,30,{mode:'flat',rate:0,fixed:0},{2:6}).cost===0;r.negative=WW.scenario(F.appliances,30,F.tariff,{2:12}).saved<0;r.zeroBase=WW.scenario([],30,F.tariff,{}).reduction===null;r.zeroCanonical=Object.is(WW.number('-0.0e10'),0);r.underflow=throws(()=>WW.number('-1e-999'));r.mape=close(WW.evaluate([{actual:100,predicted:90},{actual:120,predicted:110},{actual:140,predicted:150}]).mape,8.492063492063492);r.zeroMape=WW.evaluate([{actual:0,predicted:4}]).mape===null;r.backtest=WW.backtest(F.history,'monthly',WW.sources[0],'2026-12-01',2).rows[0].predicted===135;r.leap=WW.previous('daily','2024-03-01')==='2024-02-29';r.badDate=throws(()=>WW.validPeriod('daily','1900-02-29'));r.gap=throws(()=>WW.forecast(F.history.filter(x=>!x.period.endsWith('10')),'monthly',WW.sources[0],'2026-12-01',2));r.mixed=throws(()=>WW.forecast(F.history.map((x,i)=>i===1?{...x,source:WW.sources[1]}:x),'monthly',WW.sources[0],'2026-12-01',3));r.noMutation=F.appliances[1].hours===8;r.malformedCsv=throws(()=>WWReports.parse('a,b\\n"abc"q,2'));r.overflow=throws(()=>WW.billing({mode:'flat',fixed:0,rate:1e308},2));r.annualNonmonthly=WW.projection(b,1,true,null).annualEnergy===null;r.negativeUnderflowCsv=throws(()=>WWReports.validate('history.csv','dataset_id,dataset_class,granularity,period,source,energy_kwh\\n0123456789abcdef0123456789abcdef,synthetic,monthly,2026-09,user_entered_estimate,-1e-999'));return r}''')
    for name,v in maths.items():check('browser math '+name,v)
    page.evaluate('location.hash="overview"');page.wait_for_timeout(150)
    # Performance of actual in-browser computation, not chart/render/import benchmarks.
    perf=page.evaluate('''()=>{const a=Array.from({length:1000},(_,i)=>({id:i+1,name:'Appliance '+i,category:'Category '+i%10,power:100,quantity:1,hours:4}));const h=Array.from({length:10000},(_,i)=>({period:new Date(Date.UTC(1990,0,1)+i*86400000).toISOString().slice(0,10),granularity:'daily',source:WW.sources[0],kwh:i%100}));let t=performance.now();const x=WW.analyze(a,30);const analysis=performance.now()-t;t=performance.now();WW.scenario(a,30,WW_FIXTURES.comprehensive.tariff,{1:2});const scenario=performance.now()-t;t=performance.now();WW.backtest(h,'daily',WW.sources[0],'2026-12-01',7);const backtest=performance.now()-t;return{analysis,scenario,backtest,total:x.total,appliances:a.length,history:h.length}}''');(out/'browser-benchmark.json').write_text(json.dumps(perf,indent=2));check('1000/10000 workload',perf['total']==12000 and perf['history']==10000)
    if '--screenshots' in sys.argv:
        for width in [320,390,768,1024,1440]:
            page.set_viewport_size({'width':width,'height':900});
            for theme in ['dark','light']:
                nav('settings');page.get_by_label('Theme',exact=True).select_option(theme)
                for view in ['overview','analytics','forecast','scenario','reports','architecture']:
                    nav(view);page.wait_for_timeout(80);overflow=page.evaluate('document.documentElement.scrollWidth>innerWidth');check(f'layout {width} {theme} {view}',not overflow)
                    filename=f'{width}-{theme}-{view}.png';(out/'screenshots').mkdir(exist_ok=True);page.screenshot(path=str(out/'screenshots'/filename),full_page=True);screenshots.append(filename)
        page.set_viewport_size({'width':390,'height':844});nav('overview');page.get_by_role('button',name='Toggle navigation').click();check('mobile navigation open',page.locator('body').evaluate('(e)=>e.classList.contains("menu-open")'));page.get_by_role('link',name='Scenario Studio',exact=True).click();check('mobile navigation closes',not page.locator('body').evaluate('(e)=>e.classList.contains("menu-open")'))
    check('no external network requests',not requests);check('no browser console/page errors',not errors)
    report={'delivery_mode':delivery,'browser':browser.version,'platform':sys.platform,'results':results,'screenshots':screenshots,'console_errors':errors,'external_requests':requests,'passed':sum(x['passed'] for x in results),'failed':sum(not x['passed'] for x in results)};(out/'browser-results.json').write_text(json.dumps(report,indent=2));browser.close()
print(f"{report['passed']}/{len(results)} passed")
raise SystemExit(bool(report['failed']))
