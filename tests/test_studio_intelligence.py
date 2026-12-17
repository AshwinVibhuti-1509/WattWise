"""Studio RC3 estimation and household intelligence. Development-only Playwright."""
import pathlib, sys, shutil, json, math, subprocess
from decimal import Decimal
from playwright.sync_api import sync_playwright
root=pathlib.Path(__file__).resolve().parents[1]
out=pathlib.Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
tool=pathlib.Path(sys.argv[2])
results=[];errors=[];requests=[];shots=[]
def check(name,ok):
    results.append({'name':name,'passed':bool(ok)});print(('PASS ' if ok else 'FAIL ')+name,flush=True)
def close(a,b):return math.isclose(float(a),float(b),rel_tol=1e-12,abs_tol=1e-10)
def cli(*args):
    return dict(x.split(': ',1) for x in subprocess.check_output([str(tool),*map(str,args)],text=True).splitlines() if ': ' in x)
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path=shutil.which('chromium') or None,headless=True,args=['--no-sandbox'])
    ctx=browser.new_context(offline=True,viewport={'width':1440,'height':940},reduced_motion='reduce',accept_downloads=True)
    def new():
        page=ctx.new_page();page.set_default_timeout(6500)
        page.on('pageerror',lambda e:errors.append(str(e)))
        page.on('console',lambda m:errors.append(m.text) if m.type=='error' else None)
        page.on('request',lambda r:requests.append(r.url) if r.url.startswith(('http:','https:')) else None)
        return page
    page=new();delivery='file URL'
    try:page.goto((root/'dashboard/index.html').as_uri(),timeout=10000)
    except Exception as e:
        if 'ERR_BLOCKED_BY_ADMINISTRATOR' not in str(e):raise
        delivery='exact standalone HTML in memory; managed file navigation blocked';page.close();page=new();page.set_content((root/'dashboard/index.html').read_text(encoding='utf-8'))
    def nav(k):page.evaluate('(k)=>location.hash=k',k);page.wait_for_timeout(100)
    def click(n):page.get_by_role('button',name=n,exact=True).click()
    def fill(n,v):page.get_by_label(n,exact=True).fill(str(v))
    def view():return page.locator('#view').inner_text()
    def shot(n):
        page.screenshot(path=str(out/(n+'.png')),full_page=True,animations='disabled');shots.append(n+'.png')
    try:
        click('Build my home')
        page.get_by_role('button',name='Ceiling fan Cooling · 75 W Customize +').click()
        check('Quick Estimate default',page.get_by_label('Input mode').input_value()=='Quick Estimate')
        check('catalogue effective hours default',page.get_by_label('Effective hours/day').input_value()=='8')
        fill('Quantity',2)
        check('30-day automatic estimate','36.00 kWh' in page.locator('.editor-panel').inner_text())
        check('annual projection','438.00 kWh' in page.locator('.editor-panel').inner_text())
        check('observation optional and collapsed',not page.locator('.editor-panel details').nth(1).evaluate('(e)=>e.open'))
        page.get_by_label('Input mode').select_option('Measured Consumption')
        check('measured mode opens optional evidence',page.get_by_label('User-reported observation kWh').is_visible())
        page.get_by_label('Input mode').select_option('Appliance Specifications')
        check('specifications mode opens documented reference',page.get_by_label('Documented reference kWh').is_visible())
        page.get_by_label('Input mode').select_option('Quick Estimate')
        check('quick mode closes optional evidence',not page.get_by_label('User-reported observation kWh').is_visible())
        fill('Effective hours/day','-1e-999');click('Save appliance')
        check('negative underflow rejected before commit','Not saved' in view())
        fill('Effective hours/day','8');click('Save appliance')
        check('valid appliance saved','1 records' in view())
        page.get_by_role('button',name='Refrigerator Kitchen · 150 W Customize +').click()
        check('variable-load documentation','variable load' in page.locator('.editor-panel').inner_text() and 'not necessarily elapsed runtime' in page.locator('.editor-panel').inner_text())
        check('variable load avoids 24h maximum assumption',page.get_by_label('Effective hours/day').input_value()=='8')
        shot('1440-light-variable-load-editor')
        click('Cancel')
        with page.expect_download() as d:click('Export household JSON')
        original=out/'before-profile.json';d.value.save_as(original)
        data=json.loads(original.read_text())
        check('no fabricated measurement',data['appliances'][0]['observation'] is None and data['appliances'][0]['reference'] is None)
        nav('health');check('three distinct experiences',all(x in view() for x in ['Efficiency Scorecard','Consumption Insights','Anomaly Screening']))
        check('no observation means anomaly unavailable','Unavailable' in view() and 'No comparable observations' in view())
        check('illustrative alternative suggested',page.get_by_label('Alternative effective power (W)').input_value()=='30')
        click('Calculate efficiency comparison');check('unconfirmed comparison rejected','Confirm comparable' in view())
        page.get_by_label('Comparable appliance service confirmed').check();click('Calculate efficiency comparison')
        check('mandatory 21.6 kWh savings and 60%','21.60 kWh' in view() and '60.00%' in view() and '14.40 kWh' in view())
        check('absent bill N/A','Potential household bill savings: N/A' in view())
        shot('1440-light-efficiency')
        fill('Alternative effective power (W)','-1e-999');click('Calculate efficiency comparison');check('invalid alternative rejected','Comparison unavailable:' in view())
        nav('appliances')
        with page.expect_download() as d:click('Export household JSON')
        after=out/'after-profile.json';d.value.save_as(after)
        check('efficiency leaves exact household JSON unchanged',original.read_bytes()==after.read_bytes())
        page.locator('#fixture').select_option('comprehensive');nav('health')
        page.get_by_text('Reconcile household electricity bill',exact=True).click()
        fill('Reported household consumption (kWh)',180)
        click('Reconcile bill');check('bill source required','Enter a bill source' in view())
        fill('Household bill source','Synthetic test bill')
        click('Reconcile bill');check('mandatory reconciliation 37.05 and 25.92%','37.05 kWh' in view() and '25.92%' in view() and '142.95 kWh' in view())
        check('aggregate not attributed to appliance','no individual appliance attribution' in view())
        shot('1440-light-reconciliation')
        fill('Billing period days',60);click('Reconcile bill');check('60 day period recalculated','285.90 kWh' in view() and '105.90 kWh' in view())
        fill('Reported household consumption (kWh)','-1e-999');click('Reconcile bill');check('negative bill underflow rejected','Reconciliation unavailable:' in view())
        # independent reference oracle and actual C++ companion parity
        for power,qty,hours,days in [(75,2,8,30),(30,2,8,30),(150,1,8,30),(1000000,1000,24,366),(65,1,5,365),(10,4,0,30)]:
            args=[power,qty,hours,days]
            js=page.evaluate('(a)=>WWStudio.estimate(...a)',args)
            expected=Decimal(str(power))*Decimal(qty)*Decimal(str(hours))*Decimal(days)/Decimal(1000)
            check('Decimal estimate '+str(args),close(js,expected))
            check('C++/JS estimate '+str(args),close(cli('estimate',*args)['Estimated kWh'],js))
        a={'power':75,'quantity':2,'hours':8}
        for total,mode,tariff_args,tariff in [(142.95,'none',[],{'mode':'none'}),(142.95,'flat',['7','100'],{'mode':'flat','rate':7,'fixed':100}),(110,'progressive',['100','100','4','200','6','unlimited','8'],{'mode':'progressive','fixed':100,'slabs':[{'upper':100,'rate':4},{'upper':200,'rate':6},{'upper':None,'rate':8}] }),(142.95,'flat',['0','0'],{'mode':'flat','rate':0,'fixed':0})]:
            j=page.evaluate('([a,total,t])=>WWStudio.efficiency(a,30,30,total,t,true)',[a,total,tariff])
            c=cli('efficiency',75,2,8,30,30,total,'--comparable',mode,*tariff_args)
            check('C++/JS efficiency '+str((mode,total,tariff_args)),close(j['saved'],c['Savings kWh']) and close(j['reduction'],c['Reduction percent']) and (c['Financial savings INR']=='N/A' if j['financial'] is None else close(j['financial'],c['Financial savings INR'])))
        for estimated,reported,days in [(142.95,180,30),(180,142.95,60),(0,180,30),(142.95,0,30)]:
            j=page.evaluate('(a)=>WWStudio.reconcile(...a)',[estimated,reported,days]);c=cli('reconcile',estimated,reported,days)
            expected=Decimal(str(reported))-Decimal(str(estimated))
            check('C++/JS reconciliation '+str((estimated,reported,days)),close(j['difference'],expected) and close(j['difference'],c['Difference kWh']) and (c['Deviation percent']=='N/A' if j['deviation'] is None else close(j['deviation'],c['Deviation percent'])))
        check('JS reconciliation overflow',page.evaluate('()=>{try{WWStudio.reconcile(1e-310,1,30);return false}catch{return true}}'))
        check('JS comparison incompatible service',page.evaluate('()=>{try{WWStudio.efficiency({power:75,quantity:2,hours:8},30,30,36,{mode:"none"},false);return false}catch{return true}}'))
        check('JS zero denominator unavailable',page.evaluate('WWStudio.efficiency({power:75,quantity:2,hours:0},30,30,0,{mode:"none"},true).reduction===null'))
        check('JS negative savings retained',page.evaluate('WWStudio.efficiency({power:75,quantity:2,hours:8},100,30,36,{mode:"none"},true).saved<0'))
        check('JS configured zero bill numeric',page.evaluate('WWStudio.efficiency({power:75,quantity:2,hours:8},30,30,36,{mode:"flat",rate:0,fixed:0},true).financial===0'))
        # Test the new page and its actual controls at each required width and theme.
        for width in (320,390,768,1024,1440):
            page.set_viewport_size({'width':width,'height':940})
            for theme in ('light','dark'):
                nav('settings');page.get_by_label('Theme',exact=True).select_option(theme);nav('health')
                check(f'health responsive {width} {theme}',page.evaluate('document.documentElement.scrollWidth<=innerWidth'))
                shot(f'{width}-{theme}-health')
        check('no browser console/page errors',not errors);check('no HTTP(S) requests',not requests)
    except Exception as e:
        check('browser test completed',False);print(repr(e),flush=True);shot('failure')
    finally:
        (out/'intelligence-results.json').write_text(json.dumps({'version':browser.version,'delivery':delivery,'passed':sum(x['passed'] for x in results),'failed':sum(not x['passed'] for x in results),'results':results,'errors':errors,'requests':requests,'screenshots':shots},indent=2));browser.close()
print(f'{sum(x["passed"] for x in results)}/{len(results)} passed');raise SystemExit(any(not x['passed'] for x in results))
