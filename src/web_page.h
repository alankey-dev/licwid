#pragma once
#include <Arduino.h>

// Multi-page web UI. Every page is HEAD + shell + BODY + COMMON_JS + page script.

static const char WEB_HEAD[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="color-scheme" content="dark"><meta name="theme-color" content="#0a0d13">
<title>Licwid Timer</title>
<style>
:root{--bg:#0a0d13;--surface:#121722;--raised:#1a2030;--line:#252d3f;--text:#eef1f7;--dim:#8f99ad;--acc:#3fa9ff;--ok:#43d69a;--warn:#ffb340;--bad:#ff6b5e;--r:16px;--nav:72px}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html{background:var(--bg)}
body{margin:0;min-height:100vh;font:15px/1.5 ui-sans-serif,system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;color:var(--text);background:radial-gradient(900px 420px at 50% -120px,color-mix(in srgb,var(--acc) 16%,transparent),transparent),var(--bg);-webkit-font-smoothing:antialiased}
button,input,select{font:inherit;color:inherit}
:focus-visible{outline:2px solid var(--acc);outline-offset:2px}
.app{display:flex;flex-direction:column;min-height:100vh}
nav{position:fixed;z-index:5;left:0;right:0;bottom:0;display:flex;padding:6px 6px calc(6px + env(safe-area-inset-bottom));background:color-mix(in srgb,var(--surface) 92%,transparent);backdrop-filter:blur(14px);border-top:1px solid var(--line)}
nav a{flex:1;display:flex;flex-direction:column;align-items:center;gap:3px;padding:8px 2px;border-radius:12px;color:var(--dim);text-decoration:none;font-size:11px;font-weight:600;letter-spacing:.01em}
nav a svg{width:22px;height:22px;fill:none;stroke:currentColor;stroke-width:1.7;stroke-linecap:round;stroke-linejoin:round}
nav a[aria-current=page]{color:var(--acc);background:color-mix(in srgb,var(--acc) 14%,transparent)}
nav .brand{display:none}
main{width:100%;max-width:620px;margin:0 auto;padding:22px 18px calc(var(--nav) + 40px + env(safe-area-inset-bottom))}
header.top{display:flex;align-items:flex-end;justify-content:space-between;gap:12px;margin:4px 0 22px}
h1{margin:0;font-size:28px;line-height:1.1;font-weight:650;letter-spacing:-.02em}
.lede{margin:6px 0 0;color:var(--dim);font-size:14px;max-width:44ch}
.chip{flex:none;display:inline-flex;align-items:center;gap:7px;padding:6px 11px;border-radius:99px;background:var(--surface);border:1px solid var(--line);font-size:12.5px;color:var(--dim);font-variant-numeric:tabular-nums;white-space:nowrap}
.chip i{width:8px;height:8px;border-radius:50%;background:var(--dim)}
.chip.on i{background:var(--ok);box-shadow:0 0 0 3px color-mix(in srgb,var(--ok) 22%,transparent)}
.chip.warn i{background:var(--warn)}
h2{margin:28px 4px 10px;font-size:12px;font-weight:650;letter-spacing:.09em;text-transform:uppercase;color:var(--dim)}
.card{background:var(--surface);border:1px solid var(--line);border-radius:var(--r);overflow:hidden}
.row{display:flex;align-items:center;justify-content:space-between;gap:16px;padding:13px 16px;min-height:56px}
.row+.row{border-top:1px solid var(--line)}
.row.col{flex-direction:column;align-items:stretch;gap:10px}
.row .t{min-width:0}.row .t b{display:block;font-weight:550}
.hint{display:block;color:var(--dim);font-size:13px;line-height:1.4;margin-top:1px}
.note{margin:10px 6px 0;color:var(--dim);font-size:13px}
.note.warn{color:var(--warn)}
input[type=text],input[type=password],input[type=number],input[type=datetime-local],select{width:100%;min-height:44px;font-size:16px;padding:10px 12px;border-radius:12px;border:1px solid var(--line);background:var(--bg);color:var(--text);appearance:none}
input[type=number]{width:96px;text-align:center;font-variant-numeric:tabular-nums}
select{background-image:linear-gradient(45deg,transparent 50%,var(--dim) 50%),linear-gradient(135deg,var(--dim) 50%,transparent 50%);background-position:calc(100% - 18px) 50%,calc(100% - 13px) 50%;background-size:5px 5px;background-repeat:no-repeat;padding-right:34px}
input[type=color]{width:52px;height:36px;padding:2px;border:1px solid var(--line);border-radius:10px;background:var(--bg);cursor:pointer}
input::placeholder{color:#5d667a}
input[type=range]{flex:1;min-width:120px;accent-color:var(--acc);height:44px}
.val{min-width:46px;text-align:right;color:var(--dim);font-variant-numeric:tabular-nums}
.btn{white-space:nowrap;min-height:44px;padding:0 18px;border:0;border-radius:12px;background:var(--acc);color:#04121f;font-weight:650;cursor:pointer;transition:transform .12s,filter .12s}
.btn:active{transform:scale(.97)}.btn:hover{filter:brightness(1.08)}
.btn.ghost{background:transparent;color:var(--text);border:1px solid var(--line)}
.btn.ghost:hover{background:var(--raised);filter:none}
.btn.danger{background:transparent;border:1px solid color-mix(in srgb,var(--bad) 50%,var(--line));color:var(--bad)}
.btn[disabled]{opacity:.45;pointer-events:none}
.btns{display:flex;gap:8px;flex-wrap:wrap}
.sw{position:relative;flex:none;width:52px;height:32px}
.sw input{position:absolute;inset:0;opacity:0;width:100%;height:100%;margin:0;cursor:pointer;z-index:1}
.sw i{position:absolute;inset:0;border-radius:99px;background:#2b3347;transition:background .2s}
.sw i:after{content:"";position:absolute;top:3px;left:3px;width:26px;height:26px;border-radius:50%;background:#fff;box-shadow:0 1px 3px #0006;transition:transform .2s cubic-bezier(.3,.7,.3,1)}
.sw input:checked+i{background:var(--acc)}.sw input:checked+i:after{transform:translateX(20px)}
.sw input:focus-visible+i{outline:2px solid var(--acc);outline-offset:2px}
.seg{display:grid;grid-auto-flow:column;grid-auto-columns:1fr;padding:3px;gap:3px;border-radius:12px;background:var(--bg);border:1px solid var(--line)}
.seg button{min-height:38px;border:0;border-radius:9px;background:transparent;color:var(--dim);font-weight:600;cursor:pointer}
.seg button[aria-pressed=true]{background:var(--raised);color:var(--text);box-shadow:0 1px 2px #0005}
.tiles{display:grid;grid-template-columns:repeat(auto-fill,minmax(132px,1fr));gap:8px;padding:12px}
.tile{display:flex;align-items:center;gap:10px;min-height:48px;padding:8px 12px;border-radius:12px;border:1px solid var(--line);background:var(--bg);color:var(--text);text-align:left;cursor:pointer;font-weight:550;font-size:14px;line-height:1.2;transition:border-color .15s,background .15s}
.tile:hover{background:var(--raised)}
.tile i{flex:none;width:14px;height:14px;border-radius:50%;box-shadow:inset 0 0 0 1px #fff3}
.tile[aria-pressed=true]{border-color:var(--acc);background:color-mix(in srgb,var(--acc) 12%,var(--bg))}
.themes{display:grid;grid-template-columns:repeat(auto-fill,minmax(88px,1fr));gap:8px;padding:12px}
.theme{padding:8px;border-radius:12px;border:2px solid transparent;background:var(--bg);color:var(--text);cursor:pointer;font-size:13px;font-weight:550}
.theme i{display:block;height:40px;border-radius:8px;margin-bottom:7px}
.theme[aria-pressed=true]{border-color:var(--text)}
.modes{display:grid;gap:8px}
.mode{display:grid;gap:3px;text-align:left;padding:14px 16px;border-radius:var(--r);border:1.5px solid var(--line);background:var(--surface);cursor:pointer}
.mode b{font-size:16px}.mode span{color:var(--dim);font-size:13px}
.mode small{color:var(--dim);font-size:12px;font-variant-numeric:tabular-nums;margin-top:4px}
.mode[aria-pressed=true]{border-color:var(--acc);background:color-mix(in srgb,var(--acc) 10%,var(--surface))}
.gauge{height:10px;border-radius:99px;background:var(--bg);overflow:hidden;border:1px solid var(--line)}
.gauge i{display:block;height:100%;width:0;border-radius:99px;background:var(--ok);transition:width .6s}
.gauge.low i{background:var(--bad)}
.hero{padding:22px 18px 20px;text-align:center}
.big{font-size:64px;line-height:1;font-weight:250;letter-spacing:-.02em;font-variant-numeric:tabular-nums}
.pre{display:grid;grid-template-columns:repeat(4,1fr);gap:8px}
.pre .btn{padding:0;font-variant-numeric:tabular-nums}
.nets{display:flex;flex-direction:column}
.net{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:13px 16px;min-height:52px;border:0;background:none;color:var(--text);text-align:left;cursor:pointer;width:100%}
.net+.net{border-top:1px solid var(--line)}.net:hover{background:var(--raised)}
.bars{display:inline-flex;align-items:flex-end;gap:2px;height:14px}.bars i{width:3px;background:var(--line);border-radius:1px}.bars i.on{background:var(--text)}
.empty{padding:18px 16px;color:var(--dim);text-align:center;font-size:14px}
#toast{position:fixed;z-index:9;left:50%;bottom:calc(var(--nav) + 18px + env(safe-area-inset-bottom));transform:translate(-50%,24px);opacity:0;pointer-events:none;padding:10px 18px;border-radius:99px;background:var(--raised);border:1px solid var(--line);box-shadow:0 8px 30px #0008;font-size:14px;transition:.25s}
#toast.on{transform:translate(-50%,0);opacity:1}
#off{display:none;margin:0 0 16px;padding:10px 14px;border-radius:12px;background:color-mix(in srgb,var(--warn) 14%,var(--surface));border:1px solid color-mix(in srgb,var(--warn) 40%,var(--line));color:var(--warn);font-size:13.5px}
@media(min-width:860px){
 :root{--nav:0px}
 nav{top:0;bottom:auto;right:auto;width:220px;height:100vh;flex-direction:column;padding:22px 12px;border-top:0;border-right:1px solid var(--line);gap:2px}
 nav .brand{display:flex;align-items:center;gap:10px;padding:4px 10px 22px;font-weight:650;font-size:16px}
 nav .brand i{width:26px;height:26px;border-radius:50%;background:radial-gradient(circle at 35% 30%,#fff7,transparent 42%),var(--acc);box-shadow:0 0 18px -3px var(--acc)}
 nav a{flex:none;flex-direction:row;gap:12px;padding:11px 12px;font-size:14px}
 main{margin-left:max(220px,calc(50vw - 310px + 110px));margin-right:auto;padding-bottom:60px}
 #toast{bottom:24px}
}
@media(prefers-reduced-motion:reduce){*{transition:none!important}}
</style></head><body><div class="app"><nav id="nav" aria-label="Sections"></nav><main>
<div id="off" role="status">Can't reach the timer. Check it's on and Wi-Fi is enabled.</div>
)HTML";

static const char WEB_TAIL[] PROGMEM = R"HTML(</main></div><div id="toast" role="status"></div>
<script>
const $=(s,r=document)=>r.querySelector(s),$$=(s,r=document)=>[...r.querySelectorAll(s)];
const PAGES=[["/","Timer","M6 3h12M6 21h12M7 3c0 5 5 6 5 9s-5 4-5 9M17 3c0 5-5 6-5 9s5 4 5 9"],["/look","Look","M12 3s6 6.2 6 10.5a6 6 0 0 1-12 0C6 9.2 12 3 12 3z"],["/device","Device","M4 7h9M17 7h3M4 17h3M11 17h9M15 5v4M9 15v4"],["/power","Power","M3 8h15a2 2 0 0 1 2 2v4a2 2 0 0 1-2 2H3zM22 11v2M11 10l-2.5 3.5h3L9 17"],["/network","Wi-Fi","M2 9a15 15 0 0 1 20 0M5 12.5a10 10 0 0 1 14 0M8.5 16a5 5 0 0 1 7 0M12 19.5v.01"],["/time","Time","M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18zM12 7v5l3 2"]];
const FLOAT_COL=["","#f7c81e","#e8621a","#5a3a22","#4dbf7e","#a8693a","#f4f6f8","#ff6f5e","#1f2f4a","#f2689c"],SWIM_COL=["","#ff8c2e","#72879d","#f7c81e","#da8cf2"];
let S={},ST={},T={},fails=0;
function buildNav(){const p=location.pathname;$('#nav').innerHTML='<div class="brand"><i></i>Licwid</div>'+PAGES.map(([h,n,d])=>`<a href="${h}"${h==p?' aria-current="page"':''}><svg viewBox="0 0 24 24" aria-hidden="true"><path d="${d}"/></svg>${n}</a>`).join('')}
function toast(m){const e=$('#toast');e.textContent=m;e.classList.add('on');clearTimeout(T.toast);T.toast=setTimeout(()=>e.classList.remove('on'),1900)}
async function api(path,body){const r=await fetch(path,body?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}:{});if(!r.ok)throw new Error(await r.text()||r.status);return r.json()}
function save(patch,quiet){const k=Object.keys(patch)[0];clearTimeout(T[k]);T[k]=setTimeout(async()=>{try{S=await api('/api/settings',patch);ST=S.status||ST;if(!quiet)toast('Saved');accent();window.onSettings&&onSettings()}catch(e){toast('Could not save')}},quiet?160:120)}
function set(el,v){if(el&&document.activeElement!==el){if(el.type=='checkbox')el.checked=!!v;else el.value=v}}
function accent(){if(S.accent)document.documentElement.style.setProperty('--acc',S.accent)}
const pad=n=>String(n).padStart(2,'0'),fmt=s=>pad(Math.floor(s/60))+':'+pad(s%60);
const NET={off:['Wi-Fi off',''],sleeping:['Wi-Fi asleep','warn'],setup:['Setup mode','warn'],connecting:['Connecting','warn'],connected:['Online','on']};
function chip(){const n=NET[ST.net]||NET.off,b=ST.battery>=0?` · ${ST.battery}%${ST.charging?' +':''}`:'';const c=$('#chip');if(c){c.className='chip '+n[1];c.innerHTML='<i></i>'+n[0]+b}}
async function poll(){try{ST=await api('/api/status');fails=0;$('#off').style.display='none';chip();window.onStatus&&onStatus()}catch(e){if(++fails>2)$('#off').style.display='block'}setTimeout(poll,window.POLL||2500)}
async function boot(){buildNav();try{S=await api('/api/settings');ST=S.status;accent();chip();window.init&&init();window.onStatus&&onStatus()}catch(e){$('#off').style.display='block'}poll()}
function seg(el,opts,get,on){el.innerHTML='';opts.forEach(([v,l])=>{const b=document.createElement('button');b.textContent=l;b.setAttribute('aria-pressed',String(get()==v));b.onclick=()=>{on(v);$$('button',el).forEach(x=>x.setAttribute('aria-pressed',String(x===b)))};el.appendChild(b)})}
function esc(s){return s.replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
</script>
)HTML";

static const char PAGE_TIMER_BODY[] PROGMEM = R"HTML(<header class="top"><div><h1>Timer</h1><p class="lede">Start, pause or stop the countdown from here.</p></div><span class="chip" id="chip"><i></i>…</span></header>
<div class="card hero"><div class="big" id="remain">--:--</div><div class="lede" id="state" style="margin:6px auto 16px">Idle</div>
<div class="btns" style="justify-content:center"><button class="btn" id="pause">Pause</button><button class="btn ghost" id="stop">Stop</button></div></div>
<h2>Quick start</h2><div class="pre" id="quick"></div>
<h2>Custom</h2><div class="card"><div class="row"><div class="t"><b>Length</b></div><div class="btns" style="flex-wrap:nowrap;align-items:center"><input type="number" id="cMin" min="0" max="99" value="3" aria-label="Minutes"> : <input type="number" id="cSec" min="0" max="59" value="0" aria-label="Seconds"><button class="btn" id="cGo">Start</button></div></div></div>
<h2>Preset buttons</h2><div class="card"><div class="row col"><span class="hint" style="margin:0">Minutes shown on the four quick buttons on the device.</span><div class="pre" id="presets"></div></div></div>
)HTML";
static const char PAGE_TIMER_JS[] PROGMEM = R"HTML(<script>
window.POLL=1000;
function timer(action,seconds){api('/api/timer',{action,seconds}).then(s=>{ST=s;onStatus()}).catch(e=>toast(e.message))}
function init(){onSettings()}
function onSettings(){const q=$('#quick');q.innerHTML='';S.presets.forEach(s=>{const b=document.createElement('button');b.className='btn ghost';b.textContent=s%60?fmt(s):s/60+' min';b.onclick=()=>timer('start',s);q.appendChild(b)});
 const p=$('#presets');if(document.activeElement&&p.contains(document.activeElement))return;p.innerHTML='';S.presets.forEach((v,i)=>{const n=document.createElement('input');n.type='number';n.min=1;n.max=99;n.step='any';n.style.width='100%';n.value=+(v/60).toFixed(2);n.setAttribute('aria-label','Preset '+(i+1)+' minutes');n.onchange=()=>{const a=[...S.presets];a[i]=Math.max(1,Math.round(parseFloat(n.value||1)*60));save({presets:a})};p.appendChild(n)})}
function onStatus(){const idle=ST.timer=='idle';$('#remain').textContent=idle?'--:--':fmt(ST.remaining);$('#state').textContent={idle:'Ready',running:'Counting down',paused:'Paused',done:"Time's up"}[ST.timer]||ST.timer;$('#pause').textContent=ST.timer=='paused'?'Resume':'Pause';$('#pause').disabled=idle||ST.timer=='done';$('#stop').disabled=idle}
$('#pause').onclick=()=>timer('pause');$('#stop').onclick=()=>timer('stop');
$('#cGo').onclick=()=>{const s=(+$('#cMin').value||0)*60+(+$('#cSec').value||0);if(s>0)timer('start',s)};
boot();
</script></body></html>)HTML";

static const char PAGE_LOOK_BODY[] PROGMEM = R"HTML(<header class="top"><div><h1>Look</h1><p class="lede">Colours for the liquid, and something to float or swim in it.</p></div><span class="chip" id="chip"><i></i>…</span></header>
<h2>Theme</h2><div class="card"><div class="themes" id="themes"></div>
<div class="row"><b>Background</b><input type="color" id="bg" aria-label="Background colour"></div><div class="row"><b>Liquid</b><input type="color" id="liquid" aria-label="Liquid colour"></div><div class="row"><b>Accent</b><input type="color" id="accent" aria-label="Accent colour"></div></div>
<h2>On the surface</h2><div class="card"><div class="tiles" id="floaters"></div></div>
<p class="note">Floats on the waves and rocks with them as the water rises.</p>
<h2>Below the surface</h2><div class="card"><div class="tiles" id="swimmers"></div></div>
<p class="note">Swims through the liquid. Pick one of each, or none.</p>
)HTML";
static const char PAGE_LOOK_JS[] PROGMEM = R"HTML(<script>
function tiles(el,names,cols,key){el.innerHTML='';names.forEach((n,i)=>{const b=document.createElement('button');b.className='tile';b.setAttribute('aria-pressed',String(S[key]==i));b.innerHTML=(i?`<i style="background:${cols[i]}"></i>`:'<i style="background:transparent;box-shadow:inset 0 0 0 1.5px var(--dim)"></i>')+esc(n);b.onclick=()=>save({[key]:i});el.appendChild(b)})}
function onSettings(){['bg','liquid','accent'].forEach(k=>set($('#'+k),S[k]));
 const t=$('#themes');t.innerHTML='';S.themes.forEach(x=>{const b=document.createElement('button');b.className='theme';b.setAttribute('aria-pressed',String(x.name==S.themeName));b.innerHTML=`<i style="background:linear-gradient(180deg,${x.bg} 0 38%,${x.liquid} 38% 100%)"></i>${esc(x.name)}`;b.onclick=()=>save({themeName:x.name,bg:x.bg,liquid:x.liquid,accent:x.accent});t.appendChild(b)});
 tiles($('#floaters'),S.floaters,FLOAT_COL,'floater');tiles($('#swimmers'),S.swimmers,SWIM_COL,'swimmer')}
function init(){onSettings();['bg','liquid','accent'].forEach(k=>$('#'+k).oninput=e=>save({[k]:e.target.value,themeName:'Custom'},true))}
boot();
</script></body></html>)HTML";

static const char PAGE_DEVICE_BODY[] PROGMEM = R"HTML(<header class="top"><div><h1>Device</h1><p class="lede">Screen, sound and child lock.</p></div><span class="chip" id="chip"><i></i>…</span></header>
<h2>Display</h2><div class="card">
<div class="row"><b>Brightness</b><input type="range" id="brightness" min="5" max="255" aria-label="Brightness"><span class="val" id="briVal"></span></div>
<div class="row"><b>24-hour clock</b><label class="sw"><input type="checkbox" id="clock24h" role="switch"><i></i></label></div>
<div class="row col"><b>Battery shown as</b><div class="seg" id="batStyle"></div></div></div>
<h2>Sound</h2><div class="card">
<div class="row"><b>Alarm sound</b><label class="sw"><input type="checkbox" id="sound" role="switch"><i></i></label></div>
<div class="row"><b>Volume</b><input type="range" id="volume" min="0" max="100" aria-label="Volume"><span class="val" id="volVal"></span></div>
<div class="row"><div class="t"><b>Alarm length</b><span class="hint">Seconds of sound and screen flash</span></div><input type="number" id="alarmSecs" min="1" max="60"></div>
<div class="row"><span></span><button class="btn ghost" id="test">Play test alarm</button></div></div>
<h2>Child lock</h2><div class="card">
<div class="row"><div class="t"><b>Lock</b><span class="hint">A running timer can't be paused or stopped, and on-device settings need the PIN. Hold the padlock on the timer to enter it.</span></div><label class="sw"><input type="checkbox" id="childLock" role="switch"><i></i></label></div>
<div class="row col"><div class="btns" style="flex-wrap:nowrap"><input type="password" id="pin" inputmode="numeric" maxlength="4" placeholder="4-digit PIN" autocomplete="off" aria-label="PIN"><button class="btn ghost" id="savePin">Save PIN</button></div><span class="hint" id="pinState" style="margin:0"></span></div></div>
<h2>Firmware update</h2><div class="card">
<div class="row col"><b>Firmware file</b><input type="file" id="fw" accept=".bin"></div>
<div class="row col"><b>Update code</b><input type="text" id="code" maxlength="8" autocomplete="off" autocapitalize="off" spellcheck="false" aria-label="Update code"><span class="hint" style="margin:0">Shown on the timer: tap the status bar, then Settings, Wi-Fi.</span></div>
<div class="row"><span class="hint" id="fwState" role="status" style="margin:0"></span><button class="btn" id="install">Install</button></div></div>
<h2>Restart</h2><div class="card"><div class="row"><div class="t"><b>Restart the timer</b><span class="hint">Stops any running timer.</span></div><button class="btn danger" id="reboot">Restart</button></div></div>
)HTML";
static const char PAGE_DEVICE_JS[] PROGMEM = R"HTML(<script>
function onSettings(){const s=S;set($('#brightness'),s.brightness);$('#briVal').textContent=Math.round(s.brightness/2.55)+'%';set($('#clock24h'),s.clock24h);set($('#sound'),s.sound);set($('#volume'),s.volume);$('#volVal').textContent=s.volume+'%';set($('#alarmSecs'),s.alarmSecs);set($('#childLock'),s.childLock);$('#pinState').textContent=s.hasPin?'A PIN is set.':'No PIN yet. Set one before turning the lock on.'}
function init(){onSettings();
 seg($('#batStyle'),[[0,'Icon'],[1,'Percentage']],()=>S.batteryPercent?1:0,v=>save({batteryPercent:v==1}));
 $('#brightness').oninput=e=>{$('#briVal').textContent=Math.round(e.target.value/2.55)+'%';save({brightness:+e.target.value},true)};
 $('#clock24h').onchange=e=>save({clock24h:e.target.checked});$('#sound').onchange=e=>save({sound:e.target.checked});
 $('#volume').oninput=e=>{$('#volVal').textContent=e.target.value+'%';save({volume:+e.target.value},true)};
 $('#alarmSecs').onchange=e=>save({alarmSecs:+e.target.value});
 $('#childLock').onchange=e=>{const v=$('#pin').value;if(e.target.checked&&!S.hasPin&&!/^\d{4}$/.test(v)){e.target.checked=false;toast('Set a 4-digit PIN first');return}const b={childLock:e.target.checked};if(/^\d{4}$/.test(v))b.pin=v;save(b)};
 $('#savePin').onclick=()=>{const p=$('#pin').value;if(!/^\d{4}$/.test(p)){toast('PIN must be 4 digits');return}save({pin:p});$('#pin').value=''};
 $('#test').onclick=()=>api('/api/alarm-test',{}).then(()=>toast('Playing…'));
 $('#install').onclick=()=>{const f=$('#fw').files[0],c=$('#code').value.trim().toLowerCase(),s=$('#fwState'),b=$('#install');if(!f||!c){toast('Choose a file and enter the code');return}
  const x=new XMLHttpRequest(),d=new FormData();d.append('firmware',f);b.disabled=true;
  x.upload.onprogress=e=>s.textContent='Uploading '+Math.round(e.loaded/e.total*100)+'%';
  x.onload=()=>{b.disabled=false;s.textContent=x.responseText};x.onerror=()=>{b.disabled=false;s.textContent='Connection lost'};
  x.open('POST','/api/update');x.setRequestHeader('X-Update-Code',c);x.send(d)};
 $('#reboot').onclick=()=>{if(confirm('Restart the timer?'))api('/api/reboot',{}).catch(()=>{}).then(()=>toast('Restarting…'))}}
boot();
</script></body></html>)HTML";

static const char PAGE_POWER_BODY[] PROGMEM = R"HTML(<header class="top"><div><h1>Power</h1><p class="lede">Choose how hard the timer works to make its battery last.</p></div><span class="chip" id="chip"><i></i>…</span></header>
<div class="card"><div class="row col"><div style="display:flex;justify-content:space-between;gap:12px"><b id="batText">Battery</b><span class="val" id="batSub"></span></div><div class="gauge" id="gauge"><i></i></div></div></div>
<h2>Mode</h2><div class="modes" id="modes"></div><p class="note" id="forced"></p>
<div class="card" style="margin-top:12px"><div class="row"><div class="t"><b>Auto battery saver</b><span class="hint">Switch to Battery saver at 20% and Ultra at 8% when not charging.</span></div><label class="sw"><input type="checkbox" id="autoSaver" role="switch"><i></i></label></div></div>
<h2>Screen timeouts</h2><div class="card">
<div class="row"><div class="t"><b>Dim after</b><span class="hint">Seconds idle. 0 = never</span></div><input type="number" id="dimSecs" min="0" max="3600"></div>
<div class="row"><div class="t"><b>Screen off after</b><span class="hint">Seconds idle, when no timer is running. 0 = never</span></div><input type="number" id="offSecs" min="0" max="7200"></div>
<div class="row"><div class="t"><b>Deep sleep after screen off</b><span class="hint">Seconds. Touch or BOOT wakes it. 0 = never</span></div><input type="number" id="sleepSecs" min="0" max="7200"></div></div>
<p class="note">Battery saver and Ultra also shorten these. Whichever is shorter wins.</p>
)HTML";
static const char PAGE_POWER_JS[] PROGMEM = R"HTML(<script>
const MODES=[["Normal","Full speed, brightness and animation.","240 MHz · 33 fps · 100% brightness"],["Battery saver","Slower animation, dimmer screen and Wi-Fi that naps when unused.","160 MHz · 20 fps · 70% brightness"],["Ultra low power","Screen switches off while timing, Wi-Fi sleeps, darker liquid. Tap to peek.","80 MHz · 9 fps · 35% brightness"]];
function onSettings(){const m=$('#modes');m.innerHTML='';MODES.forEach((x,i)=>{const b=document.createElement('button');b.className='mode';b.setAttribute('aria-pressed',String(S.powerMode==i));b.innerHTML=`<b>${x[0]}</b><span>${x[1]}</span><small>${x[2]}</small>`;b.onclick=()=>save({powerMode:i});m.appendChild(b)});
 set($('#autoSaver'),S.autoSaver);['dimSecs','offSecs','sleepSecs'].forEach(k=>set($('#'+k),S[k]));onStatus()}
function onStatus(){if(!S.powerMode&&S.powerMode!==0)return;const b=ST.battery;$('#batText').textContent=b>=0?`Battery ${b}%`:'No battery detected';$('#batSub').textContent=ST.charging?'Charging':ST.usb?'On USB':'On battery';const g=$('#gauge');g.className='gauge'+(b>=0&&b<=20?' low':'');$('i',g).style.width=Math.max(0,b)+'%';
 $('#forced').textContent=ST.mode!=S.powerMode?`Auto saver is holding the timer in ${MODES[ST.mode][0]} while the battery is low.`:'';$('#forced').className='note'+(ST.mode!=S.powerMode?' warn':'')}
function init(){onSettings();$('#autoSaver').onchange=e=>save({autoSaver:e.target.checked});['dimSecs','offSecs','sleepSecs'].forEach(k=>$('#'+k).onchange=e=>save({[k]:Math.max(0,+e.target.value||0)}))}
boot();
</script></body></html>)HTML";

