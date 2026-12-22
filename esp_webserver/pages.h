#pragma once

// No external files or fonts: the pages must work on the hotspot without internet.
const char STYLE_CSS[] PROGMEM = R"CSS(
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:system-ui,-apple-system,'Segoe UI',Roboto,sans-serif;color:#eaf8ff;min-height:100vh;
 background:linear-gradient(180deg,#0a6fa8 0%,#075083 40%,#04264a 100%) fixed;padding:18px 16px 130px}
main{max-width:860px;margin:auto;position:relative;z-index:1}
header{display:flex;justify-content:space-between;align-items:center;gap:10px;flex-wrap:wrap;margin-bottom:16px}
h1{font-size:24px;letter-spacing:.3px}
a{color:#fff;text-decoration:none}
.sub{font-size:13px;color:#b9dcee}
.pill{display:inline-block;font-size:12px;padding:6px 12px;border-radius:20px;background:#ffffff22;border:1px solid #ffffff30}
.pill.on{background:#1fbf8f55}.pill.off{background:#ff6b6b66}
.glass,.card{background:#ffffff1c;border:1px solid #ffffff30;border-radius:20px;backdrop-filter:blur(10px);-webkit-backdrop-filter:blur(10px);box-shadow:0 8px 24px #0003}
.glass{padding:16px;margin-top:14px}
.hero{display:flex;gap:14px;align-items:center;margin-top:0}
.hero .drop{width:44px;height:44px;flex:none;border-radius:50% 0 50% 50%;transform:rotate(-45deg);background:#7fe3ff}
.hero b{font-size:18px}
.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px;margin-top:14px}
@media(min-width:760px){.grid{grid-template-columns:repeat(4,minmax(0,1fr))}}
.card{padding:18px;--c:#7fe3ff}
.card .val{font-size:38px;font-weight:700;margin:8px 0 2px;line-height:1.15}
.card .val span{font-size:15px;font-weight:400;margin-left:4px;color:#b9dcee}
.bar{height:8px;border-radius:8px;background:#ffffff25;overflow:hidden;margin:12px 0 10px}
.bar i{display:block;height:100%;width:0;border-radius:8px;background:var(--c);transition:width .8s}
.chip{display:inline-block;font-size:12px;padding:3px 10px;border-radius:12px;background:var(--c);color:#04264a;font-weight:600}
.good{--c:#5ef0b0}.warn{--c:#ffd166}.bad{--c:#ff7b7b}
summary{font-weight:600;cursor:pointer}
h3{font-size:15px;margin-top:18px}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-top:10px}
input{flex:1;min-width:0;padding:11px 12px;border-radius:12px;border:1px solid #ffffff40;background:#ffffff18;color:#fff;font-size:15px}
input::placeholder{color:#a9cfe3}
button{padding:11px 16px;border:0;border-radius:12px;background:#7fe3ff;color:#04264a;font-weight:600;font-size:14px;cursor:pointer}
button.alt{background:#ffffff26;color:#fff}
.net{display:flex;justify-content:space-between;width:100%;margin-top:8px;background:#ffffff18;color:#fff;font-weight:400}
#msg{margin-top:12px;font-weight:600}
.waves{position:fixed;left:0;bottom:0;width:100%;height:110px;pointer-events:none}
.waves path{animation:flow 9s linear infinite}
.waves path+path{animation-duration:14s;animation-direction:reverse}
@keyframes flow{from{transform:translateX(0)}to{transform:translateX(-720px)}}
@media(prefers-reduced-motion:reduce){.waves path{animation:none}}
)CSS";

#define WAVES_SVG R"SVG(<svg class="waves" viewBox="0 0 720 110" preserveAspectRatio="none"><path fill="#ffffff14" d="M0 60Q90 20 180 60T360 60T540 60T720 60T900 60T1080 60T1260 60T1440 60V110H0Z"/><path fill="#7fe3ff22" d="M0 75Q120 45 240 75T480 75T720 75T960 75T1200 75T1440 75V110H0Z"/></svg>)SVG"

const char DASHBOARD_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Water Quality Monitor</title><link rel="stylesheet" href="/style.css"></head><body><main>
<header><div><h1>&#128167; Water Quality Monitor</h1><div class="sub" id="net">Connecting...</div></div>
<div><span class="pill" id="live">Connecting</span> <a class="pill" href="/wifi">&#9881; WiFi</a></div></header>
<div class="glass hero"><div class="drop"></div><div><b id="sumTitle">Reading sensors...</b><div class="sub" id="sumText"></div></div></div>
<div class="grid">
<div class="card" id="cT"><div class="sub">Temperature</div><div class="val"><b id="temp">--</b><span>&deg;C</span></div><div class="bar"><i></i></div><div class="chip">--</div></div>
<div class="card" id="cU"><div class="sub">Turbidity</div><div class="val"><b id="turb">--</b></div><div class="bar"><i></i></div><div class="chip">--</div></div>
<div class="card" id="cD"><div class="sub">TDS</div><div class="val"><b id="tds">--</b><span>ppm</span></div><div class="bar"><i></i></div><div class="chip">--</div></div>
<div class="card" id="cP"><div class="sub">pH level</div><div class="val"><b id="ph">--</b></div><div class="bar"><i></i></div><div class="chip">--</div></div>
</div>
<p class="sub" style="margin-top:12px">Readings are approximate. Do not decide whether water is safe to drink from these values alone.</p>
<details class="glass"><summary>Calibration</summary>
<h3>Turbidity</h3><p class="sub">Put the probe in clean water, wait for a steady reading, then press.</p>
<div class="row"><button onclick="cal('turb')">This is clean water</button></div>
<h3>pH</h3><p class="sub">Keep the probe in a solution for 2-3 minutes, enter its pH and save.</p>
<div class="row"><input id="p1" type="number" step="0.01" value="7.00"><button onclick="cal('ph1','p1')">Save point 1</button></div>
<p class="sub" style="margin-top:8px">Optional second solution (for example 4.01 buffer):</p>
<div class="row"><input id="p2" type="number" step="0.01" value="4.01"><button onclick="cal('ph2','p2')">Save point 2</button></div>
<h3>TDS</h3><p class="sub">Enter the value shown by a TDS pen meter.</p>
<div class="row"><input id="td" type="number" step="1" placeholder="ppm"><button onclick="cal('tds','td')">Save</button></div>
<h3>Temperature</h3><p class="sub">Enter the value shown by a thermometer.</p>
<div class="row"><input id="tm" type="number" step="0.1" placeholder="&deg;C"><button onclick="cal('temp','tm')">Save</button></div>
<div class="row"><button class="alt" onclick="if(confirm('Reset all calibration to defaults?'))cal('reset')">Reset to defaults</button></div>
<p class="sub" id="cv" style="margin-top:10px"></p><p id="msg"></p>
</details>
</main>)HTML" WAVES_SVG R"HTML(<script>
const $=i=>document.getElementById(i);
function card(id,value,pct,state,label){
 const c=$(id);c.className='card '+state;
 c.querySelector('b').textContent=value;
 c.querySelector('i').style.width=Math.max(0,Math.min(100,pct))+'%';
 c.querySelector('.chip').textContent=label;
}
function none(id){card(id,'--',0,'','No data')}
async function load(){
 try{
  const d=await (await fetch('/data',{cache:'no-store'})).json();
  $('live').textContent=d.fresh?'\u25CF Live':'No sensor data';
  $('live').className='pill '+(d.fresh?'on':'off');
  $('net').textContent=d.net;
  const bad=[];
  const t=d.temp;
  if(t===null)none('cT');else card('cT',t.toFixed(1),t*2,'',t<15?'Cold':t<30?'Normal':'Warm');
  const u=d.turbStatus;
  if(u===null)none('cU');else{
   card('cU',['Clear','Cloudy','Dirty','Check'][u],d.turbPct,u===0?'good':u===1?'warn':'bad',d.turbV.toFixed(2)+' V');
   if(u)bad.push('turbidity');
  }
  const s=d.tds;
  if(s===null)none('cD');else{
   card('cD',s.toFixed(0),s/10,s<=500?'good':s<=1000?'warn':'bad',s<=300?'Low':s<=500?'Fair':s<=1000?'High':'Very high');
   if(s>500)bad.push('TDS');
  }
  const p=d.ph;
  if(p===null)none('cP');else{
   const ok=p>=6.5&&p<=8.5;
   card('cP',p.toFixed(2),p/14*100,ok?'good':p>=6&&p<=9?'warn':'bad',p<6.5?'Acidic':p>8.5?'Alkaline':'Neutral range');
   if(!ok)bad.push('pH');
  }
  const all=t!==null&&u!==null&&s!==null&&p!==null;
  $('sumTitle').textContent=!d.fresh?'Waiting for sensor data':bad.length?'Attention needed':all?'Readings in normal range':'Some sensors missing';
  $('sumText').textContent=!d.fresh?'Check the link between the Uno and the ESP8266.':bad.length?'Check: '+bad.join(', '):'';
  const c=d.cal;
  $('cv').textContent=`Current: clean water ${c.clearV.toFixed(2)} V | pH ${c.phRef.toFixed(2)} = ${c.phRefV.toFixed(3)} V | slope ${c.slope.toFixed(3)} | TDS factor ${c.tds.toFixed(2)} | temp offset ${c.tempOff.toFixed(1)}`;
 }catch(e){$('live').textContent='ESP offline';$('live').className='pill off'}
 setTimeout(load,2000);
}
async function cal(type,input){
 const b=new URLSearchParams({type});
 if(input){if($(input).value===''){$('msg').textContent='Enter a value first';return}b.set('value',$(input).value)}
 try{const r=await fetch('/cal',{method:'POST',body:b});$('msg').textContent=await r.text()}
 catch(e){$('msg').textContent='Could not save'}
}
load();
</script></body></html>)HTML";

const char WIFI_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>WiFi Setup</title><link rel="stylesheet" href="/style.css"></head><body><main>
<header><h1>&#128246; WiFi Setup</h1><a class="pill" href="/">&larr; Dashboard</a></header>
<div class="glass" style="margin-top:0"><div class="sub" id="st">...</div></div>
<div class="glass"><div class="row" style="margin:0"><b style="flex:1">Nearby networks</b><button onclick="scan(1)">Scan again</button></div><div id="list"></div></div>
<div class="glass">
<div class="row" style="margin:0"><input id="ssid" maxlength="32" placeholder="WiFi name"></div>
<div class="row"><input id="pass" type="password" maxlength="63" placeholder="Password"></div>
<div class="row"><button onclick="save()">Connect</button><button class="alt" onclick="forget()">Forget saved WiFi</button></div>
<p id="msg"></p></div>
</main>)HTML" WAVES_SVG R"HTML(<script>
const $=i=>document.getElementById(i);
async function scan(start){
 $('list').textContent='Scanning...';
 try{
  const d=await (await fetch('/scan'+(start?'?start=1':''),{cache:'no-store'})).json();
  if(d.running){setTimeout(()=>scan(0),1500);return}
  $('list').textContent=d.nets.length?'':'No networks found';
  d.nets.sort((a,b)=>b.rssi-a.rssi).forEach(n=>{
   const b=document.createElement('button');b.className='net';
   const a=document.createElement('span');a.textContent=(n.lock?'\uD83D\uDD12 ':'')+n.ssid;
   const s=document.createElement('span');s.textContent=n.rssi+' dBm';
   b.append(a,s);b.onclick=()=>{$('ssid').value=n.ssid;$('pass').focus()};$('list').append(b);
  });
 }catch(e){setTimeout(()=>scan(0),2000)}
}
async function status(){
 try{const d=await (await fetch('/status',{cache:'no-store'})).json();$('st').textContent=d.text}catch(e){}
 setTimeout(status,2000);
}
async function save(){
 if(!$('ssid').value){$('msg').textContent='Enter the WiFi name';return}
 const r=await fetch('/save',{method:'POST',body:new URLSearchParams({ssid:$('ssid').value,pass:$('pass').value})});
 $('msg').textContent=await r.text();
}
async function forget(){
 if(!confirm('Forget the saved WiFi? The hotspot stays on.'))return;
 const r=await fetch('/forget',{method:'POST'});$('msg').textContent=await r.text();
}
scan(1);status();
</script></body></html>)HTML";
