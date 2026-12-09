#pragma once
#include <Arduino.h>

static const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Licwid Timer</title>
<style>
:root{--bg:#0b0d12;--card:#151922;--line:#232938;--text:#e9edf5;--dim:#8a93a6;--acc:#3fa9ff}
*{box-sizing:border-box}
body{margin:0;font:15px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--text)}
main{max-width:560px;margin:0 auto;padding:20px 16px 60px}
header{display:flex;align-items:center;gap:14px;margin:6px 0 18px}
.drop{width:44px;height:44px;border-radius:50%;background:radial-gradient(circle at 35% 30%,#fff6,transparent 40%),var(--acc);box-shadow:0 0 24px -4px var(--acc)}
h1{font-size:22px;font-weight:600;margin:0}
.sub{color:var(--dim);font-size:13px}
section{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:16px;margin:14px 0}
h2{font-size:13px;letter-spacing:.08em;text-transform:uppercase;color:var(--dim);margin:0 0 12px;font-weight:600}
.row{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:9px 0;border-top:1px solid var(--line)}
.row:first-of-type{border-top:0}
label{color:var(--text)}
input,select,button{font:inherit;color:var(--text)}
input[type=text],input[type=password],input[type=number],input[type=datetime-local],select{background:#0e1118;border:1px solid var(--line);border-radius:10px;padding:9px 11px;width:100%}
input[type=number]{width:84px;text-align:center}
input[type=range]{flex:1;accent-color:var(--acc)}
input[type=color]{width:44px;height:32px;border:0;background:none;padding:0}
button{background:var(--acc);border:0;border-radius:10px;padding:10px 16px;font-weight:600;color:#fff;cursor:pointer}
button.ghost{background:transparent;border:1px solid var(--line);color:var(--text)}
.grid{display:grid;grid-template-columns:repeat(4,1fr);gap:10px}
.swatches{display:grid;grid-template-columns:repeat(auto-fill,minmax(92px,1fr));gap:10px}
.sw{border:2px solid transparent;border-radius:14px;padding:8px;background:#0e1118;cursor:pointer;text-align:center;font-size:13px}
.sw.on{border-color:var(--text)}
.sw i{display:block;height:38px;border-radius:9px;margin-bottom:6px}
.switch{position:relative;width:48px;height:28px;flex:none}
.switch input{display:none}
.switch span{position:absolute;inset:0;background:#2a3142;border-radius:20px;transition:.2s}
.switch span:before{content:"";position:absolute;width:22px;height:22px;left:3px;top:3px;background:#fff;border-radius:50%;transition:.2s}
.switch input:checked+span{background:var(--acc)}
.switch input:checked+span:before{transform:translateX(20px)}
.stack{display:flex;flex-direction:column;gap:8px;width:100%}
.nets{display:flex;flex-direction:column;gap:6px;margin:8px 0}
.net{display:flex;justify-content:space-between;padding:9px 12px;border-radius:10px;background:#0e1118;cursor:pointer}
.net:hover{outline:1px solid var(--acc)}
.big{font-size:40px;font-weight:300;font-variant-numeric:tabular-nums;letter-spacing:.02em}
.btns{display:flex;gap:8px;flex-wrap:wrap}
#toast{position:fixed;left:50%;bottom:24px;transform:translateX(-50%) translateY(80px);background:#222a;backdrop-filter:blur(10px);border:1px solid var(--line);padding:10px 18px;border-radius:12px;transition:.3s}
#toast.on{transform:translateX(-50%)}
.val{min-width:44px;text-align:right;color:var(--dim);font-variant-numeric:tabular-nums}
</style></head><body><main>
<header><div class="drop"></div><div><h1>Licwid Timer</h1><div class="sub" id="hdr">connecting…</div></div></header>

<section><h2>Timer</h2>
<div class="row"><div><div class="big" id="tRemain">--:--</div><div class="sub" id="tState">idle</div></div>
<div class="btns"><button class="ghost" id="tPause">Pause</button><button class="ghost" id="tStop">Stop</button></div></div>
<div class="row"><div class="grid" id="quick" style="flex:1"></div></div>
<div class="row"><label>Custom</label><div class="btns"><input type="number" id="cMin" min="0" max="99" value="3"> : <input type="number" id="cSec" min="0" max="59" value="0"><button id="cGo">Start</button></div></div>
</section>

<section><h2>Display</h2>
<div class="row"><label>Brightness</label><input type="range" id="brightness" min="5" max="255"><span class="val" id="briVal"></span></div>
<div class="row"><div><div>Dim after (seconds)</div><div class="sub">0 = never</div></div><input type="number" id="dimSecs" min="0" max="3600"></div>
<div class="row"><div><div>Screen off after (seconds)</div><div class="sub">Not while a timer is running. 0 = never</div></div><input type="number" id="offSecs" min="0" max="7200"></div>
<div class="row"><div><div>Sleep after screen off (seconds)</div><div class="sub">Deep sleep; touch or BOOT wakes it. 0 = never</div></div><input type="number" id="sleepSecs" min="0" max="7200"></div>
<div class="row"><label>24-hour clock</label><label class="switch"><input type="checkbox" id="clock24h"><span></span></label></div>
<div class="row"><label>Battery shown as</label><select id="batteryPercent" style="width:auto"><option value="0">Icon</option><option value="1">Percentage</option></select></div>
</section>

<section><h2>Theme</h2>
<div class="swatches" id="themes"></div>
<div class="row" style="margin-top:10px"><label>Background</label><input type="color" id="bg"></div>
<div class="row"><label>Liquid</label><input type="color" id="liquid"></div>
<div class="row"><label>Accent</label><input type="color" id="accent"></div>
</section>

<section><h2>Preset buttons (minutes)</h2>
<div class="grid" id="presets"></div>
</section>

<section><h2>Sound</h2>
<div class="row"><label>Alarm sound</label><label class="switch"><input type="checkbox" id="sound"><span></span></label></div>
<div class="row"><label>Volume</label><input type="range" id="volume" min="0" max="100"><span class="val" id="volVal"></span></div>
<div class="row"><label>Alarm and flash length (seconds)</label><input type="number" id="alarmSecs" min="1" max="60"></div>
<div class="row"><span></span><button class="ghost" id="testAlarm">Test alarm</button></div>
</section>

<section><h2>Child lock</h2>
<div class="sub" style="margin-bottom:8px">When on, a running timer can't be paused or stopped (screen or BOOT button) without the PIN, and the on-screen settings ask for it. Hold the padlock on the device to enter the PIN.</div>
<div class="row"><label>Lock</label><label class="switch"><input type="checkbox" id="childLock"><span></span></label></div>
<div class="row"><div class="stack"><label>PIN (4 digits)</label><input type="password" id="pin" inputmode="numeric" maxlength="4" pattern="[0-9]{4}"></div></div>
<div class="row"><span class="sub" id="pinState"></span><button class="ghost" id="savePin">Save PIN</button></div>
</section>

<section><h2>Date &amp; time</h2>
<div class="row"><div class="stack"><label>Time zone</label><select id="tz"></select></div></div>
<div class="row"><div class="stack"><label>NTP server</label><input type="text" id="ntp"></div></div>
<div class="row"><div><div>Device time</div><div class="sub" id="devTime">–</div></div><button class="ghost" id="syncBrowser">Use this device's time</button></div>
<div class="row"><input type="datetime-local" id="manual" step="1"><button class="ghost" id="setManual">Set</button></div>
</section>

<section><h2>Wi-Fi</h2>
<div class="sub" id="wifiState"></div>
<div class="nets" id="nets"></div>
<button class="ghost" id="scan">Scan for networks</button>
<div class="row" style="margin-top:10px"><div class="stack"><label>Network name</label><input type="text" id="ssid" autocomplete="off"></div></div>
<div class="row"><div class="stack"><label>Password</label><input type="password" id="pass" placeholder="unchanged"></div></div>
<div class="row"><div class="stack"><label>Hostname (.local)</label><input type="text" id="hostname"></div></div>
<div class="row"><span></span><button id="connect">Save &amp; connect</button></div>
</section>

<section><h2>Device</h2>
<div class="row"><label>Restart the timer</label><button class="ghost" id="reboot">Restart</button></div>
</section>
</main><div id="toast"></div>
<script>
const $=id=>document.getElementById(id);
const TZ=[["Europe/London","GMT0BST,M3.5.0/1,M10.5.0"],["Europe/Dublin","IST-1GMT0,M10.5.0,M3.5.0/1"],["Europe/Lisbon","WET0WEST,M3.5.0/1,M10.5.0"],["Europe/Paris","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Berlin","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Madrid","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Rome","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Amsterdam","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Stockholm","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Athens","EET-2EEST,M3.5.0/3,M10.5.0/4"],["Europe/Helsinki","EET-2EEST,M3.5.0/3,M10.5.0/4"],["Europe/Istanbul","<+03>-3"],["Europe/Moscow","MSK-3"],["Africa/Johannesburg","SAST-2"],["Africa/Lagos","WAT-1"],["Africa/Cairo","EET-2EEST,M4.5.5/0,M10.5.4/24"],["Asia/Dubai","<+04>-4"],["Asia/Karachi","PKT-5"],["Asia/Kolkata","IST-5:30"],["Asia/Bangkok","<+07>-7"],["Asia/Singapore","<+08>-8"],["Asia/Hong_Kong","HKT-8"],["Asia/Shanghai","CST-8"],["Asia/Tokyo","JST-9"],["Asia/Seoul","KST-9"],["Australia/Perth","AWST-8"],["Australia/Adelaide","ACST-9:30ACDT,M10.1.0,M4.1.0/3"],["Australia/Brisbane","AEST-10"],["Australia/Sydney","AEST-10AEDT,M10.1.0,M4.1.0/3"],["Pacific/Auckland","NZST-12NZDT,M9.5.0,M4.1.0/3"],["Pacific/Honolulu","HST10"],["America/Anchorage","AKST9AKDT,M3.2.0,M11.1.0"],["America/Los_Angeles","PST8PDT,M3.2.0,M11.1.0"],["America/Denver","MST7MDT,M3.2.0,M11.1.0"],["America/Phoenix","MST7"],["America/Chicago","CST6CDT,M3.2.0,M11.1.0"],["America/New_York","EST5EDT,M3.2.0,M11.1.0"],["America/Halifax","AST4ADT,M3.2.0,M11.1.0"],["America/St_Johns","NST3:30NDT,M3.2.0,M11.1.0"],["America/Mexico_City","CST6"],["America/Bogota","<-05>5"],["America/Sao_Paulo","<-03>3"],["America/Buenos_Aires","<-03>3"],["UTC","UTC0"]];
let S={},timers={};
function toast(t){const e=$('toast');e.textContent=t;e.classList.add('on');clearTimeout(timers.t);timers.t=setTimeout(()=>e.classList.remove('on'),1800)}
async function api(path,body){const r=await fetch(path,body?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}:{});if(!r.ok)throw new Error(await r.text());return r.json()}
function save(patch,quiet){clearTimeout(timers[Object.keys(patch)[0]]);timers[Object.keys(patch)[0]]=setTimeout(async()=>{try{S=await api('/api/settings',patch);if(!quiet)toast('Saved');paintTheme()}catch(e){toast('Error: '+e.message)}},quiet?120:250)}
const fmt=s=>String(Math.floor(s/60)).padStart(2,'0')+':'+String(s%60).padStart(2,'0');
function paintTheme(){document.documentElement.style.setProperty('--acc',S.accent);['bg','liquid','accent'].forEach(k=>$(k).value=S[k]);
 $('themes').innerHTML='';S.themes.forEach(t=>{const d=document.createElement('div');d.className='sw'+(t.name==S.themeName?' on':'');d.innerHTML=`<i style="background:linear-gradient(180deg,${t.bg} 0 38%,${t.liquid} 38% 100%)"></i>${t.name}`;d.onclick=()=>{save({themeName:t.name,bg:t.bg,liquid:t.liquid,accent:t.accent})};$('themes').appendChild(d)})}
function paintQuick(){$('quick').innerHTML='';S.presets.forEach(s=>{const b=document.createElement('button');b.className='ghost';b.textContent=(s%60?fmt(s):s/60+' min');b.onclick=()=>timer('start',s);$('quick').appendChild(b)})}
function paint(){const s=S;$('brightness').value=s.brightness;$('briVal').textContent=Math.round(s.brightness/2.55)+'%';$('clock24h').checked=s.clock24h;$('batteryPercent').value=s.batteryPercent?'1':'0';$('sound').checked=s.sound;$('volume').value=s.volume;$('volVal').textContent=s.volume+'%';$('alarmSecs').value=s.alarmSecs;$('childLock').checked=s.childLock;$('pinState').textContent=s.hasPin?'PIN is set':'No PIN yet';['dimSecs','offSecs','sleepSecs'].forEach(k=>$(k).value=s[k]);$('ntp').value=s.ntp;$('ssid').value=s.ssid;$('hostname').value=s.hostname;
 const sel=$('tz');sel.innerHTML='';let found=false;TZ.forEach(([n,p])=>{const o=new Option(n.replace('_',' '),n);if(n==s.tzName){o.selected=true;found=true}sel.add(o)});if(!found){const o=new Option(s.tzName||s.tz,s.tzName);o.selected=true;sel.add(o)}
 $('presets').innerHTML='';s.presets.forEach((v,i)=>{const inp=document.createElement('input');inp.type='number';inp.min=1;inp.max=99;inp.step='any';inp.value=+(v/60).toFixed(2);inp.style.width='100%';inp.onchange=()=>{const p=[...S.presets];p[i]=Math.max(1,Math.round(parseFloat(inp.value||1)*60));save({presets:p})};$('presets').appendChild(inp)});
 paintTheme();paintQuick();paintStatus(s.status)}
function paintStatus(st){if(!st)return;const d=new Date(st.time*1000);$('devTime').textContent=st.timeValid?d.toLocaleString():'not set';
 $('hdr').textContent=(st.connected?st.ip:'setup mode')+(st.battery>=0?` · battery ${st.battery}%${st.charging?' (charging)':''}`:'');
 $('wifiState').textContent=st.connected?`Connected to ${S.ssid} (${st.rssi} dBm)`:(st.ap?`Not connected. Setup network: ${st.ap}`:'Not connected');
 $('tRemain').textContent=st.timer=='idle'?'--:--':fmt(st.remaining);$('tState').textContent=st.timer;$('tPause').textContent=st.timer=='paused'?'Resume':'Pause'}
async function timer(action,seconds){try{paintStatus(await api('/api/timer',{action,seconds}))}catch(e){toast(e.message)}}
async function poll(){try{const st=await api('/api/status');S.status=st;paintStatus(st)}catch(e){}}
$('brightness').oninput=e=>{$('briVal').textContent=Math.round(e.target.value/2.55)+'%';save({brightness:+e.target.value},true)};
$('clock24h').onchange=e=>save({clock24h:e.target.checked});
$('batteryPercent').onchange=e=>save({batteryPercent:e.target.value=='1'});
$('sound').onchange=e=>save({sound:e.target.checked});
$('volume').oninput=e=>{$('volVal').textContent=e.target.value+'%';save({volume:+e.target.value},true)};
$('alarmSecs').onchange=e=>save({alarmSecs:+e.target.value});
$('childLock').onchange=e=>{if(e.target.checked&&!S.hasPin&&!/^\d{4}$/.test($('pin').value)){e.target.checked=false;toast('Set a 4-digit PIN first');$('pin').focus();return}const b={childLock:e.target.checked};if(/^\d{4}$/.test($('pin').value))b.pin=$('pin').value;save(b)};
$('savePin').onclick=()=>{const p=$('pin').value;if(!/^\d{4}$/.test(p)){toast('PIN must be 4 digits');return}save({pin:p});$('pin').value=''};
['dimSecs','offSecs','sleepSecs'].forEach(k=>$(k).onchange=e=>save({[k]:Math.max(0,+e.target.value||0)}));
['bg','liquid','accent'].forEach(k=>$(k).oninput=e=>save({[k]:e.target.value,themeName:'Custom'},true));
$('tz').onchange=e=>{const z=TZ.find(t=>t[0]==e.target.value);if(z)save({tz:z[1],tzName:z[0]})};
$('ntp').onchange=e=>save({ntp:e.target.value});
$('syncBrowser').onclick=async()=>{try{paintStatus(await api('/api/time',{epoch:Math.floor(Date.now()/1000)}));toast('Time set')}catch(e){toast(e.message)}};
$('setManual').onclick=async()=>{const v=$('manual').value;if(!v)return;try{paintStatus(await api('/api/time',{epoch:Math.floor(new Date(v).getTime()/1000)}));toast('Time set')}catch(e){toast(e.message)}};
$('tPause').onclick=()=>timer('pause');$('tStop').onclick=()=>timer('stop');
$('cGo').onclick=()=>{const s=(+$('cMin').value||0)*60+(+$('cSec').value||0);if(s>0)timer('start',s)};
$('testAlarm').onclick=()=>api('/api/alarm-test',{}).then(()=>toast('Playing…'));
$('reboot').onclick=()=>{if(confirm('Restart the timer?'))api('/api/reboot',{}).catch(()=>{}).then(()=>toast('Restarting…'))};
async function scan(refresh){$('scan').textContent='Scanning…';for(let i=0;i<20;i++){const r=await api('/api/scan'+(refresh&&i==0?'?refresh=1':''));if(r.networks){$('nets').innerHTML='';r.networks.sort((a,b)=>b.rssi-a.rssi).forEach(n=>{const d=document.createElement('div');d.className='net';d.innerHTML=`<span>${n.ssid.replace(/</g,'&lt;')}</span><span class="sub">${n.secure?'🔒 ':''}${n.rssi} dBm</span>`;d.onclick=()=>{$('ssid').value=n.ssid;$('pass').focus()};$('nets').appendChild(d)});if(!r.scanning)break}await new Promise(r=>setTimeout(r,700))}$('scan').textContent='Scan for networks'}
$('scan').onclick=()=>scan(true);
$('connect').onclick=async()=>{const body={ssid:$('ssid').value.trim(),hostname:$('hostname').value.trim()};if($('pass').value)body.pass=$('pass').value;try{S=await api('/api/settings',body);toast('Connecting… the device may get a new address');$('pass').value=''}catch(e){toast(e.message)}};
(async()=>{S=await api('/api/settings');paint();setInterval(poll,1000)})();
</script></body></html>)HTML";
