"""RC4 visualization-only regressions against actual standalone Chromium document."""
import json, pathlib, shutil, sys, math
from decimal import Decimal as D
from playwright.sync_api import sync_playwright
root=pathlib.Path(__file__).resolve().parents[1]
out=pathlib.Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
results=[];errors=[];requests=[];shots=[]
def check(name,ok):
    results.append({'name':name,'passed':bool(ok)});print(('PASS ' if ok else 'FAIL ')+name,flush=True)
def close(a,b):return math.isclose(float(a),float(b),rel_tol=1e-12,abs_tol=1e-10)
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path=shutil.which('chromium') or None,headless=True,args=['--no-sandbox'])
    ctx=browser.new_context(offline=True,viewport={'width':1440,'height':940},reduced_motion='reduce')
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
        delivery='exact standalone HTML in memory; managed file navigation blocked';page.close();page=new();page.set_content((root/'dashboard/index.html').read_text())
    def nav(k):page.evaluate('(k)=>location.hash=k',k);page.wait_for_timeout(100)
    def click(n):page.get_by_role('button',name=n,exact=True).click()
    def fill(n,v):page.get_by_label(n,exact=True).fill(str(v))
    def chart(label):return page.get_by_role('group',name=label,exact=True)
    def value_rows(c):
        return c.locator('.barrow').evaluate_all("(els)=>els.map(e=>({name:e.querySelector('button').textContent,value:Number(e.querySelector('.signed-track').title.split('unrounded: ')[1].split(')')[0]),left:parseFloat(e.querySelector('.signed-fill').style.left),width:parseFloat(e.querySelector('.signed-fill').style.width)}))")
    def shot(name,selector=None):
        if selector:page.locator(selector).first.scroll_into_view_if_needed()
        else:page.evaluate('window.scrollTo(0,0)')
        page.screenshot(path=str(out/(name+'.png')),animations='disabled');shots.append(name+'.png')
    try:
        click('Explore demonstration home')
        nav('scenario');c=chart('Individual appliance energy savings')
        check('zero scenario shows five zero contributions',len(value_rows(c))==5 and all(x['value']==0 and x['width']==0 for x in value_rows(c)))
        click('Optimization preset');c=chart('Individual appliance energy savings')
        rows={x['name']:x for x in value_rows(c)}
        fan=D(75)*D(3)*D(2)*D(30)/D(1000); heater=D(2000)*D('0.5')*D(30)/D(1000)
        check('fan contribution independent Decimal 13.5',close(rows['Fans']['value'],fan))
        check('heater contribution independent Decimal 30',close(rows['Water heater']['value'],heater))
        check('positive contributions sum to 43.5',close(sum(x['value'] for x in rows.values()),fan+heater))
        check('common scale positive widths',close(rows['Fans']['width'],fan/heater*50) and close(rows['Water heater']['width'],50))
        check('baseline and revised pair unchanged','142.95 kWh' in page.locator('#view').inner_text() and '99.45 kWh' in page.locator('#view').inner_text() and '₹497.80' in page.locator('#view').inner_text())
        c.get_by_role('button',name='Fans',exact=True).focus()
        check('keyboard contribution detail', '13.5' in c.locator('.pill').inner_text())
        fill('Fans revised hours',10);page.get_by_label('Fans revised hours').press('Tab')
        rows={x['name']:x for x in value_rows(c)}
        check('increased fan use plots negative left',close(rows['Fans']['value'],-fan) and rows['Fans']['left']<50 and close(rows['Fans']['left']+rows['Fans']['width'],50))
        snapshot=value_rows(c);fill('Fans revised hours',25);page.get_by_label('Fans revised hours').press('Tab')
        check('invalid scenario draft does not change graph',snapshot==value_rows(c))
        page.get_by_label('Analysis period').select_option('15')
        check('period selection updates signed values',close(next(x['value'] for x in value_rows(c) if x['name']=='Fans'),-fan/2))
        page.get_by_label('Analysis period').select_option('30');click('Optimization preset')
        shot('1440-light-savings-contributions','.signed-chart')
        nav('health')
        check('missing observations show unavailable graph',page.get_by_text('No comparable values available for this chart.',exact=True).is_visible() and chart('Consumption deviation from expected').count()==0)
        nav('reports');page.get_by_label('Import household profile').set_input_files(str(root/'demos/studio-screening.json'));page.wait_for_selector('.library-item')
        nav('health');c=chart('Consumption deviation from expected')
        rows={x['name']:x for x in value_rows(c)}
        check('only comparable synthetic observations plotted',set(rows)=={'Water heater','Fans','LED bulbs'})
        check('heater anomaly independent Decimal',close(rows['Water heater']['value'],(D(85)-D(60))/D(60)*100))
        check('fans deviation independent Decimal',close(rows['Fans']['value'],(D(63)-D(54))/D(54)*100))
        check('LED deviation independent Decimal',close(rows['LED bulbs']['value'],(D('7.4')-D('7.2'))/D('7.2')*100))
        check('semantic warning colors attached',c.locator('.signed-fill.significant').count()==1 and c.locator('.signed-fill.elevated').count()==1)
        page.get_by_label('Screening status').select_option('Elevated')
        check('screening filter updates chart',len(value_rows(c))==1 and value_rows(c)[0]['name']=='Fans')
        page.get_by_label('Screening status').select_option('all')
        shot('1440-light-anomaly-deviations','.signed-chart')
        page.get_by_label('Analysis period').select_option('15')
        check('incompatible period hides observations',chart('Consumption deviation from expected').count()==0)
        page.get_by_label('Analysis period').select_option('30')
        nav('forecast');fill('Moving-average window',2);page.get_by_label('Moving-average window').press('Tab')
        check('forecast 165 from last two records','165.00 kWh' in page.locator('#view').inner_text())
        mark=page.locator('.backtest-point').first
        check('actual backtested marker exists',mark.count()==1)
        mark.focus()
        check('keyboard backtest exact actual predicted error','135' in mark.get_attribute('aria-label') and '180' in mark.get_attribute('aria-label') and '45' in mark.get_attribute('aria-label'))
        error_section=page.get_by_role('heading',name='Forecast absolute errors · latest 12 evaluated periods').locator('..')
        check('absolute error graph independent Decimal',error_section.locator('.barrow output').inner_text()=='45.00 kWh' and abs(D(180)-(D(120)+D(150))/2)==D(45))
        shot('1440-light-forecast-errors', '.backtest-point')
        fill('Moving-average window',1);page.get_by_label('Moving-average window').press('Tab')
        check('window changes error series',error_section.locator('.barrow output').all_inner_texts()==['30.00 kWh','30.00 kWh'])
        fill('Moving-average window',3);page.get_by_label('Moving-average window').press('Tab')
        check('insufficient backtest no invented errors',error_section.count()==0)
        nav('tariff')
        curve=page.locator('.tariff-curve')
        def points():
            return curve.locator('circle').evaluate_all("(els)=>els.map(e=>({label:e.getAttribute('aria-label'),x:Number(e.getAttribute('cx')),y:Number(e.getAttribute('cy'))}))")
        pts=points()
        def at(v):return next(x for x in pts if float(x['label'].split(' kWh')[0])==v)
        check('tariff curve includes exact slab boundary 100',close(at(100)['label'].split('INR ')[1],500))
        check('tariff curve includes exact slab boundary 200',close(at(200)['label'].split('INR ')[1],1100))
        check('fixed charge at zero',close(at(0)['label'].split('INR ')[1],100))
        check('numeric x spacing proportional to actual energy',close(at(200)['x']-at(100)['x'],at(100)['x']-at(0)['x']))
        check('exact selected consumption included',close(at(142.95)['label'].split('INR ')[1],D(100)+D(100)*4+D('42.95')*6))
        curve.get_by_role('button',name='100 kWh · INR 500',exact=True).focus()
        check('tariff point accessible keyboard exact value',page.get_by_text('100 kWh · INR 500',exact=True).count()>=1)
        page.get_by_label('Model',exact=True).select_option('flat');pts=points()
        check('flat tariff curve uses accepted rate',close(at(100)['label'].split('INR ')[1],800) if any(x['label'].startswith('100 kWh') for x in pts) else all(close(float(x['label'].split('INR ')[1]),100+7*float(x['label'].split(' kWh')[0])) for x in pts))
        page.get_by_label('Model',exact=True).select_option('zero');pts=points()
        check('configured zero-charge curve numeric zero',all(float(x['label'].split('INR ')[1])==0 for x in pts))
        page.get_by_label('Model',exact=True).select_option('none')
        check('absent tariff no fabricated zero curve',curve.count()==0 and page.get_by_text('Configure a tariff to see the curve.',exact=True).is_visible())
        click('Restore fixture tariff')
        shot('1440-light-tariff-curve','.tariff-curve')
        # Plot-only domain overflow must not conceal an otherwise valid selected bill.
        page.get_by_label('Model',exact=True).select_option('flat')
        fill('Consumption kWh',0);page.get_by_label('Consumption kWh').press('Tab')
        # accepted household cost constrains rate; choose a finite rate whose cost at 300 overflows
        fill('Rate INR/kWh','1e306');page.get_by_label('Rate INR/kWh').press('Tab')
        check('chart range overflow does not hide valid selected bill','Curve unavailable over the plotted range' in page.locator('#view').inner_text() and '₹100.00' in page.locator('#view').inner_text())
        click('Restore fixture tariff')
        # Responsive evidence: signed charts, forecasting, tariff in both themes with real data.
        for width in (320,390,768,1024,1440):
            page.set_viewport_size({'width':width,'height':940})
            for theme in ('light','dark'):
                nav('settings');page.get_by_label('Theme',exact=True).select_option(theme)
                for route,selector in [('health','.signed-chart'),('scenario','.signed-chart'),('forecast','.chart'),('tariff','.tariff-curve')]:
                    nav(route)
                    if route=='scenario':click('Optimization preset')
                    if route=='forecast':fill('Moving-average window',2);page.get_by_label('Moving-average window').press('Tab')
                    check(f'{width} {theme} {route} layout',page.evaluate('document.documentElement.scrollWidth<=innerWidth'))
                    check(f'{width} {theme} {route} chart visible',page.locator(selector).first.is_visible())
                    shot(f'{width}-{theme}-{route}',selector)
        check('no external HTTP(S) requests',not requests)
        check('no uncaught browser errors',not errors)
    except Exception as e:
        check('visualization run completed',False);print(repr(e),flush=True);shot('failure')
    finally:
        (out/'visualization-results.json').write_text(json.dumps({'browser':browser.version,'delivery':delivery,'results':results,'passed':sum(x['passed'] for x in results),'failed':sum(not x['passed'] for x in results),'errors':errors,'requests':requests,'screenshots':shots},indent=2));browser.close()
print(f'{sum(x["passed"] for x in results)}/{len(results)} passed');raise SystemExit(any(not x['passed'] for x in results))
