"""WW-D008–D010 real Chromium regression; no production dependencies."""
from pathlib import Path
import csv, io, json, shutil, hashlib
from playwright.sync_api import sync_playwright
root=Path(__file__).resolve().parents[1]
out=root/'evidence/visual-rc2';out.mkdir(parents=True,exist_ok=True)
reports=root/'demos/verified-reports/Analysis report'
original={p.name:p.read_bytes() for p in reports.glob('*.csv')}
def patch_meta(**kw):
    text=io.StringIO(original['report_metadata.csv'].decode()); reader=csv.DictReader(text); row=next(reader);row.update(kw)
    buffer=io.StringIO(newline='');w=csv.DictWriter(buffer,fieldnames=reader.fieldnames);w.writeheader();w.writerow(row);return buffer.getvalue().encode()
flat_header=b'mode,fixed_charge_inr,flat_rate_inr_per_kwh,slab_index,cumulative_upper_kwh,slab_rate_inr_per_kwh\n'
results=[];errors=[];requests=[]
def check(name,ok):
    results.append({'name':name,'passed':bool(ok)});print(('PASS ' if ok else 'FAIL ')+name,flush=True)
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path=shutil.which('chromium') or None,headless=True,args=['--no-sandbox']);ctx=browser.new_context(offline=True,viewport={'width':1440,'height':940},reduced_motion='reduce');page=ctx.new_page();page.set_default_timeout(7000)
    def observe(pg):
        pg.on('pageerror',lambda e:errors.append(str(e)));pg.on('console',lambda e:errors.append(e.text) if e.type=='error' else None);pg.on('request',lambda r:requests.append(r.url) if r.url.startswith(('http:','https:')) else None)
    observe(page);delivery='file URL'
    try:page.goto((root/'dashboard/index.html').as_uri(),timeout=7000)
    except Exception as e:
        if 'ERR_BLOCKED_BY_ADMINISTRATOR' not in str(e):raise
        delivery='exact standalone HTML in memory; file URL blocked by managed policy';page.close();page=ctx.new_page();observe(page);page.set_default_timeout(7000);page.set_content((root/'dashboard/index.html').read_text())
    def nav(key):
        page.evaluate('(k)=>location.hash=k',key);page.wait_for_function('(k)=>document.querySelector("nav a[aria-current=page]").getAttribute("href")==="#"+k',arg=key)
    def text():return page.locator('#view').inner_text()
    def activation_case(name,meta,snapshot,expected,extra=None):
        bundle=dict(original);bundle['report_metadata.csv']=meta
        if snapshot is None:bundle.pop('tariff.csv',None)
        else:bundle['tariff.csv']=snapshot
        if extra:bundle.update(extra)
        js={k:v.decode() for k,v in bundle.items()}
        result=page.evaluate('''b=>{try{const reports=Object.entries(b).map(([n,t])=>WWReports.validate(n,t));const d=WWReports.analysisDataset({reports});return {ok:true,mode:d.tariff.mode,provenance:d.tariffProvenance,cost:WW.billing(d.tariff,WW.analyze(d.appliances,d.days).total).total}}catch(e){return {ok:false,error:e.message}}}''',js)
        check(name,result['ok']==expected)
        return result
    flat=patch_meta(tariff_mode='flat',fixed_charge_inr='100',flat_rate_inr_per_kwh='7',total_cost_inr='1100.65')
    prog=original['report_metadata.csv'];snap=original['tariff.csv'];flat_snap=flat_header+b'flat,100,7,,,\n'
    activation_case('D008 flat metadata contradicts progressive snapshot',flat,snap,False)
    activation_case('D008 progressive metadata contradicts flat snapshot',prog,flat_snap,False)
    activation_case('D008 progressive fixed charge mismatch',patch_meta(fixed_charge_inr='101'),snap,False)
    activation_case('D008 progressive with forbidden flat rate',patch_meta(flat_rate_inr_per_kwh='7'),snap,False)
    activation_case('D008 flat rate mismatch',flat,flat_header+b'flat,100,8,,,\n',False)
    activation_case('D008 flat fixed mismatch',flat,flat_header+b'flat,101,7,,,\n',False)
    activation_case('D008 progressive missing snapshot',prog,None,False)
    activation_case('D008 changed slab rate contradicts total',prog,snap.replace(b',200,6',b',200,7'),False)
    activation_case('D008 incorrect total bill',patch_meta(total_cost_inr='1'),snap,False)
    absent=patch_meta(tariff_mode='unconfigured',fixed_charge_inr='',flat_rate_inr_per_kwh='',total_cost_inr='')
    unapplied=patch_meta(tariff_mode='',fixed_charge_inr='',flat_rate_inr_per_kwh='',total_cost_inr='')
    activation_case('D008 unconfigured rejects snapshot',absent,snap,False)
    activation_case('D008 not applied rejects snapshot',unapplied,snap,False)
    activation_case('D008 unconfigured rejects supplied fixed charge',patch_meta(tariff_mode='unconfigured',fixed_charge_inr='0',flat_rate_inr_per_kwh='',total_cost_inr=''),None,False)
    activation_case('D008 unconfigured rejects supplied numeric zero bill',patch_meta(tariff_mode='unconfigured',fixed_charge_inr='',flat_rate_inr_per_kwh='',total_cost_inr='0'),None,False)
    r=activation_case('D008 genuine progressive report',prog,snap,True);check('D008 genuine progressive cost',abs(r['cost']-757.7)<1e-9)
    r=activation_case('D008 genuine flat report without snapshot',flat,None,True);check('D008 flat cost',abs(r['cost']-1100.65)<1e-9)
    activation_case('D008 consistent optional flat snapshot',flat,flat_snap,True)
    zero=patch_meta(tariff_mode='flat',fixed_charge_inr='0',flat_rate_inr_per_kwh='0',total_cost_inr='0');r=activation_case('D008 valid configured zero charge',zero,None,True);check('D008 zero distinct from absent',r['cost']==0 and r['mode']=='flat')
    r=activation_case('D008 valid unconfigured report',absent,None,True);q=activation_case('D008 valid not-applied report',unapplied,None,True);check('D008 no-bill provenance preserved',r['provenance']=='unconfigured' and q['provenance']=='not applied' and q['cost'] is None)
    # Actual browser rejection preserves previously edited fixture, tariff and scenarios.
    nav('scenario');page.get_by_role('button',name='Optimization preset').click();page.get_by_role('button',name='Save comparison').click();nav('reports');bundle=dict(original);bundle['report_metadata.csv']=flat
    page.get_by_label('Import C++ CSV reports').set_input_files([{'name':n,'mimeType':'text/csv','buffer':b} for n,b in bundle.items()]);page.wait_for_selector('tbody tr');page.get_by_role('button',name='Use consistent analysis in simulation').click();check('D008 UI rejects contradiction','mismatch' in text().lower() and page.locator('#fixture').input_value()=='comprehensive');nav('scenario');check('D008 previous simulation and comparison preserved','Scenario 1' in text() and page.get_by_label('Fans revised hours').input_value()=='6' and '259.90' in text());check('D008 original report files unchanged',all((reports/n).read_bytes()==b for n,b in original.items()))
    # Numerical edge cases; positive overflow is impossible for valid nonnegative revised energy.
    math=page.evaluate('''()=>{const a=h=>[{id:1,name:'Tiny',category:'Test',power:1,quantity:1,hours:h}],s=(h,v)=>WW.scenario(a(h),30,{mode:'none'},{1:v}),reject=(h,v)=>{try{s(h,v);return false}catch(e){return /overflow|nonfinite/.test(e.message)}},close=(x,y)=>Math.abs(x-y)<1e-8;return {extreme:reject(1e-310,24),subnormal:s(1e-310,0).base.total>0,positiveBound:s(1e-310,0).reduction===100,zero:s(0,24).reduction===null,negative:close(s(2,4).reduction,-100),same:s(2,2).reduction===0,near:Number.isFinite(s(1e-304,24).reduction)}}''')
    # Projection test separately uses an overflowing finite factor and larger energy.
    [check('D009 '+k,v) for k,v in math.items()]
    check('D009 overflowing projection rejected',page.evaluate('''()=>{try{const s=WW.scenario(WW_FIXTURES.comprehensive.appliances,30,WW_FIXTURES.comprehensive.tariff,{});WW.projection(s,30,true,Number.MAX_VALUE);return false}catch{return true}}'''))
    # D010: uncommitted edit cannot save; commit restores accepted value with feedback.
    f=page.get_by_label('Fans revised hours');f.fill('25');check('D010 dirty hours disables save',page.get_by_role('button',name='Save comparison').is_disabled());f.press('Tab');check('D010 invalid hours restored',f.input_value()=='6' and 'Edit rejected' in text());check('D010 commit restores save availability',page.get_by_role('button',name='Save comparison').is_enabled());f.fill('7');f.press('Tab');check('D010 corrected hours accepted',f.input_value()=='7' and '36.75' in text());page.get_by_role('button',name='Save comparison').click();check('D010 saved corrected comparison','Scenario 2' in text());f=page.get_by_label('Fans revised hours');f.fill('');f.press('Tab');check('D010 empty hours restored',f.input_value()=='7');page.get_by_role('button',name='Reset all').click();check('D010 reset valid',page.get_by_label('Fans revised hours').input_value()=='8')
    page.get_by_text('Advanced projection assumptions',exact=True).click();factor=page.get_by_label('Emission factor kg CO₂e/kWh (blank = N/A)');factor.fill('0.5');factor.press('Tab');factor.fill('-1');check('D010 pending projection disables save',page.get_by_role('button',name='Save comparison').is_disabled());factor.press('Tab');check('D010 invalid factor restored',factor.input_value()=='0.5' and 'Edit rejected' in text());factor.fill('1e308');factor.press('Tab');check('D010 overflowing factor restored',factor.input_value()=='0.5')
    nav('tariff');page.get_by_label('Model',exact=True).select_option('flat');rate=page.get_by_label('Rate INR/kWh');rate.fill('-1');rate.press('Tab');check('D010 invalid tariff rate restored',rate.input_value()=='7' and 'Edit rejected' in text());fixed=page.get_by_label('Fixed charge INR');fixed.fill('-3');fixed.press('Tab');check('D010 invalid fixed charge restored',fixed.input_value()=='100');energy=page.get_by_label('Consumption kWh',exact=True);prev=energy.input_value();energy.fill('-3');energy.press('Tab');check('D010 invalid consumption restored',energy.input_value()==prev)
    nav('forecast');w=page.get_by_label('Moving-average window');old=w.input_value();w.fill('0');w.press('Tab');check('D010 invalid forecast window restored',w.input_value()==old and 'Edit rejected' in text());d=page.get_by_label('Confirmed as-of date');old=d.input_value();d.fill('');d.press('Tab');check('D010 empty confirmed date restored',d.input_value()==old)
    nav('history');start=page.get_by_label('Start period');start.fill('2026-13');start.press('Tab');check('D010 invalid range restored',start.input_value()=='' and 'Edit rejected' in text())
    # Actual D009 imported tiny household. No invalid result reaches UI, no stale change stored.
    nav('reports');tiny_meta=patch_meta(tariff_mode='unconfigured',fixed_charge_inr='',flat_rate_inr_per_kwh='',total_cost_inr='',total_kwh='3e-312');ident=next(csv.DictReader(io.StringIO(tiny_meta.decode())))['dataset_id'];header=original['appliance_summary.csv'].splitlines()[0];tiny=header+b'\n'+f'{ident},synthetic,1,Tiny,Test,1,1,1e-310,1e-313,3e-312,100\n'.encode()
    page.get_by_label('Import C++ CSV reports').set_input_files([{'name':n,'mimeType':'text/csv','buffer':b} for n,b in {'report_metadata.csv':tiny_meta,'appliance_summary.csv':tiny}.items()]);page.wait_for_selector('tbody tr');page.get_by_role('button',name='Use consistent analysis in simulation').click();nav('scenario');n=page.get_by_label('Tiny revised hours');old=n.input_value();n.fill('24');n.press('Tab');check('D009 actual UI rejects overflow and restores value',n.input_value()==old and 'overflow' in text().lower());check('D009 no nonfinite visible result','Infinity%' not in text() and 'NaN' not in text());page.get_by_role('button',name='Save comparison').click();check('D009 saved comparison has accepted baseline only','Scenario 1' in text() and '0.00 kWh saved' in text());check('D009 no scenario export exists for rejected draft',not page.get_by_role('button',name='Download scenario').count())
    check('no external requests',not requests);check('no console/page errors',not errors)
    data={'browser':browser.version,'delivery':delivery,'results':results,'passed':sum(x['passed'] for x in results),'failed':sum(not x['passed'] for x in results),'errors':errors,'external_requests':requests};(out/'corrective-browser.json').write_text(json.dumps(data,indent=2));browser.close()
print(f"{data['passed']}/{len(results)} passed");raise SystemExit(bool(data['failed']))
