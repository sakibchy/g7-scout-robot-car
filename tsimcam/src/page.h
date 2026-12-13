#pragma once
// Control page served at "/". Plain HTML/CSS/JS, no external resources (works offline on the car's AP).
// Phone-first: video with HUD, mode bar, 8-way drive pad, telemetry, colour tuning, and an
// E-STOP that is always on screen. Talks to /cmd (10 Hz), /config, /mask.bmp and :81/stream.
static const char PAGE_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="theme-color" content="#0d1014">
<title>G7 RoboCar</title>
<style>
:root{--bg:#0d1014;--card:#161b22;--card2:#1d232c;--line:#2a313b;--fg:#e8ebf0;--mute:#8a94a3;
--acc:#3b82f6;--ok:#22c55e;--bad:#ef4444;--warn:#f59e0b;--r:14px}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
body{padding-bottom:calc(84px + env(safe-area-inset-bottom))}
header{position:sticky;top:0;z-index:5;display:flex;align-items:center;justify-content:space-between;gap:8px;
padding:10px 12px;background:rgba(13,16,20,.92);backdrop-filter:blur(8px);border-bottom:1px solid var(--line)}
h1{font-size:17px;margin:0;font-weight:700;letter-spacing:.2px}h1 span{color:var(--acc)}
.pills{display:flex;gap:6px;flex-wrap:wrap;justify-content:flex-end}
.pill{display:inline-flex;align-items:center;gap:5px;padding:3px 9px;border-radius:99px;background:var(--card2);color:var(--mute);font-size:12px;white-space:nowrap}
.pill::before{content:"";width:7px;height:7px;border-radius:50%;background:#555e6b}
.pill.ok{color:var(--fg)}.pill.ok::before{background:var(--ok)}
.pill.bad{color:var(--fg)}.pill.bad::before{background:var(--bad)}
.pill.warn::before{background:var(--warn)}
main{max-width:1100px;margin:auto;padding:12px;display:grid;gap:12px}
@media(min-width:900px){main{grid-template-columns:1.25fr 1fr;align-items:start}.left,.right{display:grid;gap:12px}}
@media(max-width:899px){.left,.right{display:contents}#cVideo{order:1}#cMode{order:2}#cDrive{order:3}#cStatus{order:4}#tuneBox{order:5}}
@media(pointer:coarse){.kbd{display:none}}
.card{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:12px}
.card h2{font-size:13px;font-weight:600;color:var(--mute);margin:0 0 10px;text-transform:uppercase;letter-spacing:.6px;display:flex;justify-content:space-between;align-items:center}
.view{position:relative;width:100%;aspect-ratio:4/3;background:#000;border-radius:10px;overflow:hidden}
.view img,.view canvas{position:absolute;inset:0;width:100%;height:100%;object-fit:fill}
#mask{image-rendering:pixelated}
.hud{position:absolute;padding:3px 8px;border-radius:8px;background:rgba(0,0,0,.55);font-size:12px;font-weight:600;pointer-events:none}
.tl{top:8px;left:8px}.tr{top:8px;right:8px}.bl{bottom:8px;left:8px}.br{bottom:8px;right:8px}
.live::before{content:"";display:inline-block;width:7px;height:7px;border-radius:50%;background:var(--bad);margin-right:5px;vertical-align:1px}
.nosig{position:absolute;inset:0;background:#000;display:flex;align-items:center;justify-content:center;color:var(--mute);font-size:14px}
.alerts{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px;min-height:0}
.alert{padding:5px 10px;border-radius:8px;font-size:13px;font-weight:600;background:#3a1d1d;color:#fecaca;border:1px solid #7f1d1d}
.alert.w{background:#3a2e12;color:#fde68a;border-color:#92400e}
.tools{display:flex;gap:8px;margin-top:8px}
button{font:inherit;color:var(--fg);background:var(--card2);border:1px solid var(--line);border-radius:10px;padding:10px 12px;
cursor:pointer;touch-action:manipulation;user-select:none;-webkit-user-select:none;transition:background .12s,border-color .12s,transform .06s}
button:active{transform:scale(.97)}
button.sm{padding:6px 12px;font-size:13px}
a.btn{font-size:13px;color:var(--fg);text-decoration:none;padding:6px 12px;border:1px solid var(--line);border-radius:10px;background:var(--card2)}
.modes{display:grid;grid-template-columns:repeat(5,1fr);gap:6px}
.modes button{padding:10px 2px;font-size:13px;font-weight:600;display:flex;flex-direction:column;align-items:center;gap:2px}
.modes button i{font-style:normal;font-size:18px;line-height:1}
.modes button.on{background:var(--acc);border-color:var(--acc)}
.modes button.pend{border-color:var(--acc);animation:pulse 1s infinite}
@keyframes pulse{50%{border-color:var(--line)}}
#mInfo{display:block;margin-top:8px}
.drive{display:grid;grid-template-columns:auto 1fr;gap:14px;align-items:center;position:relative}
@media(max-width:420px){.drive{grid-template-columns:1fr;justify-items:center}}
.pad{display:grid;grid-template-columns:repeat(3,68px);grid-template-rows:repeat(3,68px);gap:6px;touch-action:none;transition:opacity .2s}
.pad button{padding:0;font-size:22px;touch-action:none}
.pad button.dg{font-size:18px;color:var(--mute)}
.pad button.on{background:var(--acc);border-color:var(--acc);color:#fff}
.pad button.stop{color:var(--bad)}
.pad.dim{opacity:.4}
.side{display:grid;gap:10px;width:100%}
.hint{font-size:13px;color:var(--mute)}
.hint b{color:var(--warn)}
label.sl{display:grid;grid-template-columns:72px 1fr 44px;gap:10px;align-items:center;color:var(--mute);font-size:14px}
label.sl span{text-align:right;color:var(--fg);font-variant-numeric:tabular-nums}
input[type=range]{width:100%;accent-color:var(--acc);height:28px}
.stats{display:grid;grid-template-columns:repeat(auto-fill,minmax(110px,1fr));gap:8px}
.stat{background:var(--card2);border-radius:10px;padding:8px 10px}
.stat small{display:block;color:var(--mute);font-size:11px;text-transform:uppercase;letter-spacing:.5px}
.stat b{font-size:17px;font-variant-numeric:tabular-nums}
.bar{height:5px;border-radius:3px;background:#2a313b;margin-top:5px;overflow:hidden}.bar i{display:block;height:100%;background:var(--ok);width:0}
details.card summary{cursor:pointer;list-style:none;font-size:13px;font-weight:600;color:var(--mute);text-transform:uppercase;letter-spacing:.6px;display:flex;justify-content:space-between}
details.card summary::-webkit-details-marker{display:none}
details.card summary::after{content:"\25BE";transition:transform .2s}
details[open].card summary::after{transform:rotate(180deg)}
.presets{display:flex;gap:6px;flex-wrap:wrap;margin:12px 0 10px}
.presets button{padding:6px 10px;font-size:13px;display:inline-flex;align-items:center;gap:6px}
.presets button i{width:12px;height:12px;border-radius:50%;display:inline-block}
.hue{position:relative;height:16px;border-radius:8px;margin:4px 0 12px;
background:linear-gradient(90deg,#f00,#ff0 16.7%,#0f0 33.3%,#0ff 50%,#00f 66.7%,#f0f 83.3%,#f00)}
.hue .sel{position:absolute;top:-3px;bottom:-3px;border:2px solid #fff;border-radius:6px;box-shadow:0 0 0 2px rgba(0,0,0,.5)}
.tune{display:grid;gap:8px}
.checks{display:flex;gap:14px;flex-wrap:wrap;margin-top:4px}
.checks label{display:flex;gap:6px;align-items:center;color:var(--mute);font-size:14px}
.checks input{width:18px;height:18px;accent-color:var(--acc)}
.foot{font-size:12px;color:var(--mute);margin-top:8px}
#estop{position:fixed;left:12px;right:12px;bottom:calc(12px + env(safe-area-inset-bottom));z-index:9;max-width:1076px;margin:auto;
padding:16px;font-size:18px;font-weight:800;letter-spacing:1px;background:var(--bad);border-color:#b91c1c;color:#fff;border-radius:16px;
box-shadow:0 6px 24px rgba(239,68,68,.35)}
#estop.on{background:var(--warn);border-color:#b45309;color:#111;box-shadow:0 6px 24px rgba(245,158,11,.35);animation:blink 1s infinite}
@keyframes blink{50%{filter:brightness(1.15)}}
</style></head><body>
<header>
  <h1>G7 <span>RoboCar</span></h1>
  <div class="pills"><span id="cLink" class="pill">offline</span><span id="cStm" class="pill">STM32</span><span id="cTgt" class="pill">target</span></div>
</header>
<main>
<div class="left">
  <section class="card" id="cVideo">
    <div class="view">
      <img id="cam" alt=""><img id="mask" alt="" hidden>
      <canvas id="ov" width="160" height="120"></canvas>
      <div class="nosig" id="nosig">Connecting to camera&hellip;</div>
      <div class="hud tl" id="hMode">--</div>
      <div class="hud tr live" id="hFps">-- fps</div>
      <div class="hud bl" id="hTgt">no target</div>
      <div class="hud br" id="hDist">-- cm</div>
    </div>
    <div class="alerts" id="alerts"></div>
    <div class="tools">
      <button class="sm" id="bMask">Show mask</button>
      <a class="btn" href="/capture.jpg" target="_blank">Snapshot</a>
    </div>
  </section>

  <section class="card" id="cStatus">
    <h2>Status</h2>
    <div class="stats">
      <div class="stat"><small>Mode</small><b id="sMode">--</b></div>
      <div class="stat"><small>Distance</small><b id="sDist">--</b></div>
      <div class="stat"><small>Battery</small><b id="sBatt">--</b><div class="bar"><i id="sBattBar"></i></div></div>
      <div class="stat"><small>Target</small><b id="sTgt">--</b></div>
      <div class="stat"><small>Video / track</small><b id="sFps">--</b></div>
      <div class="stat"><small>STM32 link</small><b id="sLink">--</b></div>
    </div>
    <div class="foot" id="sInfo">--</div>
  </section>
</div>

<div class="right">
  <section class="card" id="cMode">
    <h2>Mode</h2>
    <div class="modes" id="modes">
      <button data-m="1"><i>&#9208;</i>Idle</button>
      <button data-m="2"><i>&#127918;</i>Manual</button>
      <button data-m="3"><i>&#12336;</i>Line</button>
      <button data-m="4"><i>&#128737;</i>Avoid</button>
      <button data-m="5"><i>&#127919;</i>Follow</button>
    </div>
    <small class="hint" id="mInfo">Waiting for the STM32&hellip;</small>
  </section>

  <section class="card" id="cDrive">
    <h2>Drive</h2>
    <div class="drive">
      <div class="pad" id="pad">
        <button class="dg" data-t="1" data-s="-0.6" aria-label="Forward left">&#8598;</button>
        <button data-t="1" data-s="0" aria-label="Forward">&#9650;</button>
        <button class="dg" data-t="1" data-s="0.6" aria-label="Forward right">&#8599;</button>
        <button data-t="0" data-s="-1" aria-label="Spin left">&#9664;</button>
        <button class="stop" data-t="0" data-s="0" aria-label="Stop">&#9632;</button>
        <button data-t="0" data-s="1" aria-label="Spin right">&#9654;</button>
        <button class="dg" data-t="-1" data-s="-0.6" aria-label="Back left">&#8601;</button>
        <button data-t="-1" data-s="0" aria-label="Back">&#9660;</button>
        <button class="dg" data-t="-1" data-s="0.6" aria-label="Back right">&#8600;</button>
      </div>
      <div class="side">
        <label class="sl">Speed<input id="spd" type="range" min="20" max="100" value="60"><span id="spdV">60%</span></label>
        <div class="hint" id="padHint">Hold a button to drive. Let go to stop.</div>
        <div class="hint kbd">Keyboard: W A S D / arrows &middot; 1&ndash;5 modes &middot; Space = E-STOP &middot; M = mask</div>
      </div>
    </div>
  </section>

  <details class="card" id="tuneBox">
    <summary>Band colour tuning</summary>
    <div class="presets" id="presets">
      <button data-h="35,85"><i style="background:#22c55e"></i>Green</button>
      <button data-h="5,22"><i style="background:#f97316"></i>Orange</button>
      <button data-h="22,35"><i style="background:#eab308"></i>Yellow</button>
      <button data-h="170,8"><i style="background:#ef4444"></i>Red</button>
      <button data-h="95,130"><i style="background:#3b82f6"></i>Blue</button>
      <button data-h="140,170"><i style="background:#ec4899"></i>Pink</button>
    </div>
    <div class="hue" id="hue"><div class="sel" id="hs1"></div><div class="sel" id="hs2" hidden></div></div>
    <div class="tune" id="tune">
      <label class="sl">Hue min<input data-k="hmin" type="range" min="0" max="179"><span></span></label>
      <label class="sl">Hue max<input data-k="hmax" type="range" min="0" max="179"><span></span></label>
      <label class="sl">Sat min<input data-k="smin" type="range" min="0" max="255"><span></span></label>
      <label class="sl">Bright min<input data-k="vmin" type="range" min="0" max="255"><span></span></label>
      <label class="sl">Min size<input data-k="minpx" type="range" min="5" max="2000"><span></span></label>
      <div class="checks">
        <label><input data-k="ir" type="checkbox">IR-cut</label>
        <label><input data-k="vflip" type="checkbox">Flip</label>
        <label><input data-k="hmirror" type="checkbox">Mirror</label>
        <label id="hdRow"><input data-k="hd" type="checkbox">HD video</label>
      </div>
    </div>
    <div class="tools"><button class="sm" id="bSave">Save settings</button><button class="sm" id="bMask2">Show mask</button></div>
    <div class="foot">Pick a preset, turn on the mask, then adjust until only the band is white. Raise Sat min if background
    colours leak in; lower Bright min in dim light. Save keeps the settings after a restart.</div>
  </details>
</div>
</main>
<button id="estop">E-STOP</button>
<script>
const $=id=>document.getElementById(id);
const NAMES=['--','Idle','Manual','Line','Avoid','Follow'];
let thr=0,st=0,estop=0,pendMode=0,pendShow=0,pendT=0,showMask=false,last=null,wasOffline=false;

// ---- video. An <img> MJPEG stream doesn't recover by itself after the board restarts,
// so reconnect on error and whenever the link comes back online.
function camConnect(){$('cam').src=`http://${location.hostname}:81/stream?t=${Date.now()}`;}
$('cam').onerror=()=>{$('nosig').hidden=false;setTimeout(camConnect,1000);};
$('cam').onload=()=>{$('nosig').hidden=true;};
camConnect();

function pill(el,txt,cls){el.textContent=txt;el.className='pill '+(cls||'');}
function alerts(list){$('alerts').innerHTML=list.map(([t,w])=>`<span class="alert${w?' w':''}">${t}</span>`).join('');}

function render(j){
  last=j;
  const now=Date.now();
  pill($('cLink'),'online','ok');
  pill($('cStm'),j.stm.v?'STM32':'no STM32',j.stm.v?'ok':'bad');
  pill($('cTgt'),j.tgt.v?'target':'no target',j.tgt.v?'ok':'');
  $('hdRow').style.display=j.cam.hwjpeg?'flex':'none';
  if(j.fps>0)$('nosig').hidden=true;

  // HUD
  const mode=j.stm.v?j.stm.mode:0;
  $('hMode').textContent=j.stm.v?NAMES[mode]||mode:'no STM32';
  $('hFps').textContent=j.fps.toFixed(0)+' fps';
  $('hTgt').textContent=j.tgt.v?`target x ${j.tgt.x>0?'+':''}${j.tgt.x}  size ${j.tgt.sz}`:'no target';
  const dist=j.stm.v&&j.stm.dist<255?j.stm.dist:null;
  $('hDist').textContent=dist==null?'-- cm':dist+' cm';

  // status
  $('sMode').textContent=j.stm.v?NAMES[mode]||mode:'--';
  $('sDist').textContent=dist==null?'--':dist+' cm';
  const v=j.stm.v&&j.stm.batt>0?j.stm.batt:null;
  const pct=v==null?0:Math.max(0,Math.min(100,Math.round((v-6.4)/2*100)));   // 2S Li-ion: 6.4 V empty .. 8.4 V full
  $('sBatt').textContent=v==null?'--':`${v.toFixed(1)} V`;
  $('sBattBar').style.width=pct+'%';$('sBattBar').style.background=pct<20?'var(--bad)':pct<45?'var(--warn)':'var(--ok)';
  $('sTgt').textContent=j.tgt.v?`x ${j.tgt.x}`:'none';
  $('sFps').textContent=`${j.fps.toFixed(0)} / ${j.tfps.toFixed(0)}`;
  $('sLink').textContent=j.stm.v?`${j.stm.ok} ok`:'--';
  $('sInfo').textContent=`Camera ${j.cam.name} · tracked px ${j.tgt.px} · frames to STM32 ${j.tx} · bad from STM32 ${j.stm.bad}`+
    (j.wifi.sta?` · home WiFi ${j.wifi.sta}`:'')+` · free RAM ${Math.round(j.heap/1024)} KB`;

  // alerts (STM32 flags: bit0 obstacle stop, bit1 line lost, bit2 low battery; see docs/protocol.md)
  const a=[];
  if(estop)a.push(['E-STOP active',0]);
  if(!j.stm.v)a.push(['STM32 not responding',1]);
  if(j.stm.v&&(j.stm.flags&1))a.push(['Obstacle - stopped',0]);
  if(j.stm.v&&(j.stm.flags&2))a.push(['Line lost',1]);
  if(j.stm.v&&((j.stm.flags&4)||(v!=null&&v<6.8)))a.push(['Battery low',0]);
  if(mode===5&&!j.tgt.v)a.push(['Follow: band not in view',1]);
  alerts(a);

  // modes
  if(pendShow&&(mode===pendShow||now-pendT>1500))pendShow=0;
  document.querySelectorAll('#modes button').forEach(b=>{const m=+b.dataset.m;
    b.classList.toggle('on',j.stm.v&&m===mode);b.classList.toggle('pend',m===pendShow&&m!==mode);});
  $('mInfo').textContent=!j.stm.v?'STM32 not connected: mode buttons and driving need it.':
    {1:'Idle: motors off.',2:'Manual: drive with the pad below.',3:'Line: following the line.',4:'Avoid: driving around obstacles.',5:'Follow: following the coloured band.'}[mode]||'';
  const manual=j.stm.v&&mode===2;
  $('pad').classList.toggle('dim',j.stm.v&&!manual);
  $('padHint').innerHTML=!j.stm.v||manual?'Hold a button to drive. Let go to stop.':'<b>Switch to Manual</b> to drive.';

  // overlay: bbox + target line + centre mark
  const c=$('ov').getContext('2d');c.clearRect(0,0,160,120);
  c.strokeStyle='rgba(255,255,255,.35)';c.lineWidth=.5;c.beginPath();c.moveTo(80,54);c.lineTo(80,66);c.moveTo(74,60);c.lineTo(86,60);c.stroke();
  if(j.tgt.v){const[b0,b1,b2,b3]=j.tgt.b;c.strokeStyle='#22c55e';c.lineWidth=1.2;c.strokeRect(b0+.5,b1+.5,b2-b0,b3-b1);
    const cx=80+j.tgt.x*0.8;c.beginPath();c.moveTo(cx,0);c.lineTo(cx,120);c.strokeStyle='#f59e0b';c.lineWidth=1;c.stroke();}
  if(!tuneInit){tuneInit=true;fillTune(j.cfg);}
}
async function tick(){
  try{
    let q=`/cmd?t=${thr}&s=${st}&e=${estop}`;
    if(pendMode){q+=`&m=${pendMode}`;pendMode=0;}
    const r=await fetch(q,{cache:'no-store'});render(await r.json());
    if(wasOffline){wasOffline=false;camConnect();}
  }catch(e){pill($('cLink'),'offline','bad');wasOffline=true;}
  setTimeout(tick,100);
}
tick();

// ---- modes
const buzz=()=>{try{navigator.vibrate&&navigator.vibrate(15);}catch(e){}};
function setMode(m){pendMode=m;pendShow=m;pendT=Date.now();buzz();}
document.querySelectorAll('#modes button').forEach(b=>b.onclick=()=>setMode(+b.dataset.m));
// ---- drive pad
const spd=()=>+$('spd').value;
$('spd').oninput=()=>$('spdV').textContent=spd()+'%';
function drive(t,s){thr=Math.round(t*spd());st=Math.round(s*spd());}
document.querySelectorAll('#pad button').forEach(b=>{
  const go=e=>{e.preventDefault();try{b.setPointerCapture(e.pointerId);}catch(x){}drive(+b.dataset.t,+b.dataset.s);b.classList.add('on');buzz();};
  const stop=()=>{drive(0,0);b.classList.remove('on');};
  b.addEventListener('pointerdown',go);['pointerup','pointercancel','lostpointercapture'].forEach(ev=>b.addEventListener(ev,stop));
  b.addEventListener('contextmenu',e=>e.preventDefault());
});
const keys={};const km={w:[1,0],arrowup:[1,0],s:[-1,0],arrowdown:[-1,0],a:[0,-1],arrowleft:[0,-1],d:[0,1],arrowright:[0,1]};
function keyDrive(){let t=0,s=0;for(const k in keys)if(keys[k]&&km[k]){t+=km[k][0];s+=km[k][1];}drive(Math.sign(t),Math.sign(s)*(t?0.6:1));}
addEventListener('keydown',e=>{if(e.target.tagName==='INPUT')return;const k=e.key.toLowerCase();
  if(km[k]){keys[k]=1;keyDrive();e.preventDefault();}
  else if(k===' '){toggleStop();e.preventDefault();}
  else if(k>='1'&&k<='5')setMode(+k);
  else if(k==='m')toggleMask();});
addEventListener('keyup',e=>{keys[e.key.toLowerCase()]=0;keyDrive();});
addEventListener('blur',()=>{for(const k in keys)keys[k]=0;drive(0,0);});
document.addEventListener('visibilitychange',()=>{if(document.hidden)drive(0,0);});
function toggleStop(){estop^=1;$('estop').classList.toggle('on',!!estop);$('estop').textContent=estop?'E-STOP ON — tap to release':'E-STOP';buzz();}
$('estop').onclick=toggleStop;
// ---- mask view
function toggleMask(){showMask=!showMask;$('mask').hidden=!showMask;
  ['bMask','bMask2'].forEach(id=>$(id).textContent=showMask?'Show camera':'Show mask');if(showMask)maskLoop();}
$('bMask').onclick=toggleMask;$('bMask2').onclick=toggleMask;
function maskLoop(){if(!showMask)return;const m=$('mask');m.onload=m.onerror=()=>setTimeout(maskLoop,250);m.src='/mask.bmp?'+Date.now();}
// ---- tuning
let tuneInit=false,tuneTimer=0;
const tin=k=>document.querySelector(`#tune input[data-k=${k}]`);
function hueBar(){const a=+tin('hmin').value,b=+tin('hmax').value,p=h=>h/180*100,s1=$('hs1'),s2=$('hs2');
  if(a<=b){s1.style.left=p(a)+'%';s1.style.width=Math.max(1,p(b-a))+'%';s2.hidden=true;}
  else{s1.style.left=p(a)+'%';s1.style.width=(100-p(a))+'%';s2.hidden=false;s2.style.left='0%';s2.style.width=Math.max(1,p(b))+'%';}}
function fillTune(c){document.querySelectorAll('#tune input').forEach(i=>{const v=c[i.dataset.k];
  if(i.type==='checkbox')i.checked=!!v;else{i.value=v;i.nextElementSibling.textContent=v;}});hueBar();}
function tuneQuery(){return [...document.querySelectorAll('#tune input')].map(i=>`${i.dataset.k}=${i.type==='checkbox'?(i.checked?1:0):i.value}`).join('&');}
function sendTune(){clearTimeout(tuneTimer);tuneTimer=setTimeout(()=>fetch('/config?'+tuneQuery()),120);}
document.querySelectorAll('#tune input').forEach(i=>i.addEventListener('input',()=>{
  if(i.type!=='checkbox')i.nextElementSibling.textContent=i.value;hueBar();sendTune();}));
document.querySelectorAll('#presets button').forEach(b=>b.onclick=()=>{const[a,c]=b.dataset.h.split(',');
  tin('hmin').value=a;tin('hmax').value=c;tin('hmin').nextElementSibling.textContent=a;tin('hmax').nextElementSibling.textContent=c;
  hueBar();sendTune();buzz();});
$('bSave').onclick=async()=>{await fetch('/config?'+tuneQuery()+'&save=1');$('bSave').textContent='Saved ✓';setTimeout(()=>$('bSave').textContent='Save settings',1400);};
</script></body></html>)HTML";