static const char PAGE_NET_BODY[] PROGMEM = R"HTML(<header class="top"><div><h1>Wi-Fi</h1><p class="lede">Turn the radio off to save battery, or join a network.</p></div><span class="chip" id="chip"><i></i>…</span></header>
<div class="card"><div class="row"><div class="t"><b>Wi-Fi</b><span class="hint" id="wifiState"></span></div><label class="sw"><input type="checkbox" id="netEnabled" role="switch"><i></i></label></div></div>
<p class="note">When Wi-Fi is off this page can't be reached. Turn it back on from the timer: tap the status bar, then Settings, Wi-Fi.</p>
<div id="when">
<h2>Networks</h2><div class="card"><div class="nets" id="nets"><div class="empty">Scanning…</div></div><div class="row"><span></span><button class="btn ghost" id="scan">Scan again</button></div></div>
<h2>Join</h2><div class="card">
<div class="row col"><b>Network name</b><input type="text" id="ssid" autocomplete="off" autocapitalize="off" spellcheck="false"></div>
<div class="row col"><b>Password</b><div class="btns" style="flex-wrap:nowrap"><input type="password" id="pass" placeholder="Unchanged" autocomplete="off"><button class="btn ghost" id="showPass" type="button">Show</button></div></div>
<div class="row col"><b>Hostname</b><input type="text" id="hostname" autocapitalize="off" spellcheck="false"><span class="hint" style="margin:0">Reach the timer at <span id="hostEx"></span>.local</span></div>
<div class="row"><span class="hint" id="addr" style="margin:0"></span><button class="btn" id="connect">Save &amp; connect</button></div></div>
</div>
)HTML";
static const char PAGE_NET_JS[] PROGMEM = R"HTML(<script>
function onSettings(){set($('#netEnabled'),S.netEnabled);set($('#ssid'),S.ssid);set($('#hostname'),S.hostname);$('#hostEx').textContent=S.hostname;$('#when').style.display=S.netEnabled?'':'none'}
function onStatus(){const st=ST;$('#wifiState').textContent=({off:'Off',sleeping:'Asleep to save power. Touch the timer to wake it.',setup:'Setup network: '+(st.ap||''),connecting:'Connecting…',connected:'Connected to '+(S.ssid||'')+' ('+st.rssi+' dBm)'})[st.net]||'';$('#addr').textContent=st.connected?'http://'+st.ip:''}
const bars=r=>{const n=r>-55?4:r>-65?3:r>-75?2:1;return '<span class="bars" aria-label="signal '+n+' of 4">'+[1,2,3,4].map(i=>`<i class="${i<=n?'on':''}" style="height:${3+i*3}px"></i>`).join('')+'</span>'};
async function scan(refresh){const b=$('#scan');b.disabled=true;b.textContent='Scanning…';try{for(let i=0;i<20;i++){const r=await api('/api/scan'+(refresh&&i==0?'?refresh=1':''));if(r.networks){const l=$('#nets');l.innerHTML=r.networks.length?'':'<div class="empty">No networks found.</div>';r.networks.sort((a,c)=>c.rssi-a.rssi).forEach(n=>{const d=document.createElement('button');d.className='net';d.innerHTML=`<span>${esc(n.ssid)}</span><span style="display:flex;gap:10px;align-items:center;color:var(--dim)">${n.secure?'Secured':'Open'} ${bars(n.rssi)}</span>`;d.onclick=()=>{$('#ssid').value=n.ssid;toast('Selected '+n.ssid)};l.appendChild(d)});if(!r.scanning)break}await new Promise(r=>setTimeout(r,700))}}catch(e){}b.disabled=false;b.textContent='Scan again'}
function init(){onSettings();
 $('#netEnabled').onchange=e=>{if(!e.target.checked&&!confirm('Turn Wi-Fi off? This page will stop working until you turn it back on at the timer.')){e.target.checked=true;return}save({netEnabled:e.target.checked})};
 $('#scan').onclick=()=>scan(true);$('#showPass').onclick=e=>{const p=$('#pass');p.type=p.type=='password'?'text':'password';e.target.textContent=p.type=='password'?'Show':'Hide'};
 $('#connect').onclick=async()=>{const b={ssid:$('#ssid').value.trim(),hostname:$('#hostname').value.trim()};if($('#pass').value)b.pass=$('#pass').value;try{S=await api('/api/settings',b);toast('Connecting. The timer may get a new address.');$('#pass').value=''}catch(e){toast(e.message)}};
 if(S.netEnabled)scan(true)}
