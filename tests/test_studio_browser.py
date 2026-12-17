"""Studio browser workflow and mathematical agreement. Development-only Playwright."""
import json, pathlib, shutil, sys, subprocess, tempfile, math, os
from playwright.sync_api import sync_playwright
root=pathlib.Path(__file__).resolve().parents[1]
out=pathlib.Path(sys.argv[1]) if len(sys.argv)>1 else root/'evidence/studio-browser';out.mkdir(parents=True,exist_ok=True)
tool=pathlib.Path(sys.argv[2]) if len(sys.argv)>2 else None
results=[]; errors=[]; requests=[]; screenshots=[]
def check(name,ok):
    results.append({'name':name,'passed':bool(ok)});print(('PASS ' if ok else 'FAIL ')+name,flush=True)
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path=shutil.which('chromium') or None,headless=True,args=['--no-sandbox'])
    ctx=browser.new_context(offline=True,viewport={'width':1440,'height':940},reduced_motion='reduce',accept_downloads=True)
    page=ctx.new_page();page.set_default_timeout(6000)
    def listen(page):
        page.on('pageerror',lambda e:errors.append(str(e)))
        page.on('console',lambda m:errors.append(m.text) if m.type=='error' else None)
        page.on('request',lambda r:requests.append(r.url) if r.url.startswith(('http:','https:')) else None)
    listen(page);delivery='file URL'
    try:page.goto((root/'dashboard/index.html').as_uri(),timeout=10000)
    except Exception as e:
        if 'ERR_BLOCKED_BY_ADMINISTRATOR' not in str(e):raise
        delivery='in-memory exact standalone HTML; file navigation blocked by managed browser';page.close();page=ctx.new_page();listen(page);page.set_default_timeout(6000);page.set_content((root/'dashboard/index.html').read_text(encoding='utf-8'))
    def click(name):page.get_by_role('button',name=name,exact=True).click()
    def nav(key):
        page.evaluate('(k)=>location.hash=k',key);page.wait_for_timeout(80)
    def fill(name,val):page.get_by_label(name,exact=True).fill(str(val))
    def view():return page.locator('#view').inner_text()
    def shot(name):
        if os.environ.get('WW_NO_SCREENSHOTS'):return
        f=out/(name+'.png');page.screenshot(path=str(f),full_page=True);screenshots.append(f.name)
    try:
        check('consumer onboarding', 'Build my home' in view() and 'Explore demonstration home' in view());shot('1440-initial-onboarding')
        click('Build my home');page.wait_for_timeout(150);check('empty home profile','0 records' in view());click('Add custom appliance');fill('Appliance name','Test fan');fill('Category name','Cooling');fill('Rated power (W)','100');fill('Quantity','2');fill('Effective hours/day','3');fill('Room (optional)','Living room');click('Save appliance');check('custom add and calculated energy','Test fan' in view() and '18.00 kWh' in view())
        page.get_by_role('button',name='Ceiling fan Cooling · 75 W Customize +').click();fill('Appliance name','Ceiling fan');click('Save appliance');check('catalogue customization','2 records' in view())
        page.get_by_role('button',name='Duplicate',exact=True).first.click();click('Save appliance');check('duplicate','3 records' in view());page.get_by_role('button',name='Remove',exact=True).first.click();check('remove','2 records' in view());click('Undo last change');check('undo','3 records' in view())
        row=page.get_by_role('row').filter(has_text='Test fan').filter(has_not_text='copy').first;row.get_by_role('button',name='Edit',exact=True).click();fill('Effective hours/day','-1e-999');click('Save appliance');check('invalid underflow stays uncommitted','Not saved' in view());fill('Effective hours/day','3');page.get_by_text('User-reported observation',exact=True).click();fill('User-reported observation kWh','42');fill('User-reported observation days','30');fill('User-reported observation quantity','2');fill('User-reported observation hours/day','3');fill('User-reported observation source','Synthetic test fixture');click('Save appliance');nav('health');check('comparable anomaly','Significant anomaly' in view() and '133.33%' in view());check('missing observation unavailable','Unavailable' in view());shot('1440-light-health')
        nav('appliances');with_download=page.expect_download();
        with with_download as download:click('Export household JSON')
        f=out/'browser-export.json';download.value.save_as(f);profile=json.loads(f.read_text());check('export version and strings',profile['schema']=='wattwise-household-1' and isinstance(profile['appliances'][0]['hours'],str));nav('reports');page.get_by_label('Import household profile').set_input_files(str(f));page.wait_for_timeout(300);check('profile roundtrip','3 records' in view());bad=dict(profile);bad['appliances']=profile['appliances']+[profile['appliances'][0]];page.get_by_label('Import household profile').set_input_files({'name':'bad.json','mimeType':'application/json','buffer':json.dumps(bad).encode()});page.wait_for_timeout(150);check('duplicate import rejected','Import rejected' in view() and '3 records' in view())
        nav('appliances');
        with page.expect_download() as transfer_download:click('Export C++ transfer CSV')
        csvpath=out/'browser-transfer.csv';transfer_download.value.save_as(csvpath)
        if tool:
            with tempfile.TemporaryDirectory(prefix='Studio transfer ') as d:
                dest=pathlib.Path(d)/'Fresh dataset';proc=subprocess.run([str(tool),'import',str(csvpath),str(dest),'--create-new'],capture_output=True,text=True);check('actual C++ transfer created fresh dataset',proc.returncode==0 and (dest/'metadata.csv').is_file() and 'Test fan' in (dest/'appliances.csv').read_text());again=subprocess.run([str(tool),'import',str(csvpath),str(dest),'--create-new'],capture_output=True,text=True);check('C++ rejects overwrite',again.returncode!=0)
        nav('scenario');check('scenario works with personal home','Energy saved' in view());click('Optimization preset');click('Save custom preset');click('Reset all');click('Apply custom preset');click('Save comparison');check('save personal scenario','Scenario 1' in view());click('Undo scenario edit');check('scenario undo available','Energy saved' in view());nav('advanced');check('advanced navigation','Forecast Lab' in view() and 'Tariff Explorer' in view());click('Open Tariff Explorer');check('tariff preserved','Tariff Explorer' in view());
        for a,b in [(18,18.5),(36,42),(60,85),(12,12),(20,10),(100,110),(100,125),(20,0)]:
            got=page.evaluate('([a,b])=>WWStudio.compare(a,b)',[a,b]);expected=(b-a)/a*100;check('JS reference '+str((a,b)),math.isclose(got['deviation'],expected,rel_tol=1e-12,abs_tol=1e-12));
            if tool:
                run=subprocess.run([str(tool),'compare',str(a),str(b)],capture_output=True,text=True,check=True);cpp=float(run.stdout.split('Deviation percent: ')[1].splitlines()[0]);check('C++/JS comparison '+str((a,b)),math.isclose(cpp,got['deviation'],rel_tol=1e-12,abs_tol=1e-12))
        check('zero expected unavailable',page.evaluate('WWStudio.compare(0,5).deviation===null'));check('JS percentage overflow rejected',page.evaluate('()=>{try{WWStudio.compare(1e-310,1);return false}catch{return true}}'));check('maximum profile capacity',page.evaluate('()=>{const a=Array.from({length:1000},(_,i)=>({id:i+1,name:"Device",category:"Other",power:1,quantity:1,hours:1}));return WWStudio.validate({id:"a".repeat(32),classification:"synthetic",highWater:1000,appliances:a,tariff:{mode:"none"}}).appliances.length===1000}'))
        nav('reports');reportdir=root/'demos/verified-reports/Analysis report';files=[str(x) for x in sorted(reportdir.glob('*.csv'))];page.get_by_label('Import C++ CSV reports').set_input_files(files);page.wait_for_selector('tbody tr');click('Use consistent analysis in simulation');page.wait_for_timeout(100);check('current genuine C++ report activation','142.95' in view() and '757.70' in view());nav('scenario');fill('Fans revised hours','25');page.get_by_label('Fans revised hours').press('Tab');check('current invalid scenario restored',page.get_by_label('Fans revised hours').input_value()=='8');nav('tariff');# check structural boundary through core and UI in frozen tests; current event path uses same app functions
        check('current slab limit core rejection',page.evaluate('()=>{try{WW.billing({mode:"progressive",fixed:0,slabs:Array.from({length:65},(_,i)=>({upper:i===64?null:i+1,rate:1}))},1);return false}catch{return true}}'))
        # restore personal workspace via dataset picker; profiles remain browser-local
        page.locator('#fixture').select_option('personal');nav('appliances');check('personal profile survives imported analysis','3 records' in view());
        for width in (320,390,768,1024,1440):
            page.set_viewport_size({'width':width,'height':900})
            for theme in ('light','dark'):
                nav('settings');page.get_by_label('Theme',exact=True).select_option(theme)
                for key in ('overview','appliances','health','scenario','advanced','analytics','reports','tariff','history','forecast','architecture','settings'):
                    nav(key);check(f'layout {width} {theme} {key}',page.evaluate('document.documentElement.scrollWidth<=innerWidth'));shot(f'{width}-{theme}-{key}')
                nav('appliances');click('Add custom appliance');check(f'editor layout {width} {theme}',page.evaluate('document.documentElement.scrollWidth<=innerWidth'));shot(f'{width}-{theme}-editor');click('Cancel')
        check('no external requests',not requests);check('no page or console errors',not errors)
    except Exception as e:
        check('browser test completed',False);print(repr(e));shot('failure')
    finally:
        (out/'browser-results.json').write_text(json.dumps({'delivery':delivery,'version':browser.version,'results':results,'errors':errors,'requests':requests,'screenshots':screenshots,'passed':sum(x['passed'] for x in results),'failed':sum(not x['passed'] for x in results)},indent=2));browser.close()
print(f"{sum(x['passed'] for x in results)}/{len(results)} passed");raise SystemExit(any(not x['passed'] for x in results))
