#pragma once
// Control page served at "/". Plain HTML/JS, no external resources (works offline on the car's AP).
static const char PAGE_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>G7 RoboCar</title>
<style>
:root{--bg:#111418;--card:#1b2027;--line:#2c333d;--fg:#e6e9ee;--mute:#8b95a3;--acc:#3b82f6;--ok:#22c55e;--bad:#ef4444;--warn:#f59e0b}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;background:var(--bg);color:var(--fg);font:14px/1.4 system-ui,sans-serif}
main{max-width:720px;margin:auto;padding:10px;display:grid;gap:10px}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:10px}
h1{font-size:16px;margin:0}
.row{display:flex;gap:6px;flex-wrap:wrap;align-items:center}
.chip{padding:2px 8px;border-radius:99px;background:#252b34;color:var(--mute);font-size:12px}
.chip.ok{color:#fff;background:#15803d}.chip.bad{color:#fff;background:#b91c1c}
.view{position:relative;width:100%;aspect-ratio:4/3;background:#000;border-radius:8px;overflow:hidden}
.view img,.view canvas{position:absolute;inset:0;width:100%;height:100%;object-fit:fill;image-rendering:pixelated}
button{font:inherit;color:var(--fg);background:#252b34;border:1px solid var(--line);border-radius:8px;padding:10px;touch-action:none;user-select:none}
button.on{background:var(--acc);border-color:var(--acc)}
.modes{display:grid;grid-template-columns:repeat(5,1fr);gap:6px}
.pad{display:grid;grid-template-columns:repeat(3,64px);grid-template-rows:repeat(3,64px);gap:6px}
.pad button{font-size:22px;padding:0}
#estop{background:var(--bad);border-color:var(--bad);font-weight:700;width:100%;padding:14px}
#estop.on{background:var(--warn);border-color:var(--warn);color:#000}
label{display:grid;grid-template-columns:70px 1fr 40px;gap:8px;align-items:center;color:var(--mute)}
input[type=range]{width:100%}
small{color:var(--mute)}
</style></head><body><main>
<div class="card row" style="justify-content:space-between">
  <h1>G7 RoboCar</h1>
  <div class="row"><span id="cLink" class="chip">offline</span><span id="cStm" class="chip">STM32</span><span id="cTgt" class="chip">target</span><span id="cFps" class="chip">fps</span></div>
</div>

<div class="card">
  <div class="view"><img id="cam" alt=""><img id="mask" alt="" hidden><canvas id="ov" width="160" height="120"></canvas></div>
  <div class="row" style="margin-top:6px;justify-content:space-between">
    <small id="tInfo">-</small>
    <button id="bMask" style="padding:4px 10px">Show mask</button>
  </div>
</div>

<div class="card"><div class="modes" id="modes">
  <button data-m="1">Idle</button><button data-m="2">Manual</button><button data-m="3">Line</button><button data-m="4">Obstacle</button><button data-m="5">Follow</button>
</div><small id="mInfo">STM32 mode: -</small></div>

<div class="card row" style="justify-content:space-between;align-items:flex-start">
  <div class="pad" id="pad">
    <span></span><button data-t="1" data-s="0">&#9650;</button><span></span>
    <button data-t="0" data-s="-1">&#9664;</button><button data-t="0" data-s="0">&#9632;</button><button data-t="0" data-s="1">&#9654;</button>
    <span></span><button data-t="-1" data-s="0">&#9660;</button><span></span>
  </div>
  <div style="flex:1;min-width:160px;display:grid;gap:10px">
    <label>Speed<input id="spd" type="range" min="20" max="100" value="60"><span id="spdV">60</span></label>
    <button id="estop">E-STOP</button>
    <small>Hold arrows (or W/A/S/D) to drive in Manual mode. Closing this page stops the car within 0.5 s.</small>
  </div>
</div>

<div class="card" id="tune">
  <div class="row" style="justify-content:space-between"><b>Band colour tuning</b><button id="bSave" style="padding:4px 10px">Save</button></div>
  <label>Hue min<input data-k="hmin" type="range" min="0" max="179"><span></span></label>
  <label>Hue max<input data-k="hmax" type="range" min="0" max="179"><span></span></label>
  <label>Sat min<input data-k="smin" type="range" min="0" max="255"><span></span></label>
  <label>Val min<input data-k="vmin" type="range" min="0" max="255"><span></span></label>
  <label>Min px<input data-k="minpx" type="range" min="5" max="2000"><span></span></label>
  <div class="row"><label style="display:flex"><input data-k="ir" type="checkbox">IR-cut</label>
  <label style="display:flex"><input data-k="vflip" type="checkbox">V-flip</label>
  <label style="display:flex"><input data-k="hmirror" type="checkbox">Mirror</label>
  <label id="hdRow" style="display:flex"><input data-k="hd" type="checkbox">HD video (640x480)</label></div>
  <small>Hue is 0-179 (red ~0/179, yellow ~30, green ~60, blue ~110, pink ~165). Hue min &gt; max wraps around (for red). If colours look pink/washed out, toggle IR-cut.</small>
</div>
</main>
<script>
const $=id=>document.getElementById(id);
let thr=0,st=0,estop=0,pendMode=0,showMask=false,last=null;
// (Re)connect the video. An <img> MJPEG stream doesn't recover by itself after the
// board restarts, so reconnect on error and whenever the link comes back online.
function camConnect(){$('cam').src=`http://${location.hostname}:81/stream?t=${Date.now()}`;}
$('cam').onerror=()=>setTimeout(camConnect,1000);
camConnect();
let wasOffline=false;

function chip(el,txt,cls){el.textContent=txt;el.className='chip '+(cls||'');}
function render(j){
  last=j;
  chip($('cLink'),'online','ok');
  chip($('cStm'),j.stm.v?'STM32 ok':'STM32 --',j.stm.v?'ok':'bad');
  chip($('cTgt'),j.tgt.v?'target':'no target',j.tgt.v?'ok':'');
  chip($('cFps'),j.cam.name+' · '+j.fps.toFixed(1)+' fps · track '+j.tfps.toFixed(1));
  $('hdRow').style.display=j.cam.hwjpeg?'flex':'none';
  $('tInfo').textContent=j.tgt.v?`x ${j.tgt.x}  size ${j.tgt.sz}  px ${j.tgt.px}`:`px ${j.tgt.px}`;
  const names=['-','Idle','Manual','Line','Obstacle','Follow'];
  $('mInfo').textContent='STM32 mode: '+(j.stm.v?(names[j.stm.mode]||j.stm.mode)+(j.stm.dist<255?` · dist ${j.stm.dist} cm`:''):'no telemetry');
  document.querySelectorAll('#modes button').forEach(b=>b.classList.toggle('on',j.stm.v&&+b.dataset.m===j.stm.mode));
  const c=$('ov').getContext('2d');c.clearRect(0,0,160,120);
  if(j.tgt.v){const[b0,b1,b2,b3]=j.tgt.b;c.strokeStyle='#22c55e';c.lineWidth=1;c.strokeRect(b0+.5,b1+.5,b2-b0,b3-b1);
    const cx=80+j.tgt.x*0.8;c.beginPath();c.moveTo(cx,0);c.lineTo(cx,120);c.strokeStyle='#f59e0b';c.stroke();}
  if(!tuneInit){tuneInit=true;fillTune(j.cfg);}
}
async function tick(){
  try{
    let q=`/cmd?t=${thr}&s=${st}&e=${estop}`;
    if(pendMode){q+=`&m=${pendMode}`;pendMode=0;}
    const r=await fetch(q,{cache:'no-store'});render(await r.json());
    if(wasOffline){wasOffline=false;camConnect();}
  }catch(e){chip($('cLink'),'offline','bad');wasOffline=true;}
  setTimeout(tick,100);
}
tick();

// modes
document.querySelectorAll('#modes button').forEach(b=>b.onclick=()=>pendMode=+b.dataset.m);
// drive pad
const spd=()=>+$('spd').value;
$('spd').oninput=()=>$('spdV').textContent=spd();
function drive(t,s){thr=Math.round(t*spd());st=Math.round(s*spd());}
document.querySelectorAll('#pad button').forEach(b=>{
  const go=e=>{e.preventDefault();drive(+b.dataset.t,+b.dataset.s);b.classList.add('on');};
  const stop=()=>{drive(0,0);b.classList.remove('on');};
  b.addEventListener('pointerdown',go);['pointerup','pointerleave','pointercancel'].forEach(ev=>b.addEventListener(ev,stop));
});
const keys={};const km={w:[1,0],arrowup:[1,0],s:[-1,0],arrowdown:[-1,0],a:[0,-1],arrowleft:[0,-1],d:[0,1],arrowright:[0,1]};
function keyDrive(){let t=0,s=0;for(const k in keys)if(keys[k]&&km[k]){t+=km[k][0];s+=km[k][1];}drive(Math.sign(t),Math.sign(s));}
addEventListener('keydown',e=>{const k=e.key.toLowerCase();if(km[k]){keys[k]=1;keyDrive();e.preventDefault();}if(k===' '){toggleStop();e.preventDefault();}});
addEventListener('keyup',e=>{keys[e.key.toLowerCase()]=0;keyDrive();});
addEventListener('blur',()=>{for(const k in keys)keys[k]=0;drive(0,0);});
function toggleStop(){estop^=1;$('estop').classList.toggle('on',!!estop);$('estop').textContent=estop?'E-STOP ACTIVE (tap to release)':'E-STOP';}
$('estop').onclick=toggleStop;
// mask view
$('bMask').onclick=()=>{showMask=!showMask;$('mask').hidden=!showMask;$('bMask').textContent=showMask?'Show camera':'Show mask';if(showMask)maskLoop();};
function maskLoop(){if(!showMask)return;const m=$('mask');m.onload=m.onerror=()=>setTimeout(maskLoop,250);m.src='/mask.bmp?'+Date.now();}
// tuning
let tuneInit=false,tuneTimer=0;
function fillTune(c){document.querySelectorAll('#tune input').forEach(i=>{const v=c[i.dataset.k];if(i.type==='checkbox')i.checked=!!v;else{i.value=v;i.nextElementSibling.textContent=v;}});}
function tuneQuery(){return [...document.querySelectorAll('#tune input')].map(i=>`${i.dataset.k}=${i.type==='checkbox'?(i.checked?1:0):i.value}`).join('&');}
document.querySelectorAll('#tune input').forEach(i=>i.addEventListener('input',()=>{
  if(i.type!=='checkbox')i.nextElementSibling.textContent=i.value;
  clearTimeout(tuneTimer);tuneTimer=setTimeout(()=>fetch('/config?'+tuneQuery()),120);
}));
$('bSave').onclick=async()=>{await fetch('/config?'+tuneQuery()+'&save=1');$('bSave').textContent='Saved';setTimeout(()=>$('bSave').textContent='Save',1200);};
</script></body></html>)HTML";