boot();
</script></body></html>)HTML";

static const char PAGE_TIME_BODY[] PROGMEM = R"HTML(<header class="top"><div><h1>Time</h1><p class="lede">Time zone and clock source for the status bar.</p></div><span class="chip" id="chip"><i></i>…</span></header>
<div class="card hero"><div class="big" style="font-size:44px" id="devTime">–</div><div class="lede" style="margin:6px auto 0" id="devDate"></div></div>
<h2>Zone</h2><div class="card"><div class="row col"><b>Time zone</b><select id="tz"></select></div><div class="row col"><b>NTP server</b><input type="text" id="ntp" autocapitalize="off" spellcheck="false"></div></div>
<h2>Set the time</h2><div class="card"><div class="row"><div class="t"><b>Use this device's time</b><span class="hint">Copies your phone or computer clock.</span></div><button class="btn" id="syncBrowser">Sync</button></div>
<div class="row col"><b>Manual</b><div class="btns" style="flex-wrap:nowrap"><input type="datetime-local" id="manual" step="1"><button class="btn ghost" id="setManual">Set</button></div></div></div>
)HTML";
static const char PAGE_TIME_JS[] PROGMEM = R"HTML(<script>
const TZ=[["Europe/London","GMT0BST,M3.5.0/1,M10.5.0"],["Europe/Dublin","IST-1GMT0,M10.5.0,M3.5.0/1"],["Europe/Lisbon","WET0WEST,M3.5.0/1,M10.5.0"],["Europe/Paris","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Berlin","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Madrid","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Rome","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Amsterdam","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Stockholm","CET-1CEST,M3.5.0,M10.5.0/3"],["Europe/Athens","EET-2EEST,M3.5.0/3,M10.5.0/4"],["Europe/Helsinki","EET-2EEST,M3.5.0/3,M10.5.0/4"],["Europe/Istanbul","<+03>-3"],["Europe/Moscow","MSK-3"],["Africa/Johannesburg","SAST-2"],["Africa/Lagos","WAT-1"],["Africa/Cairo","EET-2EEST,M4.5.5/0,M10.5.4/24"],["Asia/Dubai","<+04>-4"],["Asia/Karachi","PKT-5"],["Asia/Kolkata","IST-5:30"],["Asia/Bangkok","<+07>-7"],["Asia/Singapore","<+08>-8"],["Asia/Hong_Kong","HKT-8"],["Asia/Shanghai","CST-8"],["Asia/Tokyo","JST-9"],["Asia/Seoul","KST-9"],["Australia/Perth","AWST-8"],["Australia/Adelaide","ACST-9:30ACDT,M10.1.0,M4.1.0/3"],["Australia/Brisbane","AEST-10"],["Australia/Sydney","AEST-10AEDT,M10.1.0,M4.1.0/3"],["Pacific/Auckland","NZST-12NZDT,M9.5.0,M4.1.0/3"],["Pacific/Honolulu","HST10"],["America/Anchorage","AKST9AKDT,M3.2.0,M11.1.0"],["America/Los_Angeles","PST8PDT,M3.2.0,M11.1.0"],["America/Denver","MST7MDT,M3.2.0,M11.1.0"],["America/Phoenix","MST7"],["America/Chicago","CST6CDT,M3.2.0,M11.1.0"],["America/New_York","EST5EDT,M3.2.0,M11.1.0"],["America/Halifax","AST4ADT,M3.2.0,M11.1.0"],["America/St_Johns","NST3:30NDT,M3.2.0,M11.1.0"],["America/Mexico_City","CST6"],["America/Bogota","<-05>5"],["America/Sao_Paulo","<-03>3"],["America/Buenos_Aires","<-03>3"],["UTC","UTC0"]];
function onSettings(){const sel=$('#tz');if(document.activeElement!==sel){sel.innerHTML='';let f=false;TZ.forEach(([n])=>{const o=new Option(n.replace('_',' '),n);if(n==S.tzName){o.selected=true;f=true}sel.add(o)});if(!f){const o=new Option(S.tzName||S.tz,S.tzName);o.selected=true;sel.add(o)}}set($('#ntp'),S.ntp)}
function onStatus(){const d=new Date(ST.time*1000);$('#devTime').textContent=ST.timeValid?d.toLocaleTimeString([], {hour:'2-digit',minute:'2-digit',second:'2-digit'}):'Not set';$('#devDate').textContent=ST.timeValid?d.toLocaleDateString([], {weekday:'long',day:'numeric',month:'long',year:'numeric'}):'Sync below or connect to Wi-Fi'}
async function setT(e){try{ST=await api('/api/time',{epoch:e});onStatus();toast('Time set')}catch(x){toast(x.message)}}
function init(){onSettings();$('#tz').onchange=e=>{const z=TZ.find(t=>t[0]==e.target.value);if(z)save({tz:z[1],tzName:z[0]})};$('#ntp').onchange=e=>save({ntp:e.target.value});
 $('#syncBrowser').onclick=()=>setT(Math.floor(Date.now()/1000));$('#setManual').onclick=()=>{const v=$('#manual').value;if(v)setT(Math.floor(new Date(v).getTime()/1000))}}
boot();
</script></body></html>)HTML";
