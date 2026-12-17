'use strict';
(()=>{
const MAX=2147483647, LIMIT=1000;
const text=(v,required=true)=>{if(typeof v!=='string')throw Error('Expected text');v=v.trim();if((required&&!v)||new TextEncoder().encode(v).length>100||/[\u0000-\u001f\u007f-\u009f\u2028\u2029\ud800-\udfff]/u.test(v))throw Error('Enter valid text (1–100 UTF-8 bytes)');return v};
const num=(v,min=0,max=Number.MAX_VALUE,int=false,ex=false)=>WW.number(v,min,max,int,ex);
function measurement(m){if(m===null||m===undefined)return null;return {energy:num(m.energy),days:num(m.days,1,31,true),quantity:num(m.quantity,1,1000,true),hours:num(m.hours,0,24),source:text(m.source)}}
function appliance(a){return {id:num(a.id,1,MAX,true),name:text(a.name),category:text(a.category),power:num(a.power,0,1e6,false,true),quantity:num(a.quantity,1,1000,true),hours:num(a.hours,0,24),room:text(a.room??'',false),model:text(a.model??'',false),reference:measurement(a.reference),observation:measurement(a.observation)}}
function compare(expected,observed,low=10,high=25){expected=num(expected);observed=num(observed);low=num(low);high=num(high,low,Number.MAX_VALUE,false,true);const difference=WW.finite(observed-expected);if(expected===0)return {difference,deviation:null,status:'Unavailable'};const deviation=WW.finite(difference/expected*100);return {difference,deviation,status:deviation< -low?'Below reference':deviation<=low?'Within range':deviation<=high?'Elevated':'Significant anomaly'}}
function health(a,days,low=10,high=25){num(days,1,31,true);num(low);num(high,low,Number.MAX_VALUE,false,true);const estimated=WW.energy(a,days);const compatible=m=>m&&m.days===days&&m.quantity===a.quantity&&m.hours===a.hours;const reference=compatible(a.reference)?a.reference.energy:null;const expected=a.reference?reference:estimated;const observed=compatible(a.observation)?a.observation.energy:null;let result={difference:null,deviation:null,status:'Unavailable'};if(expected!==null&&observed!==null)result=compare(expected,observed,low,high);return {estimated,expected,observed,reference,basis:a.reference?'Documented reference (user supplied)':'Rated-power estimate',...result}}
function identity(){const bytes=new Uint8Array(16);crypto.getRandomValues(bytes);return Array.from(bytes,v=>v.toString(16).padStart(2,'0')).join('')}
function validate(p){if(!p||!['synthetic','household'].includes(p.classification)||(typeof p.id!=='string'||!(/^[0-9a-f]{32}$/).test(p.id))||!Array.isArray(p.appliances)||p.appliances.length>LIMIT)throw Error('Invalid household profile');const appliances=p.appliances.map(appliance);const ids=new Set(appliances.map(a=>a.id));const highWater=num(p.highWater,0,MAX,true);if(ids.size!==appliances.length||appliances.some(a=>a.id>highWater))throw Error('Duplicate or unreserved ID');const tariff=structuredClone(p.tariff);WW.billing(tariff,0);WW.billing(tariff,WW.analyze(appliances,31).total);return {id:p.id,classification:p.classification,highWater,appliances,tariff,history:WW.history(p.history??[]),label:text(p.label??'My home')}}
const decimalize=(v)=>Array.isArray(v)?v.map(decimalize):v&&typeof v==='object'?Object.fromEntries(Object.entries(v).map(([k,x])=>[k,decimalize(x)])):typeof v==='number'?String(v):v;
function encode(p){return JSON.stringify({schema:'wattwise-household-1',...decimalize(validate(p))},null,2)}
function decode(s){if(s.length>4*1024*1024)throw Error('Profile exceeds 4 MiB');const p=JSON.parse(s);if(p.schema!=='wattwise-household-1')throw Error('Unsupported household schema');function noNumbers(v){if(typeof v==='number')throw Error('Profile numeric values must be decimal strings');if(v&&typeof v==='object')Object.values(v).forEach(noNumbers)}noNumbers(p); // Canonicalize tariff before core numeric use.
 const t=p.tariff;if(!t||!['none','flat','progressive'].includes(t.mode))throw Error('Invalid tariff');if(t.mode!=='none')t.fixed=num(t.fixed);if(t.mode==='flat')t.rate=num(t.rate);if(t.mode==='progressive'){if(!Array.isArray(t.slabs))throw Error('Invalid slabs');t.slabs=t.slabs.map(x=>({upper:x.upper===null?null:num(x.upper),rate:num(x.rate)}))}return validate(p)}
const catalog=[['Cooling','Ceiling fan',75,'fan'],['Cooling','Air conditioner',1200,'cool'],['Lighting','LED bulb',10,'bulb'],['Lighting','Tube light',20,'bulb'],['Kitchen','Refrigerator',150,'box'],['Kitchen','Microwave',1200,'box'],['Kitchen','Electric kettle',1500,'heat'],['Laundry','Washing machine',500,'wash'],['Laundry','Iron',1000,'heat'],['Electronics','Laptop',65,'screen'],['Electronics','Desktop computer',250,'screen'],['Heating','Water heater',2000,'heat'],['Heating','Room heater',1500,'heat'],['Entertainment','Television',100,'screen'],['Entertainment','Speaker',40,'sound'],['Other','Water pump',750,'box'],['Other','Vacuum cleaner',800,'box']];
// Generic illustrative assumptions; effective full-power-equivalent hours, not clock runtime.
const catalogueAssumptions={
 'Ceiling fan':[35,90,8,'constant-equivalent'], 'BLDC fan':[20,40,8,'constant-equivalent'],
 'Air conditioner':[600,2200,4,'variable load: illustrative equivalent full-power hours'],
 'LED bulb':[5,15,5,'constant-equivalent'], 'Incandescent bulb':[40,100,5,'constant-equivalent'],
 'Tube light':[15,40,5,'constant-equivalent'],
 'Refrigerator':[80,250,8,'variable load: illustrative equivalent full-power hours'],
 'Microwave':[700,1800,0.25,'input power assumption'], 'Electric kettle':[1000,2200,0.25,'constant-equivalent'],
 'Washing machine':[300,2000,0.5,'variable load: illustrative equivalent full-power hours'],
 'Iron':[750,1800,0.25,'thermostat: equivalent full-power hours'],
 'Laptop':[30,100,5,'variable load: illustrative equivalent full-power hours'],
 'Desktop computer':[100,500,4,'variable load: illustrative equivalent full-power hours'],
 'Water heater':[1000,3000,1,'thermostat: equivalent full-power hours'],
 'Room heater':[750,2500,2,'thermostat: equivalent full-power hours'],
 'Television':[50,200,4,'variable load: illustrative equivalent full-power hours'],
 'Speaker':[10,100,2,'variable load: illustrative equivalent full-power hours'],
 'Water pump':[400,1500,0.5,'constant-equivalent'], 'Vacuum cleaner':[400,1600,0.25,'constant-equivalent']
};
catalog.push(['Cooling','BLDC fan',30,'fan'],['Lighting','Incandescent bulb',60,'bulb']);
function estimate(power,quantity,hours,days){
 return WW.energy({power:num(power,0,1e6,false,true),quantity:num(quantity,1,1000,true),hours:num(hours,0,24)},num(days,1,366,true));
}
function efficiency(a,alternativePower,days,household,tariff,comparable){
 if(comparable!==true)throw Error('Confirm comparable capacity, service, quantity and effective use first.');
 const baseline=estimate(a.power,a.quantity,a.hours,days);
 const alternative=estimate(alternativePower,a.quantity,a.hours,days);
 household=num(household);if(household<baseline)throw Error('Household total is smaller than baseline appliance energy');
 const revised=WW.finite(household-baseline+alternative),saved=WW.finite(baseline-alternative);
 const before=WW.billing(tariff,household).total,after=WW.billing(tariff,revised).total;
 return {baseline,alternative,saved,reduction:baseline===0?null:WW.finite(saved/baseline*100),before,after,financial:before===null?null:WW.finite(before-after)};
}
function reconcile(estimated,reported,days){
 num(days,1,366,true);estimated=num(estimated);reported=num(reported);
 const difference=WW.finite(reported-estimated);
 return {estimated,reported,difference,absolute:Math.abs(difference),deviation:estimated===0?null:WW.finite(difference/estimated*100)};
}
window.WWStudio={catalogueAssumptions,estimate,efficiency,reconcile,appliance,compare,health,validate,encode,decode,identity,catalog,MAX,LIMIT};})();
