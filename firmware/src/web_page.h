#pragma once
#include <pgmspace.h>

// Switch OFF: Voltage module + Current module (all channels of one unit together).
// Switch ON : Channel 1 / Channel 2 modules (voltage, current and wattage of that channel).
static const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SafeGuard IoT</title>
<style>
body{font-family:system-ui,sans-serif;background:#10141a;color:#e6e9ee;margin:0;padding:12px;max-width:900px}
h1{font-size:1.25rem;margin:4px 0}h2{font-size:1.05rem;margin:0 0 8px;color:#9fb0c3}
.banner{padding:10px;border-radius:8px;margin:8px 0;font-weight:600}
.ok{background:#12351f;color:#7ee2a0}.warn{background:#4a3b0c;color:#ffd166}.bad{background:#4a1414;color:#ff8080}
.card{background:#1a212b;border-radius:10px;padding:12px;margin:10px 0}
.tw{overflow-x:auto}
table{border-collapse:collapse;width:100%}
th,td{padding:6px 8px;text-align:left;white-space:nowrap;border-bottom:1px solid #263040}
th{color:#7d8da0;font-weight:500;font-size:.8rem}
input[type=number]{width:70px;background:#0e1218;color:#fff;border:1px solid #334;border-radius:4px;padding:4px}
button{background:#2b6cff;color:#fff;border:0;border-radius:6px;padding:7px 12px;margin:4px 4px 0 0}
button.red{background:#d33}
.tag{padding:2px 9px;border-radius:10px;font-size:.8rem}
.big{font-size:1.15rem}
.n0{color:#fff}.n1{color:#ffd166}.n2{color:#ff5c5c}
small{color:#7d8da0}
label{cursor:pointer}
</style></head><body>
<h1>SafeGuard IoT</h1>
<div id="banner" class="banner warn">Connecting...</div>

<div class="card"><label><input type="checkbox" id="lnk" onchange="setLink(this.checked)">
<b> Link voltage + current</b> <small>(Channel 1 / Channel 2 with wattage)</small></label></div>

<div id="mods"></div>

<div class="card"><h2>System</h2>
<button onclick="act('/api/reset')">Reset all</button>
<button onclick="mm('all')">Clear all min/max</button>
<button class="red" onclick="act('/api/emergency')">Emergency</button>
<p><small id="info"></small></p>
<small>Numbers: white = normal, yellow = within 10% of a limit, red = at or over a limit. Min/max are since power-up or last clear.</small></div>

<script>
const $=id=>document.getElementById(id);
const tag=(t,c)=>`<span class="tag ${c}">${t}</span>`;
const row=a=>'<tr>'+a.map(x=>'<td>'+x+'</td>').join('')+'</tr>';
const num=(id,v,s)=>`<input id="${id}" type="number" step="${s}" value="${v}">`;
const chk=(id,on)=>`<input id="${id}" type="checkbox" ${on?'checked':''}>`;
let CFG=null,built=false,LINK=false;
try{LINK=localStorage.getItem('sglink')=='1';}catch(e){}

const nowc=p=>`<b class="big n0" id="${p}x">--</b>`;
const minc=p=>`<span class="n0" id="${p}n">--</span>`;
const maxc=p=>`<span class="n0" id="${p}m">--</span>`;
const stc=p=>`<span id="${p}s"></span>`;
const hdr='<tr><th></th><th>Now</th><th>Min</th><th>Max</th><th>State</th><th>Limits</th><th>On</th><th>Calibrate to</th></tr>';
const card=(title,rows,btns)=>`<div class="card"><h2>${title}</h2><div class="tw"><table>${hdr}${rows}</table></div>${btns}</div>`;

function vRow(i,label){const x=CFG.v[i];
  return row([label,nowc('v'+i),minc('v'+i),maxc('v'+i),stc('v'+i),
    'under '+num('v'+i+'uv',x.uv,0.1)+' over '+num('v'+i+'ov',x.ov,0.1),chk('v'+i+'en',x.en),
    num('v'+i+'cal','',0.01)+` <button onclick="cal('volt',${i},'gain','v${i}cal')">Set</button>`]);}
function iRow(i,label){const x=CFG.i[i];
  return row([label,nowc('i'+i),minc('i'+i),maxc('i'+i),stc('i'+i),
    'over '+num('i'+i+'oc',x.oc,0.05),chk('i'+i+'en',x.en),
    `<button onclick="cal('curr',${i},'zero')">Zero</button> `+num('i'+i+'cal','',0.01)+` <button onclick="cal('curr',${i},'gain','i${i}cal')">Set</button>`]);}
function wRow(i,label){
  return row([label,nowc('w'+i),minc('w'+i),maxc('w'+i),stc('w'+i),
    'limit '+num('w'+i+'lim',CFG.w[i],1)+' <small>0 = off</small>','','']);}
function tRow(i,label){const x=CFG.t[i];
  return row([label,nowc('t'+i),minc('t'+i),maxc('t'+i),stc('t'+i),
    'high '+num('t'+i+'hi',x.hi,0.5),chk('t'+i+'en',x.en),
    num('t'+i+'cal','',0.1)+` <button onclick="cal('temp',${i},'gain','t${i}cal')">Set</button>`]);}

function build(){
  if(!CFG)return;
  let h='';
  if(!LINK){
    h+=card('Voltage',[0,1].map(i=>vRow(i,'V'+(i+1)+' (V)')).join(''),
      `<button onclick="save('volt')">Save voltage limits</button><button onclick="mm('volt')">Clear min/max</button>`);
    h+=card('Current',[0,1].map(i=>iRow(i,'I'+(i+1)+' (A)')).join(''),
      `<button onclick="save('curr')">Save current limits</button><button onclick="mm('curr')">Clear min/max</button>
       <small> Zero = calibrate the offset with NO load connected.</small>`);
  }else{
    [0,1].forEach(i=>{
      h+=card('Channel '+(i+1),vRow(i,'Voltage (V)')+iRow(i,'Current (A)')+wRow(i,'Wattage (W)'),
        `<button onclick="saveCh(${i})">Save channel ${i+1}</button><button onclick="mm('ch',${i})">Clear min/max</button>
         <small> Zero = calibrate the offset with NO load connected.</small>`);
    });
  }
  h+=card('Temperature',[0,1].map(i=>tRow(i,'T'+(i+1)+' (&deg;C)')).join(''),
    `<button onclick="save('temp')">Save temperature limits</button><button onclick="mm('temp')">Clear min/max</button>`);
  h+=`<div class="card"><h2>Door sensors</h2><div class="tw"><table>
    <tr><th>Ch</th><th>Offset</th><th>State</th><th>Trip (mV)</th><th>On</th></tr>`+
    CFG.d.map((x,i)=>row([i+1,`<span id="dnow${i}">--</span>`,`<span id="dst${i}"></span>`,
      num('d'+i+'tr',x.trip,5),chk('d'+i+'en',x.en)])).join('')+
    `</table></div><button onclick="save('door')">Save door settings</button>
    <button onclick="cal('door',0,'baseline')">Recalibrate (all doors closed)</button></div>`;
  h+=`<div class="card"><h2>Fire detector</h2><div class="tw"><table>
    <tr><th>Signal</th><th>State</th><th>Fire level (mV)</th></tr>`+
    row([`<span id="fnow0">--</span>`,`<span id="fst0"></span>`,num('irthr',CFG.ir,5)])+
    `</table></div><button onclick="save('fire')">Save fire level</button></div>`;
  $('mods').innerHTML=h;
  $('lnk').checked=LINK;
  built=true;
}

function setLink(on){LINK=on;try{localStorage.setItem('sglink',on?'1':'0');}catch(e){}build();poll();}

function setv(id,val,c,dec,u,big){const e=$(id);if(!e)return;
  e.textContent=(val===null||val===undefined)?'--':val.toFixed(dec)+u;
  e.className=(big?'big ':'')+'n'+c;}
function fill(p,o,dec,u){setv(p+'x',o.x,o.c,dec,u,1);setv(p+'n',o.mn,o.cn,dec,u,0);setv(p+'m',o.mx,o.cx,dec,u,0);}
function stag(p,h){const e=$(p+'s');if(e)e.innerHTML=h;}
const byClass=c=>c==2?tag('AT LIMIT','bad'):c==1?tag('NEAR LIMIT','warn'):tag('OK','ok');

async function poll(){
  if(!built)return;
  try{
    const s=await (await fetch('/api/status')).json();
    const b=$('banner');
    if(s.emg){b.className='banner bad';b.textContent='EMERGENCY ('+['','button','fire detected','web'][s.emg]+') - press Reset';}
    else if(s.lock){b.className='banner warn';b.textContent='LOCKDOWN - settings locked, release with the Reset button on the device';}
    else if(s.fault){b.className='banner bad';b.textContent='FAULT latched - check the modules below, then Reset';}
    else{b.className='banner ok';b.textContent='All normal';}
    s.v.forEach((o,i)=>{fill('v'+i,o,2,' V');
      stag('v'+i,o.f==1?tag('UNDER','bad'):o.f==2?tag('OVER','bad'):byClass(o.c));});
    s.i.forEach((o,i)=>{fill('i'+i,o,3,' A');
      stag('i'+i,o.f?tag('OVERCURRENT','bad'):byClass(o.c));});
    s.w.forEach((o,i)=>{fill('w'+i,o,2,' W');stag('w'+i,byClass(o.c));});
    s.t.forEach((o,i)=>{fill('t'+i,o,1,' \u00b0C');
      stag('t'+i,o.s?tag('SENSOR','bad'):o.f?tag('TOO HOT','bad'):byClass(o.c));});
    s.d.forEach((o,i)=>{const e=$('dnow'+i);if(e)e.textContent=o.hd+' mV';
      stag('d'+i,o.f?tag('ALARM','bad'):o.open?tag('OPEN','warn'):tag('CLOSED','ok'));});
    s.ir.forEach((o,i)=>{const e=$('fnow'+i);if(e)e.textContent=o.mv+' mV';
      stag('f'+i,o.f?tag('FIRE','bad'):o.live?tag('DETECTING','warn'):tag('OK','ok'));});
    $('info').textContent='Uptime '+s.up+' s | Relay '+(s.relay?'closed':'open')+' | Wi-Fi '+(s.sta?s.ip:'not connected')+' | AP '+s.apip;
  }catch(e){const b=$('banner');b.className='banner warn';b.textContent='Connection lost...';}
}

const pv=(p,ch)=>ch.forEach(i=>{p.append('en'+i,$('v'+i+'en').checked?1:0);p.append('uv'+i,$('v'+i+'uv').value);p.append('ov'+i,$('v'+i+'ov').value);});
const pi=(p,ch)=>ch.forEach(i=>{p.append('en'+i,$('i'+i+'en').checked?1:0);p.append('oc'+i,$('i'+i+'oc').value);});
const pw=(p,ch)=>ch.forEach(i=>p.append('wl'+i,$('w'+i+'lim').value));
const pt=(p,ch)=>ch.forEach(i=>{p.append('en'+i,$('t'+i+'en').checked?1:0);p.append('hi'+i,$('t'+i+'hi').value);});
const pd=(p,ch)=>ch.forEach(i=>{p.append('en'+i,$('d'+i+'en').checked?1:0);p.append('trip'+i,$('d'+i+'tr').value);});
function postCfg(m,fn){const p=new URLSearchParams();p.append('m',m);fn(p);return fetch('/api/cfg',{method:'POST',body:p});}
function msg(rs){if(rs.every(r=>r.ok))return alert('Saved');
  alert(rs.some(r=>r.status==403)?'Rejected: system in lockdown':'Rejected: invalid values');}
async function save(m){
  let r;
  if(m=='volt')r=await postCfg('volt',p=>pv(p,[0,1]));
  else if(m=='curr')r=await postCfg('curr',p=>pi(p,[0,1]));
  else if(m=='temp')r=await postCfg('temp',p=>pt(p,[0,1]));
  else if(m=='door')r=await postCfg('door',p=>pd(p,[0,1,2]));
  else if(m=='fire')r=await postCfg('fire',p=>p.append('ir',$('irthr').value));
  msg([r]);
}
async function saveCh(i){
  msg([await postCfg('volt',p=>pv(p,[i])),await postCfg('curr',p=>pi(p,[i])),await postCfg('watt',p=>pw(p,[i]))]);
}

async function cal(m,i,a,inp){
  const p=new URLSearchParams();p.append('m',m);p.append('ch',i);p.append('act',a);
  if(inp){const v=$(inp).value;if(v==='')return alert('Enter the measured value first');p.append('val',v);}
  const r=await fetch('/api/cal',{method:'POST',body:p});
  alert(r.ok?'Calibration saved':(r.status==403?'Rejected: system in lockdown':'Rejected: value out of range'));
}

async function mm(m,ch){
  const go=(k,c)=>{const p=new URLSearchParams();p.append('m',k);if(c!==undefined)p.append('ch',c);
    return fetch('/api/mm',{method:'POST',body:p});};
  if(m=='ch'){await go('volt',ch);await go('curr',ch);await go('watt',ch);}else await go(m);
  poll();
}

async function act(u){
  const r=await fetch(u,{method:'POST'});
  if(r.status==403)alert('Not allowed during lockdown - use the Reset button on the device');
  poll();
}

(async()=>{CFG=await (await fetch('/api/config')).json();build();poll();setInterval(poll,500);})();
</script></body></html>)rawliteral";
