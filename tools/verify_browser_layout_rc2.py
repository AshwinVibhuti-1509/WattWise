"""Additional real Chromium interaction, C++ report and screenshot verification.
Run from any directory: python tools/verify_browser_visual.py --interactions
Then python tools/verify_browser_visual.py --screenshots 320 390 768 1024 1440
Managed browser policy may prevent file URL navigation; in that case test the exact
standalone HTML in memory, explicitly record the direct-file gate as pending.
"""
from pathlib import Path
from playwright.sync_api import sync_playwright
from decimal import Decimal as D
from datetime import date, timedelta
import json, sys, shutil, time, csv, io, random, os
root=Path(__file__).resolve().parents[1];out=root/'evidence/visual';out.mkdir(parents=True,exist_ok=True)
results=[];errors=[];external=[];skips=[];perf={};screens=[]
def check(name,ok):
    results.append({'name':name,'passed':bool(ok)});print(('PASS ' if ok else 'FAIL ')+name,flush=True)
def bytes_csv(headers,rows):
    stream=io.StringIO(newline='');writer=csv.writer(stream);writer.writerow(headers);writer.writerows(rows);return stream.getvalue().encode()
def payload(name,buffer):return {'name':name,'mimeType':'text/csv','buffer':buffer}
def read_csv(path):
    with path.open(encoding='utf-8',newline='') as f:return list(csv.DictReader(f))
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path=os.environ.get('WATTWISE_CHROMIUM') or shutil.which('chromium') or None,headless=True,args=['--no-sandbox']);ctx=browser.new_context(viewport={'width':1440,'height':940},offline=True,accept_downloads=True,reduced_motion='reduce');page=ctx.new_page();page.set_default_timeout(8000)
    def observe(pg):
        pg.on('pageerror',lambda e:errors.append(str(e)));pg.on('console',lambda m:errors.append(m.text) if m.type=='error' else None);pg.on('request',lambda r:external.append(r.url) if r.url.startswith(('http:','https:')) else None)
    observe(page);delivery='file-url'
    try:page.goto((root/'dashboard/index.html').as_uri(),timeout=8000)
    except Exception as e:
        if 'ERR_BLOCKED_BY_ADMINISTRATOR' not in str(e):raise
        delivery='in-memory exact standalone HTML';skips.append('Direct file URL navigation: managed Chromium URLBlocklist prevents navigation; pending on normal browser. Policy unchanged.')
        page.close();page=ctx.new_page();page.set_default_timeout(8000);observe(page);page.set_content((root/'dashboard/index.html').read_text(encoding='utf-8'))
    page.wait_for_selector('h1')
    def nav(key):
        page.evaluate('(k)=>location.hash=k',key);page.wait_for_function('(k)=>document.querySelector("nav a[aria-current=page]").getAttribute("href")==="#"+k',arg=key)
    def text():return page.locator('#view').inner_text()
    reports=root/'evidence/visual-cpp/run/visual-cli/cpp-demo-reports'
    if not reports.exists(): reports=root/'native-evidence/final/visual-cli/cpp-demo-reports'
    if not reports.exists(): reports=root/'evidence/visual-cli/cpp-demo-reports'
    if not reports.exists(): reports=root/'demos/verified-reports'
    def import_files(directory):
        nav('reports');page.get_by_label('Import C++ CSV reports').set_input_files([str(x) for x in sorted(directory.glob('*.csv'))]);page.wait_for_selector('tbody tr');return directory
    if '--interactions' in sys.argv:
        # Actual compiled C++ report vs browser model agreement, using C++ exported results.
        import_files(reports/'Analysis report');check('actual C++ analysis reports accepted','Imported C++ report provenance' in text());page.get_by_role('button',name='Use consistent analysis in simulation').click();page.wait_for_selector('h1');nav('overview');check('explicit analysis activation and provenance','Read-only imported C++ analysis' in text() and '142.95' in text() and '757.70' in text());check('imported dataset selected',page.locator('#fixture').input_value()=='imported')
        meta=read_csv(reports/'Analysis report'/'report_metadata.csv')[0];scenario=read_csv(reports/'Scenario report'/'scenario_summary.csv')[0];forecast=read_csv(reports/'Forecast report'/'forecast.csv')[0];evaluation=read_csv(reports/'Evaluation report'/'evaluation_summary.csv')[0]
        actual=page.evaluate('''()=>{const f=WW_FIXTURES.comprehensive,s=WW.scenario(f.appliances,30,f.tariff,{2:6,5:.5}),a=WW.analyze(f.appliances,30),v=WW.forecast(f.history,'monthly',WW.sources[0],'2026-12-01',3),e=WW.backtest(f.history,'monthly',WW.sources[0],'2026-12-01',2);return{energy:a.total,bill:WW.billing(f.tariff,a.total).total,saved:s.saved,cost:s.cost,forecast:v.kwh,mae:e.mae,rmse:e.rmse,mape:e.mape}}''')
        expected={'energy':meta['total_kwh'],'bill':meta['total_cost_inr'],'saved':scenario['saved_kwh'],'cost':scenario['saved_cost_inr'],'forecast':forecast['forecast_kwh'],'mae':evaluation['mae_kwh'],'rmse':evaluation['rmse_kwh'],'mape':evaluation['mape_percent']};agree={k:abs(D(str(v))-D(expected[k]))<=D('0.00000001') for k,v in actual.items()};check('eight browser versus C++ export comparisons',all(agree.values()));(out/'cpp-browser-reference.json').write_text(json.dumps({'actual_browser':actual,'actual_cpp_export':expected,'match':agree},indent=2))
        nav('appliances');page.get_by_role('button',name='Water heater',exact=True).first.click();check('appliance inspection','ID 5 · Water heater' in text());nav('analytics');page.get_by_role('button',name='Heating',exact=True).click();check('category chart interaction','Heating: 41.97%' in text());nav('history');page.locator('svg.chart circle').first.focus();page.keyboard.press('Enter');check('keyboard chart inspection','2026-09 · 120.00 kWh' in text());check('reduced motion honored',page.evaluate('matchMedia("(prefers-reduced-motion: reduce)").matches'))
        nav('scenario');# imported preset is generic; explicitly reproduce C++ fixture scenario
        page.get_by_label('Fans hours slider').focus();page.keyboard.press('Home');check('keyboard slider updates numeric field',page.get_by_label('Fans revised hours').input_value()=='0');page.get_by_label('Fans revised hours').fill('6');page.get_by_label('Fans revised hours').press('Tab');page.get_by_label('Water heater revised hours').fill('0.5');page.get_by_label('Water heater revised hours').press('Tab');check('imported scenario recalculates',all(x in text() for x in ['43.50 kWh','259.90','99.45 kWh']));nav('reports');page.get_by_role('button',name='Reset imported data').click();check('reset removes imported simulation and preview',page.locator('#fixture').input_value()=='comprehensive' and 'No reports imported' in text())
        # Other actual report types, not fabricated presentation CSVs.
        for folder,filename,label in [('Forecast report','forecast.csv','Imported forecast results'),('Scenario report','scenario.csv','Imported scenario consumption comparison'),('Evaluation report','evaluation.csv','Imported evaluation absolute errors')]:
            import_files(reports/folder);options=page.get_by_label('Report',exact=True).locator('option');idx=[i for i in range(options.count()) if options.nth(i).inner_text()==filename][0];page.get_by_label('Report',exact=True).select_option(str(idx));check('actual '+folder+' chart',label in text());page.get_by_role('button',name='Reset imported data').click()
        # Reject cross-dataset identity and invalid UTF-8 before activation.
        header=['dataset_id','dataset_class','granularity','period','source','energy_kwh'];a='0123456789abcdef0123456789abcdef';b='11111111111111111111111111111111';h=bytes_csv(header,[[a,'synthetic','monthly','2026-09','user_entered_estimate',120],[b,'household','monthly','2026-10','user_entered_estimate',150]])
        page.get_by_label('Import C++ CSV reports').set_input_files(payload('history.csv',h));page.wait_for_selector('.notice.error');check('mixed identity/classification rejected','Conflicting dataset' in text());page.get_by_label('Import C++ CSV reports').set_input_files(payload('history.csv',b'\xff\xfe'));page.wait_for_selector('.notice.error');check('invalid UTF-8 rejected','encoded' in text().lower() or 'utf-8' in text().lower());page.get_by_label('Import C++ CSV reports').set_input_files(payload('history.csv',b'a'*(8*1024*1024+1)));page.wait_for_selector('.notice.error');check('oversized input rejected','size limit' in text())
        # Independent Decimal oracle, deterministic pseudo-random fixtures passed to actual JS runtime.
        rng=random.Random(17301);fixtures=[];oracle=[]
        for i in range(200):
            power=rng.randrange(1,2001);quantity=rng.randrange(1,10);h=rng.randrange(0,97)/4;days=rng.randrange(1,32);hours=rng.randrange(0,97)/4
            e=D(power)*D(quantity)*D(str(h))*D(days)/D(1000);r=D(power)*D(quantity)*D(str(hours))*D(days)/D(1000)
            def tariff(v):return D(100)+min(v,D(100))*D(4)+min(max(v-D(100),D(0)),D(100))*D(6)+max(v-D(200),D(0))*D(8)
            fixtures.append({'power':power,'quantity':quantity,'hours':h,'days':days,'override':hours});oracle.append([e,r,tariff(e),tariff(r),tariff(e)-tariff(r)])
        got=page.evaluate('''fixtures=>fixtures.map((f,i)=>{const s=WW.scenario([{id:i+1,name:'Synthetic',category:'Test',power:f.power,quantity:f.quantity,hours:f.hours}],f.days,WW_FIXTURES.comprehensive.tariff,{[i+1]:f.override});return [s.base.total,s.revised.total,s.bill,s.newBill,s.cost]})''',fixtures)
        comparisons=sum(abs(D(str(x))-y)<=D('0.0000001') for row,expected in zip(got,oracle) for x,y in zip(row,expected));check('1,000 independent Decimal randomized comparisons',comparisons==1000);(out/'browser-decimal-oracle.json').write_text(json.dumps({'seed':17301,'cases':len(fixtures),'comparisons':comparisons,'expected':1000,'fixtures':fixtures,'actual':got,'oracle':[[str(v) for v in row] for row in oracle]},indent=2))
        # Maximum workload, fully validated synthetic report fixture, actual UI timing.
        mheader=WW_META=['report_type','dataset_id','dataset_class','source','days','tariff_mode','fixed_charge_inr','flat_rate_inr_per_kwh','total_kwh','total_cost_inr','assumptions']
        aheader=['dataset_id','dataset_class','id','name','category','power_w','quantity','daily_hours','daily_kwh','period_kwh','share_percent']
        records=[[a,'synthetic',i+1,'Appliance '+str(i+1),'Category '+str(i%10),100,1,4,'0.4',12,'0.1'] for i in range(1000)];history=[[a,'synthetic','daily',(date(1990,1,1)+timedelta(days=i)).isoformat(),'user_entered_estimate',i%100] for i in range(10000)];batch=[payload('report_metadata.csv',bytes_csv(mheader,[['household_analysis',a,'synthetic','appliance_estimate',30,'unconfigured','','',12000,'','Constructed synthetic maximum workload fixture']])),payload('appliance_summary.csv',bytes_csv(aheader,records)),payload('history.csv',bytes_csv(header,history))]
        t=time.perf_counter();page.get_by_label('Import C++ CSV reports').set_input_files(batch);page.wait_for_selector('tbody tr');perf['import_preview_ms']=(time.perf_counter()-t)*1000;check('maximum report import', 'Imported C++ report provenance' in text());t=time.perf_counter();page.get_by_role('button',name='Use consistent analysis in simulation').click();page.locator('nav a[aria-current=page][href="#overview"]').wait_for(state='attached');perf['activate_and_overview_ms']=(time.perf_counter()-t)*1000;check('maximum dataset overview','12,000.00 kWh' in text());t=time.perf_counter();nav('appliances');perf['appliance_page_render_ms']=(time.perf_counter()-t)*1000;check('1000 appliances bounded rendering',page.locator('tbody tr').count()==50 and 'Page 1 / 20' in text());t=time.perf_counter();page.get_by_label('Search',exact=True).fill('Appliance 1000');page.get_by_label('Search',exact=True).press('Tab');perf['search_ms']=(time.perf_counter()-t)*1000;check('maximum search correct',page.locator('tbody tr').count()==1);page.get_by_role('button',name='Reset',exact=True).click();t=time.perf_counter();page.get_by_label('Sort by').select_option('name');perf['sort_ms']=(time.perf_counter()-t)*1000;check('maximum sort remains paginated',page.locator('tbody tr').count()==50);t=time.perf_counter();nav('scenario');perf['scenario_render_ms']=(time.perf_counter()-t)*1000;check('1000 scenario controls paginated',page.locator('.scenario-row').count()==50 and 'Page 1 / 20' in text());t=time.perf_counter();page.get_by_label('Appliance 1 revised hours').fill('2');page.get_by_label('Appliance 1 revised hours').press('Tab');perf['scenario_recalculate_ms']=(time.perf_counter()-t)*1000;check('maximum scenario correct','6.00 kWh' in text());nav('reports');page.get_by_role('button',name='Reset imported data').click()
        # Keyboard mobile navigation, no offscreen link focus; ESC and link selection.
        page.set_viewport_size({'width':390,'height':844});nav('overview');check('closed mobile sidebar hidden',page.locator('#sidebar').evaluate('(el)=>getComputedStyle(el).visibility')=='hidden');page.get_by_label('Toggle navigation').focus();page.keyboard.press('Enter');check('keyboard opens mobile navigation',page.locator('body').evaluate('(el)=>el.classList.contains("menu-open")'));page.keyboard.press('Escape');check('Escape closes menu',not page.locator('body').evaluate('(el)=>el.classList.contains("menu-open")'));page.get_by_label('Toggle navigation').click();page.get_by_role('link',name='Scenario Studio',exact=True).click();page.locator('nav a[aria-current=page][href="#scenario"]').wait_for(state='attached');check('mobile nav selects view and closes','Scenario Studio' in page.locator('h1').inner_text() and not page.locator('body').evaluate('(el)=>el.classList.contains("menu-open")'))
        (out/'browser-ui-performance.json').write_text(json.dumps({'environment':browser.version,'method':'Python monotonic end-to-end elapsed time for actual UI events; single run; milliseconds','workload':'1000 synthetic appliances, 10000 synthetic daily history rows, no tariff','timings':perf},indent=2))
    else:
        widths=[int(v) for v in sys.argv[sys.argv.index('--screenshots')+1:]] if '--screenshots' in sys.argv else [1440]
        for width in widths:
            page.set_viewport_size({'width':width,'height':900})
            for theme in ['dark','light']:
                nav('settings');page.get_by_label('Theme',exact=True).select_option(theme);page.locator('#fixture').select_option('comprehensive');nav('forecast');page.get_by_label('Moving-average window').fill('3');page.get_by_label('Moving-average window').press('Tab')
                for view in ['overview','appliances','analytics','tariff','history','forecast','scenario','reports','architecture','settings']:
                    nav(view)
                    if view=='forecast':page.get_by_label('Moving-average window').fill('2');page.get_by_label('Moving-average window').press('Tab')
                    if view=='scenario':page.get_by_role('button',name='Optimization preset').click()
                    if view=='reports':
                        page.get_by_label('Import C++ CSV reports').set_input_files([str(x) for x in sorted((reports/'Analysis report').glob('*.csv'))]);page.wait_for_selector('tbody tr');options=page.get_by_label('Report',exact=True).locator('option');idx=[i for i in range(options.count()) if options.nth(i).inner_text()=='appliance_summary.csv'][0];page.get_by_label('Report',exact=True).select_option(str(idx))
                    check(f'{width} {theme} {view} no page overflow',page.evaluate('document.documentElement.scrollWidth<=innerWidth'))
                    check(f'{width} {theme} {view} rendered without global error',page.locator('h1').inner_text()!='Unable to calculate')
                    filename=f'{width}-{theme}-{view}.png';(out/'screenshots').mkdir(exist_ok=True);page.screenshot(path=str(out/'screenshots'/filename),full_page=True);screens.append(filename)
                    if view=='reports':page.get_by_role('button',name='Reset imported data').click()
        # additional slide-friendly desktop screenshots of tariff/console companion and scenario
        if 1440 in widths:
            page.set_viewport_size({'width':1440,'height':900});nav('settings');page.get_by_label('Theme',exact=True).select_option('dark');nav('tariff');page.screenshot(path=str(out/'screenshots/1440-dark-tariff.png'),full_page=True);screens.append('1440-dark-tariff.png')
    check('zero external network requests',not external);check('zero console or page errors',not errors);report={'browser':browser.version,'delivery_mode':delivery,'pending':skips,'results':results,'screenshots':screens,'console_errors':errors,'external_requests':external,'passed':sum(x['passed'] for x in results),'failed':sum(not x['passed'] for x in results)};name='extended-browser-results.json' if '--interactions' in sys.argv else 'layouts-'+'-'.join(map(str,widths))+'.json';(out/name).write_text(json.dumps(report,indent=2));browser.close()
print(f"{report['passed']}/{len(results)} passed; direct file URL pending={bool(skips)}");raise SystemExit(bool(report['failed']))
