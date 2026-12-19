#pragma once
// Control page served at "/". Plain HTML/CSS/JS, no external resources (works offline on the car's AP),
// so every theme uses fonts already on the phone.
//
// Four live-switchable themes on one set of controls (picked in the header, saved per device):
//   graphite  neutral dark, cards                 (default)
//   cockpit   full-bleed video, floating mode rail, joystick, round STOP
//   swiss     light, editorial, big numbers, square edges
//   console   monospace, sonar sweep + line sensor panel, numbered mode keys
// Drive control is a 3x3 pad or a joystick (per theme default, user can override).
// Talks to /cmd (10 Hz), /config, /mask.bmp, /capture.jpg and :81/stream.
static const char PAGE_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="theme-color" content="#0b0c0e" id="tcolor">
<meta name="apple-mobile-web-app-capable" content="yes"><meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent"><meta name="format-detection" content="telephone=no">
<title>G7 Scout</title>
<script>/* apply the saved theme before first paint, so there is no flash */
try{document.documentElement.dataset.theme=localStorage.getItem('rc.theme')||'graphite';}catch(e){document.documentElement.dataset.theme='graphite';}
</script>
<style>
/* ---------- theme tokens (on <html data-theme>) ---------- */
:root{--bg:#0b0c0e;--card:#141619;--card2:#1b1e22;--line:#262a30;--line2:#33383f;--fg:#e7e9ec;--mute:#8b9099;
--sel:#2a2f36;--selb:#e7e9ec;--selfg:#e7e9ec;--padon:#e7e9ec;--padonfg:#0b0c0e;--ok:#3fb950;--bad:#e5484d;--warn:#d4a72c;
--r:12px;--rs:10px;--font:system-ui,-apple-system,"Segoe UI",Roboto,Helvetica,Arial,sans-serif;
--hud:rgba(0,0,0,.6);--hudfg:#fff;--tgt:#3fb950;--tline:#d4a72c;--range:#c9ccd1;--estop:#e5484d;--sonar:#3fb950}
[data-theme=cockpit]{--bg:#000;--card:#0d0e10;--card2:#16181b;--line:#24262a;--line2:#2f3236;--fg:#f2f2f0;--mute:#8f8f89;
--sel:#f5a524;--selb:#f5a524;--selfg:#111;--padon:#f5a524;--padonfg:#111;--ok:#4ade80;--r:16px;--rs:12px;
--hud:rgba(10,11,12,.72);--tgt:#f5a524;--tline:rgba(245,165,36,.55);--range:#f5a524;--sonar:#f5a524}
[data-theme=swiss]{--bg:#f4f4f1;--card:transparent;--card2:transparent;--line:#111;--line2:#c9c9c3;--fg:#111;--mute:#5f5f5a;
--sel:transparent;--selb:#111;--selfg:#111;--padon:#111;--padonfg:#f4f4f1;--ok:#1a7f37;--bad:#d92d20;--warn:#9a6700;--r:0;--rs:0;
--font:"Inter Tight","Helvetica Neue",Helvetica,Arial,sans-serif;--hud:#f4f4f1;--hudfg:#111;--tgt:#f4f4f1;--tline:#d92d20;
--range:#111;--estop:#d92d20;--sonar:#d92d20}
[data-theme=console]{--bg:#0a0a0a;--card:#0a0a0a;--card2:#111;--line:#232323;--line2:#2a2a2a;--fg:#d8d8d8;--mute:#9a9a9a;
--sel:#1f1208;--selb:#ff7a1a;--selfg:#ff7a1a;--padon:#ff7a1a;--padonfg:#0a0a0a;--ok:#5ee38a;--bad:#ff4d4d;--warn:#ffb020;--r:0;--rs:0;
--font:ui-monospace,"JetBrains Mono",SFMono-Regular,Menlo,Consolas,"Roboto Mono","DejaVu Sans Mono",monospace;
--hud:rgba(0,0,0,.72);--tgt:#ff7a1a;--tline:#ff7a1a;--range:#ff7a1a;--estop:#d92d20;--sonar:#ff7a1a}

/* ---------- base layout (graphite) ---------- */
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
[hidden]{display:none!important}
html,body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.4 var(--font)}
body{padding-bottom:calc(84px + env(safe-area-inset-bottom))}
.vh{position:absolute;width:1px;height:1px;overflow:hidden;clip:rect(0 0 0 0);white-space:nowrap}
header{position:sticky;top:0;z-index:5;display:flex;align-items:center;justify-content:space-between;gap:8px;
padding:10px 12px;background:var(--bg);border-bottom:1px solid var(--line)}
h1{font-size:15px;margin:0;font-weight:600;letter-spacing:.3px;white-space:nowrap}h1 span{color:var(--mute);font-weight:500}
.hdr{display:flex;gap:6px;align-items:center}
.pills{display:flex;gap:6px}
.pill{display:inline-flex;align-items:center;gap:6px;padding:3px 9px;border-radius:6px;border:1px solid var(--line);color:var(--mute);font-size:12px;white-space:nowrap}
.pill::before{content:"";width:6px;height:6px;border-radius:50%;background:#5a5f67}
.pill.ok{color:var(--fg)}.pill.ok::before{background:var(--ok)}
.pill.bad{color:var(--fg)}.pill.bad::before{background:var(--bad)}
select{font:inherit;font-size:12px;color:var(--fg);background:var(--card2);border:1px solid var(--line);border-radius:6px;padding:3px 6px;height:26px}
main{max-width:1100px;margin:auto;padding:12px;display:grid;gap:12px}
@media(min-width:900px){main{grid-template-columns:1.25fr 1fr;align-items:start}.left,.right{display:grid;gap:12px}}
@media(max-width:899px){.left,.right{display:contents}#cVideo{order:1}#cMode{order:2}#cDrive{order:3}#cStatus{order:4}#cSound{order:5}#cSensors{order:5}#cSys{order:6}#tuneBox{order:7}}
@media(max-width:480px){h1 span{display:none}.pill{padding:3px 7px}}
@media(max-width:400px){#cTgt{display:none}}
.card{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:12px}
.card h2,.hd{font-size:11px;font-weight:600;color:var(--mute);margin:0 0 10px;text-transform:uppercase;letter-spacing:1px}
.hrow{display:flex;justify-content:space-between;align-items:center;margin-bottom:10px}.hrow h2{margin:0}
.view{position:relative;width:100%;aspect-ratio:4/3;background:#000;border-radius:calc(var(--r) - 2px);overflow:hidden}
.view img,.view canvas{position:absolute;inset:0;width:100%;height:100%;object-fit:fill}
#mask{image-rendering:pixelated}
.prox{position:absolute;inset:0;pointer-events:none;z-index:2;display:none;border:5px solid transparent;border-radius:inherit}
.prox span{position:absolute;top:36px;left:50%;transform:translateX(-50%);padding:6px 14px;border-radius:6px;font-weight:700;font-size:16px;letter-spacing:.5px;white-space:nowrap}
.prox.amber{display:block;border-color:#f5a623}.prox.amber span{background:#f5a623;color:#111}
.prox.red{display:block;border-color:#e5383b;animation:proxblink .35s steps(2) infinite}.prox.red span{background:#e5383b;color:#fff}
@keyframes proxblink{50%{border-color:transparent}}
.hud{position:absolute;padding:3px 7px;border-radius:4px;background:var(--hud);color:var(--hudfg);font-size:11px;font-weight:500;letter-spacing:.3px;font-variant-numeric:tabular-nums;pointer-events:none;z-index:1}
.tl{top:8px;left:8px}.tr{top:8px;right:8px}.bl{bottom:8px;left:8px}.br{bottom:8px;right:8px}
.live::before{content:"";display:inline-block;width:6px;height:6px;border-radius:50%;background:var(--bad);margin-right:6px;vertical-align:1px}
.nosig{position:absolute;inset:0;z-index:1;background:#000;display:flex;align-items:center;justify-content:center;color:#9a9a9a;font-size:14px}
.alerts{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}
.alerts:empty{display:none}
.alert{display:inline-flex;align-items:center;gap:7px;padding:4px 10px 4px 8px;border-radius:6px;font-size:12px;font-weight:500;color:var(--fg);border:1px solid var(--line2);background:var(--card2)}
.alert::before{content:"";width:3px;height:12px;border-radius:2px;background:var(--bad)}.alert.w::before{background:var(--warn)}
.tools{display:flex;gap:8px;margin-top:8px}
button{font:inherit;color:var(--fg);background:var(--card2);border:1px solid var(--line);border-radius:var(--rs);padding:10px 12px;
cursor:pointer;touch-action:manipulation;user-select:none;-webkit-user-select:none;transition:background .1s,border-color .1s}
button:active{background:var(--sel)}
button.sm,a.btn{padding:6px 12px;font-size:13px}
a.btn{color:var(--fg);text-decoration:none;border:1px solid var(--line);border-radius:var(--rs);background:var(--card2)}
.ic{width:20px;height:20px;fill:none;stroke:currentColor;stroke-width:1.6;stroke-linecap:round;stroke-linejoin:round}
.modes{display:grid;grid-template-columns:repeat(5,1fr);gap:6px}
.modes button{padding:11px 2px 9px;font-size:12px;font-weight:500;color:var(--mute);display:flex;flex-direction:column;align-items:center;gap:6px}
.modes button.on{background:var(--sel);border-color:var(--selb);color:var(--selfg)}
.modes button.pend{border-style:dashed;border-color:var(--mute);color:var(--fg)}
.modes .key{display:none}
#mInfo{display:block;margin-top:8px}
.seg{display:inline-flex;border:1px solid var(--line);border-radius:var(--rs);overflow:hidden}
.seg button{padding:4px 10px;border:0;border-radius:0;background:transparent;font-size:12px;color:var(--mute)}
.seg button.on{background:var(--sel);color:var(--selfg)}
.drive{display:grid;grid-template-columns:auto 1fr;grid-template-areas:"ctl side";gap:14px;align-items:center}
@media(max-width:420px){.drive{grid-template-columns:1fr;grid-template-areas:"ctl" "side";justify-items:center}}
.pad,.stick{grid-area:ctl}.side{grid-area:side}.stopSlot{grid-area:stop;display:none}
.pad{display:grid;grid-template-columns:repeat(3,64px);grid-template-rows:repeat(3,64px);gap:6px;touch-action:none;transition:opacity .2s}
.pad button{padding:0;display:flex;align-items:center;justify-content:center;touch-action:none}
.pad .ic{width:24px;height:24px;stroke-width:1.8}
.pad button.dg{color:var(--mute)}.pad button.dg .ic{width:20px;height:20px}
.pad button.on{background:var(--padon);border-color:var(--padon);color:var(--padonfg)}
.pad button.stop{color:var(--mute)}
.stick{position:relative;width:180px;height:180px;border-radius:50%;background:var(--card2);border:1px solid var(--line2);touch-action:none;transition:opacity .2s}
.stick::before,.stick::after{content:"";position:absolute;background:var(--line)}
.stick::before{left:50%;top:14px;bottom:14px;width:1px}.stick::after{top:50%;left:14px;right:14px;height:1px}
.knob{position:absolute;left:50%;top:50%;width:64px;height:64px;margin:-32px 0 0 -32px;border-radius:50%;background:var(--fg);z-index:1;transition:transform .15s}
.knob.drag{transition:none}
.dim{opacity:.4}
[data-drive=pad] .stick,[data-drive=stick] .pad{display:none}
.side{display:grid;gap:10px;width:100%}
.hint{font-size:13px;color:var(--mute)}.hint b{color:var(--warn)}
@media(pointer:coarse){.kbd{display:none}}
label.sl{display:grid;grid-template-columns:72px 1fr 44px;gap:10px;align-items:center;color:var(--mute);font-size:14px}
label.sl span{text-align:right;color:var(--fg);font-variant-numeric:tabular-nums}
input[type=range]{width:100%;accent-color:var(--range);height:28px}
.stats{display:grid;grid-template-columns:repeat(auto-fill,minmax(110px,1fr));gap:8px}
.stat{background:var(--card2);border-radius:var(--rs);padding:8px 10px}
.stat small{display:block;color:var(--mute);font-size:11px;text-transform:uppercase;letter-spacing:.5px}
.stat b{font-size:16px;font-weight:600;font-variant-numeric:tabular-nums}
.bar{height:4px;border-radius:2px;background:var(--line);margin-top:5px;overflow:hidden}.bar i{display:block;height:100%;background:var(--ok);width:0}
.meters{display:grid;gap:10px}
.meter{display:grid;grid-template-columns:92px 1fr auto;gap:10px;align-items:center;font-size:13px}
.meter span:first-child{color:var(--mute)}
.meter span:last-child{font-variant-numeric:tabular-nums;min-width:104px;text-align:right}
.mbar{position:relative;height:8px;border-radius:4px;background:var(--line);overflow:hidden}
.mbar i{display:block;height:100%;width:0;background:var(--ok);transition:width .3s}
.mbar b{position:absolute;top:0;bottom:0;width:2px;margin-left:-1px;background:var(--fg);opacity:.55;left:0}
.sysinfo{display:flex;flex-wrap:wrap;gap:6px 16px;margin-top:12px;font-size:12px;color:var(--mute)}
.sysinfo b{color:var(--fg);font-weight:600;font-variant-numeric:tabular-nums}
[data-theme=swiss] .mbar,[data-theme=console] .mbar{border-radius:0}
[data-theme=swiss] .mbar{height:10px;background:var(--line2)}
[data-theme=console] .meter{grid-template-columns:118px 1fr auto}
#cSensors{display:none}
.sens{display:grid;gap:12px}.sens2{display:grid;grid-template-columns:1fr 1fr;gap:16px;align-items:start}
#sonar{width:100%;max-width:420px;height:auto;display:block;margin:auto}
.cells{display:grid;grid-template-columns:repeat(5,1fr);gap:4px}
.cells span{height:22px;border:1px solid var(--line2)}.cells span.on{background:var(--sonar);border-color:var(--sonar)}
.xbar{position:relative;height:14px;border:1px solid var(--line2)}
.xbar::before{content:"";position:absolute;left:50%;top:0;bottom:0;width:1px;background:var(--line2)}
.mbar b.th{background:var(--bad);opacity:.85}
.gal{display:grid;grid-template-columns:repeat(auto-fill,minmax(96px,1fr));gap:8px;margin-top:10px}.gal:empty{display:none}
.gal a{display:block;color:var(--mute);font-size:11px;text-decoration:none;font-variant-numeric:tabular-nums}
.gal img,.gal i{display:block;width:100%;aspect-ratio:4/3;object-fit:cover;border-radius:var(--rs);background:#000;border:1px solid var(--line);margin-bottom:3px}
.gal a.new img{border-color:var(--bad)}
button.armed{background:var(--bad);border-color:var(--bad);color:#fff}
#cSound .sl{margin-top:8px}#cSound .hint{margin-top:8px}
.xbar i{position:absolute;top:-3px;width:4px;height:18px;margin-left:-2px;background:var(--sonar);left:50%}
.sens .hd{margin:0 0 6px}
details.card summary{cursor:pointer;list-style:none;font-size:11px;font-weight:600;color:var(--mute);text-transform:uppercase;letter-spacing:1px;display:flex;justify-content:space-between}
details.card summary::-webkit-details-marker{display:none}
details.card summary::after{content:"\25BE";transition:transform .2s}
details[open].card summary::after{transform:rotate(180deg)}
.presets{display:flex;gap:6px;flex-wrap:wrap;margin:12px 0 10px}
.presets button{padding:6px 10px;font-size:13px;display:inline-flex;align-items:center;gap:6px}
.presets button i{width:10px;height:10px;border-radius:2px;display:inline-block}
.hue{position:relative;height:10px;border-radius:5px;margin:4px 0 12px;
background:linear-gradient(90deg,#f00,#ff0 16.7%,#0f0 33.3%,#0ff 50%,#00f 66.7%,#f0f 83.3%,#f00)}
.hue .sel{position:absolute;top:-3px;bottom:-3px;border:2px solid #fff;border-radius:4px;box-shadow:0 0 0 1px rgba(0,0,0,.6)}
.tune{display:grid;gap:8px}
.checks{display:flex;gap:14px;flex-wrap:wrap;margin-top:4px}
.checks label{display:flex;gap:6px;align-items:center;color:var(--mute);font-size:14px}
.checks input{width:18px;height:18px;accent-color:var(--range)}
.foot{font-size:12px;color:var(--mute);margin-top:8px}
#estop{position:fixed;left:12px;right:12px;bottom:calc(12px + env(safe-area-inset-bottom));z-index:9;max-width:1076px;margin:auto;
padding:15px;font-size:15px;font-weight:600;letter-spacing:2px;text-transform:uppercase;background:var(--estop);border:2px solid var(--estop);color:#fff;border-radius:var(--rs)}
#estop.on{background:var(--bg);border-color:var(--bad);color:var(--bad)}

/* ---------- cockpit: full-bleed video, floating rail, sheet ---------- */
[data-theme=cockpit] body{padding-bottom:0}
[data-theme=cockpit] header{position:absolute;left:0;right:0;background:transparent;border:0}
[data-theme=cockpit] header h1{background:var(--hud);padding:5px 10px;border-radius:10px}
[data-theme=cockpit] .hdr{background:var(--hud);padding:4px;border-radius:10px}
[data-theme=cockpit] .pill{border-color:transparent}
[data-theme=cockpit] main{display:flex;flex-direction:column;align-items:stretch;max-width:none;padding:0;gap:0;position:relative}
[data-theme=cockpit] .left,[data-theme=cockpit] .right{display:contents}
[data-theme=cockpit] #cVideo{order:1;padding:0;border:0;border-radius:0;background:#000;position:relative}
[data-theme=cockpit] .view{aspect-ratio:auto;height:max(62vh,320px);border-radius:0}
[data-theme=cockpit] .view img,[data-theme=cockpit] .view canvas{object-fit:cover}
[data-theme=cockpit] .hud.tl,[data-theme=cockpit] .hud.tr{display:none}
[data-theme=cockpit] .hud.bl,[data-theme=cockpit] .hud.br{bottom:34px;font-size:13px;font-weight:600;padding:5px 9px;border-radius:8px}
[data-theme=cockpit] #cVideo .alerts{position:absolute;left:72px;top:64px;margin:0;z-index:2;flex-direction:column;align-items:flex-start}
[data-theme=cockpit] #cVideo .tools{position:absolute;right:12px;top:64px;margin:0;z-index:2;flex-direction:column;align-items:flex-end}
[data-theme=cockpit] #cVideo .tools .btn,[data-theme=cockpit] #cVideo .tools button{background:var(--hud);border-color:transparent}
[data-theme=cockpit] #cMode{position:absolute;top:64px;left:12px;z-index:3;padding:6px;border:0;border-radius:14px;background:var(--hud)}
[data-theme=cockpit] #cMode h2,[data-theme=cockpit] #mInfo,[data-theme=cockpit] .modes .lbl{display:none}
[data-theme=cockpit] .modes{display:flex;flex-direction:column;gap:6px}
[data-theme=cockpit] .modes button{width:44px;height:44px;padding:0;border:0;background:transparent;justify-content:center}
[data-theme=cockpit] .modes button.on{background:var(--sel);color:var(--selfg)}
[data-theme=cockpit] .modes button.pend{outline:1px dashed var(--sel)}
[data-theme=cockpit] #cDrive{order:2;position:relative;z-index:2;margin-top:-22px;border-radius:22px 22px 0 0;border-width:1px 0 0;padding:10px 16px 18px}
[data-theme=cockpit] #cDrive::before{content:"";display:block;width:36px;height:4px;border-radius:2px;background:var(--line2);margin:0 auto 10px}
[data-theme=cockpit] .drive{grid-template-columns:1fr auto;grid-template-areas:"ctl stop" "side side";justify-items:start}
[data-theme=cockpit] .stopSlot{display:flex;align-items:center;justify-content:center}
[data-theme=cockpit] #estop{position:static;width:128px;height:128px;padding:0;border-radius:50%;border:6px solid #3a1416;font-size:15px;letter-spacing:2px}
[data-theme=cockpit] #estop.on{border-color:var(--bad);font-size:12px;letter-spacing:0}
[data-theme=cockpit] #cStatus,[data-theme=cockpit] #cSys,[data-theme=cockpit] #tuneBox{border-radius:0;border-width:1px 0 0}
[data-theme=cockpit] #cStatus{order:3}[data-theme=cockpit] #cSys{order:4}[data-theme=cockpit] #tuneBox{order:6}
[data-theme=cockpit] .stat b{font-size:20px}
[data-theme=cockpit] #cDrive>*,[data-theme=cockpit] #cStatus>*,[data-theme=cockpit] #cSys>*,[data-theme=cockpit] #tuneBox>*{max-width:720px;margin-left:auto;margin-right:auto}

/* ---------- swiss: light, editorial ---------- */
[data-theme=swiss] header{border-bottom:2px solid #111;background:var(--bg)}
[data-theme=swiss] h1{font-size:20px;font-weight:800;letter-spacing:-.4px}
[data-theme=swiss] .pill{border:0;padding:3px 4px;font-weight:600;letter-spacing:.4px;text-transform:uppercase;font-size:11px;color:var(--fg)}
[data-theme=swiss] .pill::before{border-radius:0;width:8px;height:8px;background:transparent;border:1.5px solid #111;box-sizing:border-box}
[data-theme=swiss] .pill.ok::before{background:#111}
[data-theme=swiss] .pill.bad::before{background:var(--bad);border-color:var(--bad)}
[data-theme=swiss] main{padding:0 16px 12px}
[data-theme=swiss] .card{border:0;border-top:2px solid #111;padding:12px 0}
[data-theme=swiss] #cVideo{border-top:0}
[data-theme=swiss] .card h2,[data-theme=swiss] .hd,[data-theme=swiss] details.card summary{color:#111;letter-spacing:.6px}
[data-theme=swiss] .hud{font-weight:700;border-radius:0}
[data-theme=swiss] .alert{border-radius:0;border-color:#111;background:transparent}
[data-theme=swiss] button,[data-theme=swiss] a.btn,[data-theme=swiss] select{border:2px solid #111;background:transparent}
[data-theme=swiss] .modes{display:flex;justify-content:space-between;border-bottom:1px solid #111}
[data-theme=swiss] .modes .ic{display:none}
[data-theme=swiss] .modes button{border:0;border-bottom:4px solid transparent;padding:10px 2px 8px;font-size:14px;font-weight:600;color:var(--mute)}
[data-theme=swiss] .modes button.on{border-bottom-color:#111;color:#111;font-weight:800}
[data-theme=swiss] .modes button.pend{border-bottom:4px dashed #111}
[data-theme=swiss] .seg{border:2px solid #111}
[data-theme=swiss] .seg button{border:0;color:#111}
[data-theme=swiss] .seg button.on{background:#111;color:#f4f4f1}
[data-theme=swiss] .pad .ic{stroke-width:2.2}
[data-theme=swiss] .pad button.dg{color:#111}
[data-theme=swiss] .stick{border:2px solid #111}[data-theme=swiss] .knob{background:#111}
[data-theme=swiss] .stats{gap:0}
[data-theme=swiss] .stat{border-left:1px solid var(--line2);border-radius:0;padding:2px 12px 8px}
[data-theme=swiss] .stat small{color:#111;font-weight:600}
[data-theme=swiss] .stat b{font-size:32px;font-weight:800;letter-spacing:-1.2px;line-height:1.1}
[data-theme=swiss] #estop{font-weight:800;letter-spacing:3px;border-radius:0}

/* ---------- console: monospace, sensors ---------- */
[data-theme=console] body{font-size:13px}
[data-theme=console] h1{font-size:13px;font-weight:700;letter-spacing:.5px;text-transform:uppercase}
[data-theme=console] h1 span{color:var(--selb)}
[data-theme=console] .pill{border-radius:0;font-size:11px;text-transform:uppercase}
[data-theme=console] .pill::before{border-radius:0}
[data-theme=console] select{border-radius:0}
[data-theme=console] #cSensors{display:block}
[data-theme=console] .modes .ic{display:none}
[data-theme=console] .modes .key{display:block;color:#8a8a8a;font-size:11px}
[data-theme=console] .modes button{text-transform:uppercase;font-size:11px;gap:2px;padding:9px 2px}
[data-theme=console] .modes button.on .key{color:var(--selfg)}
[data-theme=console] .stat{border:1px solid var(--line)}
[data-theme=console] .alert,[data-theme=console] .hud{border-radius:0}
[data-theme=console] .stick,[data-theme=console] .knob{border-radius:0}
[data-theme=console] .knob{background:var(--selb)}
[data-theme=console] #estop{font-weight:700;border-color:#ff4d4d}
/* ---------- iPhone (notch / Dynamic Island, home bar, landscape) ---------- */
html{-webkit-text-size-adjust:100%;text-size-adjust:100%}
body{overscroll-behavior:none;padding-left:env(safe-area-inset-left);padding-right:env(safe-area-inset-right)}
header{padding-top:calc(10px + env(safe-area-inset-top));padding-left:calc(12px + env(safe-area-inset-left));padding-right:calc(12px + env(safe-area-inset-right))}
#estop{left:calc(12px + env(safe-area-inset-left));right:calc(12px + env(safe-area-inset-right))}
button,select,input,label{touch-action:manipulation}
.pad,.stick,.knob{-webkit-user-select:none;user-select:none;-webkit-touch-callout:none}
@media(pointer:coarse){select{font-size:16px;height:32px}}
@media(pointer:coarse) and (max-width:480px){
 main{padding:10px;gap:10px}
 .pad{grid-template-columns:repeat(3,minmax(64px,84px));grid-template-rows:repeat(3,minmax(64px,84px));gap:8px}
 .stick{width:min(220px,62vw);height:min(220px,62vw)}
 .modes{gap:5px}.modes button{padding:12px 1px 10px;font-size:11px}
 label.sl{grid-template-columns:64px 1fr 44px}
 .sens2{grid-template-columns:1fr}
 #estop{padding:17px}
}
@media(pointer:coarse) and (orientation:landscape) and (max-height:500px){
 body{padding-bottom:calc(70px + env(safe-area-inset-bottom))}
 header{padding-top:6px;padding-bottom:6px}
 main{grid-template-columns:1.1fr 1fr;align-items:start}
 .left,.right{display:grid;gap:10px}
 #estop{padding:11px;max-width:none}
}
</style></head><body>
<svg width="0" height="0" style="position:absolute" aria-hidden="true">
 <symbol id="i-idle" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"/><path d="M10 9v6M14 9v6"/></symbol>
 <symbol id="i-manual" viewBox="0 0 24 24"><circle cx="12" cy="12" r="2.2"/><path d="M12 3v4M12 17v4M3 12h4M17 12h4M10 5l2-2 2 2M10 19l2 2 2-2M5 10l-2 2 2 2M19 10l2 2-2 2"/></symbol>
 <symbol id="i-line" viewBox="0 0 24 24"><path d="M6 19c0-4 3-5 6-7s6-3 6-7"/><circle cx="6" cy="19" r="1.6"/><circle cx="18" cy="5" r="1.6"/></symbol>
 <symbol id="i-avoid" viewBox="0 0 24 24"><rect x="3" y="9" width="4" height="6" rx="1"/><path d="M11 9a4 4 0 0 1 0 6M14.5 6.5a8 8 0 0 1 0 11M18 4a12 12 0 0 1 0 16"/></symbol>
 <symbol id="i-follow" viewBox="0 0 24 24"><circle cx="12" cy="12" r="8"/><circle cx="12" cy="12" r="3"/><path d="M12 2v3M12 19v3M2 12h3M19 12h3"/></symbol>
 <symbol id="i-chev" viewBox="0 0 24 24"><path d="m6 15 6-6 6 6"/></symbol>
 <symbol id="i-diag" viewBox="0 0 24 24"><path d="M7 17 17 7M9 7h8v8"/></symbol>
 <symbol id="i-stop" viewBox="0 0 24 24"><rect x="7" y="7" width="10" height="10" rx="1.5"/></symbol>
</svg>
<header>
  <h1>G7 Scout <span>&middot; CSE331 Group 7</span></h1>
  <div class="hdr">
    <div class="pills"><span id="cLink" class="pill">offline</span><span id="cStm" class="pill">STM32</span><span id="cTgt" class="pill">target</span></div>
    <label class="vh" for="theme">Theme</label>
    <select id="theme"><option value="graphite">Graphite</option><option value="cockpit">Cockpit</option><option value="swiss">Swiss</option><option value="console">Console</option></select>
  </div>
</header>
<main>
<div class="left">
  <section class="card" id="cVideo">
    <div class="view">
      <img id="cam" alt=""><img id="mask" alt="" hidden>
      <canvas id="ov" width="320" height="240"></canvas>
      <div class="nosig" id="nosig">Connecting to camera&hellip;</div>
      <div class="hud tl" id="hMode">--</div>
      <div class="hud tr live" id="hFps">-- fps</div>
      <div class="hud bl" id="hTgt">no target</div>
      <div class="hud br" id="hDist">-- cm</div>
      <div class="prox" id="prox"><span id="proxT"></span></div>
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
      <div class="stat"><small>STM32 frames</small><b id="sLink">--</b></div>
    </div>
    <div class="foot" id="sInfo">--</div>
  </section>

  <section class="card" id="cSys">
    <h2>System</h2>
    <div class="meters">
      <div class="meter"><span>Internal RAM</span><div class="mbar" title="bar: in use now; tick: peak since boot"><i id="mHeap"></i><b id="mHeapPk"></b></div><span id="vHeap">--</span></div>
      <div class="meter"><span>PSRAM</span><div class="mbar"><i id="mPs"></i></div><span id="vPs">--</span></div>
      <div class="meter"><span>App flash</span><div class="mbar"><i id="mApp"></i></div><span id="vApp">--</span></div>
    </div>
    <div class="sysinfo">
      <span>Lowest free RAM <b id="iMin">--</b></span><span>Uptime <b id="iUp">--</b></span>
      <span>Chip <b id="iTemp">--</b></span><span>WiFi <b id="iRssi">--</b></span><span>Phones on AP <b id="iCli">--</b></span>
    </div>
  </section>

  <section class="card" id="cSound">
    <div class="hrow"><h2>Sound</h2><span class="pill" id="sndPill">--</span></div>
    <div class="meters">
      <div class="meter"><span>Level</span><div class="mbar" title="bar: loudness now; light mark: room background; red mark: guard trigger level"><i id="sndBar"></i><b id="sndBg"></b><b id="sndTh" class="th"></b></div><span id="sndV">--</span></div>
    </div>
    <div class="hint" id="sndInfo">--</div>
    <div class="hrow" style="margin:14px 0 0"><h2>Guard</h2><button class="sm" id="bGuard">Arm</button></div>
    <label class="sl">Trigger<input id="gTh" type="range" min="6" max="40" value="20"><span id="gThV">+20</span></label>
    <div class="hint">While the car is parked, a sound this many dB above the room background takes a photo.</div>
    <div class="gal" id="gal"></div>
    <div class="tools" id="gTools" hidden><button class="sm" id="bGSeen">Dismiss alert</button><button class="sm" id="bGClear">Clear events</button></div>
  </section>

  <section class="card" id="cSensors">
    <h2>Sensors</h2>
    <div class="sens">
      <div><div class="hd" id="sonarHd">Sonar</div><canvas id="sonar" width="320" height="180" role="img" aria-label="Ultrasonic sweep"></canvas></div>
      <div class="sens2">
        <div><div class="hd" id="lineHd">Line S1&ndash;S5</div>
        <div class="cells" id="cells"><span></span><span></span><span></span><span></span><span></span></div></div>
        <div><div class="hd">Target x</div>
        <div class="xbar"><i id="xmark"></i></div></div>
      </div>
    </div>
  </section>
</div>

<div class="right">
  <section class="card" id="cMode">
    <h2>Mode</h2>
    <div class="modes" id="modes">
      <button data-m="1" aria-label="Idle"><svg class="ic"><use href="#i-idle"/></svg><span class="key">1</span><span class="lbl">Idle</span></button>
      <button data-m="2" aria-label="Manual"><svg class="ic"><use href="#i-manual"/></svg><span class="key">2</span><span class="lbl">Manual</span></button>
      <button data-m="3" aria-label="Line"><svg class="ic"><use href="#i-line"/></svg><span class="key">3</span><span class="lbl">Line</span></button>
      <button data-m="4" aria-label="Avoid"><svg class="ic"><use href="#i-avoid"/></svg><span class="key">4</span><span class="lbl">Avoid</span></button>
      <button data-m="5" aria-label="Follow"><svg class="ic"><use href="#i-follow"/></svg><span class="key">5</span><span class="lbl">Follow</span></button>
    </div>
    <small class="hint" id="mInfo">Waiting for the STM32&hellip;</small>
  </section>

  <section class="card" id="cDrive">
    <div class="hrow"><h2>Drive</h2>
      <div class="seg" role="group" aria-label="Drive control"><button id="dPad">Pad</button><button id="dStick">Stick</button></div></div>
    <div class="drive">
      <div class="pad" id="pad">
        <button class="dg" data-t="1" data-s="-0.6" aria-label="Forward left"><svg class="ic" style="transform:rotate(-90deg)"><use href="#i-diag"/></svg></button>
        <button data-t="1" data-s="0" aria-label="Forward"><svg class="ic"><use href="#i-chev"/></svg></button>
        <button class="dg" data-t="1" data-s="0.6" aria-label="Forward right"><svg class="ic"><use href="#i-diag"/></svg></button>
        <button data-t="0" data-s="-1" aria-label="Spin left"><svg class="ic" style="transform:rotate(-90deg)"><use href="#i-chev"/></svg></button>
        <button class="stop" data-t="0" data-s="0" aria-label="Stop"><svg class="ic"><use href="#i-stop"/></svg></button>
        <button data-t="0" data-s="1" aria-label="Spin right"><svg class="ic" style="transform:rotate(90deg)"><use href="#i-chev"/></svg></button>
        <button class="dg" data-t="-1" data-s="-0.6" aria-label="Back left"><svg class="ic" style="transform:rotate(180deg)"><use href="#i-diag"/></svg></button>
        <button data-t="-1" data-s="0" aria-label="Back"><svg class="ic" style="transform:rotate(180deg)"><use href="#i-chev"/></svg></button>
        <button class="dg" data-t="-1" data-s="0.6" aria-label="Back right"><svg class="ic" style="transform:rotate(90deg)"><use href="#i-diag"/></svg></button>
      </div>
      <div class="stick" id="stick" aria-label="Joystick: drag to drive"><div class="knob" id="knob"></div></div>
      <div class="side">
        <label class="sl">Speed<input id="spd" type="range" min="20" max="100" value="60"><span id="spdV">60%</span></label>
        <label class="sl">Straight trim<input id="trim" type="range" min="-25" max="25" value="0"><span id="trimV">0</span></label>
        <div class="hint">Car pulls left when driving straight? Move the trim right (slows the right wheel), and the other way round. Saved on the car.</div>
        <label class="hint"><input id="sonarOn" type="checkbox" checked> Sonar on (Manual and Line; Avoid and Follow always use it)</label>
        <label class="hint"><input id="assist" type="checkbox"> Brake assist: stop forward driving under 20 cm (Manual)</label>
        <label class="hint"><input id="lassist" type="checkbox"> Line assist: the line steers while you drive forward (Manual)</label>
        <label class="hint"><input id="snd" type="checkbox"> Sounds: obstacle beeps and alarms<b id="sndHint"></b></label>
        <label class="hint"><input id="voice" type="checkbox"> Voice warnings (&ldquo;Obstacle, 40 centimetres&rdquo;, &ldquo;Lost the target&rdquo;)</label>
        <div class="hint" id="padHint">Hold to drive. Let go to stop.</div>
        <div class="hint kbd">Keys: W A S D &middot; 1&ndash;5 modes &middot; Space stop &middot; M mask &middot; T theme</div>
      </div>
      <div class="stopSlot" id="stopSlot"></div>
    </div>
  </section>

  <details class="card" id="tuneBox">
    <summary>Band colour tuning</summary>
    <div class="presets" id="presets">
      <button data-h="35,85"><i style="background:#3fb950"></i>Green</button>
      <button data-h="5,22"><i style="background:#f97316"></i>Orange</button>
      <button data-h="22,35"><i style="background:#eab308"></i>Yellow</button>
      <button data-h="170,8"><i style="background:#ef4444"></i>Red</button>
      <button data-h="95,130"><i style="background:#3b82f6"></i>Blue</button>
      <button data-h="140,170"><i style="background:#ec4899"></i>Pink</button>
    </div>
    <div class="hue"><div class="sel" id="hs1"></div><div class="sel" id="hs2" hidden></div></div>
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
    <div class="tools"><button class="sm" id="bSave">Save settings</button><button class="sm" id="bMask2">Show mask</button><button class="sm" id="bFollow">Set follow distance</button></div>
    <div class="hint" id="fInfo"></div>
    <div class="foot">Pick a preset and turn on the mask: white is the blob being followed, grey is other matching colour that is ignored. Adjust until the band is one solid white blob. Raise Sat min if background
    colours leak in; lower Bright min in dim light. Save keeps the settings after a restart.
    <b>Set follow distance:</b> stand where the car should stop, band in view, and press it. Follow mode drives until the band looks that big.</div>
  </details>
</div>
</main>
<button id="estop">Emergency stop</button>
<script>
const $=id=>document.getElementById(id);
const root=document.documentElement;
const NAMES=['--','Idle','Manual','Line','Avoid','Follow'];
const THEMES={graphite:{stop:'Emergency stop',drive:'pad',tc:'#0b0c0e'},cockpit:{stop:'Stop',drive:'stick',tc:'#000000'},
  swiss:{stop:'Stop',drive:'pad',tc:'#f4f4f1'},console:{stop:'■ E-STOP  [space]',drive:'pad',tc:'#0a0a0a'}};
let thr=0,st=0,estop=0,estopReq=0,drvState=0,pendMode=0,pendShow=0,pendT=0,showMask=false,wasOffline=false,camT=0,col={};
const store=(k,v)=>{try{localStorage.setItem(k,v);}catch(e){}};
const load=k=>{try{return localStorage.getItem(k);}catch(e){return null;}};

// ---- themes
function applyTheme(t){
  if(!THEMES[t])t='graphite';
  root.dataset.theme=t;store('rc.theme',t);$('theme').value=t;$('tcolor').content=THEMES[t].tc;
  // cockpit puts the round STOP inside the drive sheet; other themes pin it to the bottom
  if(t==='cockpit')$('stopSlot').appendChild($('estop'));else document.body.appendChild($('estop'));
  setDrive(load('rc.drive')||THEMES[t].drive,false);
  stopLabel();
  const cs=getComputedStyle(root);['tgt','tline','sonar','line2','mute'].forEach(k=>col[k]=cs.getPropertyValue('--'+k).trim());
  drawSonar();
}
$('theme').onchange=e=>applyTheme(e.target.value);
function setDrive(d,save){root.dataset.drive=d;$('dPad').classList.toggle('on',d==='pad');$('dStick').classList.toggle('on',d==='stick');
  if(save)store('rc.drive',d);drive(0,0);}
$('dPad').onclick=()=>setDrive('pad',true);$('dStick').onclick=()=>setDrive('stick',true);
function stopLabel(){$('estop').textContent=estop?'Stopped · tap to release':THEMES[root.dataset.theme].stop;}

// ---- video. An <img> MJPEG stream doesn't recover by itself after the board restarts,
// so reconnect on error, when the link comes back online, or when no frame shows for 5 s.
function camConnect(){camT=Date.now();$('cam').src=`http://${location.hostname}:81/stream?t=${Date.now()}`;}
$('cam').onerror=()=>{$('nosig').hidden=false;setTimeout(camConnect,1000);};
$('cam').onload=()=>{$('nosig').hidden=true;};
camConnect();

function pill(el,txt,cls){el.textContent=txt;el.className='pill '+(cls||'');}
function alerts(list){$('alerts').innerHTML=list.map(([t,w])=>`<span class="alert${w?' w':''}">${t}</span>`).join('');}

// ---- sonar: keep the latest distance per servo angle and fade old ones
const sweep=new Array(181).fill(null);let lastSonar=null;
function drawSonar(){
  const c=$('sonar'),g=c.getContext('2d'),W=c.width,H=c.height,cx=W/2,cy=H-14,R=Math.min(cx-10,H-22),FULL=150,now=Date.now();
  g.clearRect(0,0,W,H);g.lineWidth=1;g.strokeStyle=col.line2||'#333';
  [1/3,2/3,1].forEach(f=>{g.beginPath();g.arc(cx,cy,R*f,Math.PI,0);g.stroke();});
  [30,60,90,120,150].forEach(a=>{const r=a*Math.PI/180;g.beginPath();g.moveTo(cx,cy);g.lineTo(cx+R*Math.cos(r),cy-R*Math.sin(r));g.stroke();});
  g.fillStyle=col.mute||'#888';g.font='11px '+getComputedStyle(document.body).fontFamily;g.textAlign='center';
  g.fillText('50',cx+R/3,cy+4);g.fillText('100',cx+2*R/3,cy+4);g.fillText('150 cm',cx+R-14,cy+4);g.textAlign='start';
  g.fillStyle=col.sonar||'#3fb950';
  for(let a=0;a<=180;a++){const p=sweep[a];if(!p)continue;const age=(now-p.t)/4000;if(age>1){sweep[a]=null;continue;}
    const r=Math.min(p.d,FULL)/FULL*R,ang=a*Math.PI/180;g.globalAlpha=1-age;
    g.beginPath();g.arc(cx+r*Math.cos(ang),cy-r*Math.sin(ang),p.d>=FULL?2:3.2,0,7);g.fill();}
  g.globalAlpha=1;
  if(lastSonar!=null){const ang=lastSonar*Math.PI/180;g.strokeStyle=col.sonar;g.lineWidth=1.5;g.beginPath();g.moveTo(cx,cy);g.lineTo(cx+R*Math.cos(ang),cy-R*Math.sin(ang));g.stroke();}
}

// ---- status render (10 Hz)
const CID=(()=>{try{let v=+sessionStorage.getItem('rc.cid');if(!v){v=(crypto.getRandomValues(new Uint32Array(1))[0]%2000000000)+1;sessionStorage.setItem('rc.cid',v);}return v;}catch(e){return (Date.now()%2000000000)+1;}})();
// ---- obstacle warnings: banner, beeps, voice. Manual never blocks unless Brake assist is ticked.
//   Manual (2): amber under 50 cm, red under 20 cm or when it would hit within 1 s. Beeps while driving forward or
//               closing in (quiet when parked next to a wall).
//   Avoid  (4): same zones, beeps whenever in one (the car drives itself). No "closing fast" alarm: it brakes itself.
//   Follow (5): red under 20 cm only (the person is meant to be close). Voice says when the band is lost or found.
// Sounds is the master switch (beeps and voice); Voice can be turned off on its own. Both remembered per browser.
const WARN_CM=50,DANGER_CM=20;
let distHist=[],prox={lvl:0,fast:false,beep:false,dist:0,t:0},actx=null,nextBeep=0,lastSay={},followSt='',lineSt='';
const snd=$('snd'),voice=$('voice');
snd.checked=(load('rc.snd')??load('rc.beep'))!=='0';voice.checked=load('rc.voice')!=='0';voice.disabled=!snd.checked;
snd.onchange=()=>{store('rc.snd',snd.checked?1:0);voice.disabled=!snd.checked;
  if(!snd.checked)try{speechSynthesis.cancel();}catch(e){}unlockSound();};
voice.onchange=()=>{store('rc.voice',voice.checked?1:0);unlockSound();};
function unlockSound(){                                    // browsers allow sound only after a tap or key press
  try{if(!actx)actx=new (window.AudioContext||window.webkitAudioContext)();if(actx.state==='suspended')actx.resume();}catch(e){}
  try{if(!unlockSound.sp&&window.speechSynthesis){speechSynthesis.speak(new SpeechSynthesisUtterance(''));unlockSound.sp=1;}}catch(e){}
}
['pointerdown','keydown'].forEach(ev=>addEventListener(ev,unlockSound));
function tone(f,ms,at){if(!actx||actx.state!=='running')return;const o=actx.createOscillator(),g=actx.createGain(),t=at||actx.currentTime;
  o.frequency.value=f;g.gain.setValueAtTime(.15,t);g.gain.exponentialRampToValueAtTime(.001,t+ms/1000);
  o.connect(g).connect(actx.destination);o.start(t);o.stop(t+ms/1000+.01);}
function say(text,key,gap){
  if(!snd.checked||!voice.checked||!window.speechSynthesis||document.hidden)return;
  const now=Date.now();if(lastSay[key]&&now-lastSay[key]<gap)return;lastSay[key]=now;
  try{speechSynthesis.cancel();const u=new SpeechSynthesisUtterance(text);u.lang='en-US';u.rate=1.1;speechSynthesis.speak(u);}catch(e){}}
function proximity(dist,mode,now,flags,line){
  const zones=mode===2||mode===4,follow=mode===5,ok=(zones||follow)&&dist!=null;
  distHist.push([now,dist]);distHist=distHist.filter(x=>now-x[0]<700);
  let v=0;const old=distHist[0];
  if(ok&&old&&old[1]!=null&&now-old[0]>300)v=(old[1]-dist)*1000/(now-old[0]);   // closing speed, cm/s (+ = closer)
  const fast=ok&&mode===2&&v>15&&dist/v<1&&dist<WARN_CM*2;                          // would hit within 1 s
  const lvl=!ok?0:(dist<DANGER_CM||fast)?2:(zones&&dist<WARN_CM)?1:0;
  const p=$('prox');p.className='prox'+(lvl===2?' red':lvl===1?' amber':'');
  $('proxT').textContent=lvl===0?'':fast&&dist>=DANGER_CM?`BRAKE · ${dist} cm`:lvl===2?`TOO CLOSE · ${dist} cm`:`Obstacle · ${dist} cm`;
  if(lvl===2&&prox.lvl<2)buzz();
  if(fast&&!prox.fast)say('Brake!','fast',2000);                                   // voice on the way in only
  else if(lvl===2&&prox.lvl<2)say('Too close','red',2500);
  else if(lvl===1&&prox.lvl===0)say(`Obstacle, ${Math.max(20,Math.round(dist/5)*5)} centimetres`,'amber',4000);
  prox={lvl,fast,dist,t:now,beep:lvl>0&&(mode!==2||thr>0||v>5)};
  // Follow: say when the band is lost (searching / waiting) and when it is found again
  const fs=!follow?'':flags&8?'search':flags&16?'wait':'follow';
  if(fs!==followSt&&follow){
    if(fs==='search')say('Lost the target, searching','search',1500);
    else if(fs==='wait')say('Waiting for the target','wait',1500);
    else if(followSt)say('Target found','found',1500);}
  followSt=fs;
  // Line mode: say when the line is lost, when the car gave up, and when it is found again
  const ls=mode!==3?'':(line&32)?'nc':flags&64?'black':flags&32?'wait':flags&2?'search':'line';
  if(ls!==lineSt&&mode===3){
    if(ls==='search')say('Lost the line, searching','lsearch',1500);
    else if(ls==='wait')say('Line lost, stopped','lwait',1500);
    else if(ls==='black')say('Line sensor sees black everywhere','lblack',3000);
    else if(ls==='nc')say('Line sensor not connected','lnc',3000);
    else if(lineSt)say('Line found','lfound',1500);}
  lineSt=ls;
  $('sndHint').textContent=snd.checked&&(!actx||actx.state!=='running')?' (tap the page once to allow sound)':'';
}
setInterval(()=>{                                          // beep rhythm, independent of the 10 Hz status updates
  if(!snd.checked||!prox.beep||document.hidden||Date.now()-prox.t>1000||!actx||actx.state!=='running')return;
  const now=performance.now();if(now<nextBeep)return;
  if(prox.fast){tone(2600,90);tone(1700,90,actx.currentTime+.11);nextBeep=now+240;}    // two-tone alarm: brake!
  else if(prox.lvl===2){tone(2300,70);nextBeep=now+140;}                              // rapid: too close
  else{tone(1900,70);nextBeep=now+180+(prox.dist-DANGER_CM)*20;}                      // 50 cm: every 0.78 s .. 20 cm: 0.18 s
},25);
function render(j){
  if(!estopReq&&!!j.app.e!==!!estop){estop=j.app.e?1:0;showStop();}
  drvState=j.app.drv||0;
  const now=Date.now(),theme=root.dataset.theme;
  pill($('cLink'),'online','ok');
  pill($('cStm'),j.stm.v?'STM32':'no STM32',j.stm.v?'ok':'bad');
  pill($('cTgt'),j.tgt.v?'target':'no target',j.tgt.v?'ok':'');
  $('hdRow').style.display=j.cam.hwjpeg?'flex':'none';
  const img=$('cam');if(img.naturalWidth>0)$('nosig').hidden=true;
  else if(now-camT>5000){$('nosig').hidden=false;camConnect();}

  const mode=j.stm.v?j.stm.mode:0;
  const sonarOff=!$('sonarOn').checked&&(mode===2||mode===3);       // switched off on the page: not triggered
  const dist=j.stm.v&&j.stm.dist<255&&!sonarOff?j.stm.dist:null;
  const v=j.stm.v&&j.stm.batt>0?j.stm.batt:null;
  const pct=v==null?0:Math.max(0,Math.min(100,Math.round((v-6.4)/2*100)));   // 2S Li-ion: 6.4 V empty .. 8.4 V full
  $('hMode').textContent=j.stm.v?NAMES[mode]||mode:'no STM32';
  $('hFps').textContent=j.fps.toFixed(0)+' fps';
  $('hTgt').textContent=j.tgt.v?(theme==='cockpit'?`x ${j.tgt.x>0?'+':''}${j.tgt.x} · ${j.tgt.sz}`:`target x ${j.tgt.x>0?'+':''}${j.tgt.x}  size ${j.tgt.sz}`):'no target';
  $('hDist').textContent=sonarOff?'sonar off':dist==null?'-- cm':dist+' cm';
  proximity(dist,mode,now,j.stm.v?j.stm.flags:0,j.stm.v?j.stm.line:0);
  $('sMode').textContent=j.stm.v?NAMES[mode]||mode:'--';
  $('sDist').textContent=sonarOff?'off':dist==null?'--':dist+' cm';
  $('sBatt').textContent=v==null?'--':`${v.toFixed(1)} V`;
  $('sBattBar').style.width=pct+'%';$('sBattBar').style.background=pct<20?'var(--bad)':pct<45?'var(--warn)':'var(--ok)';
  $('sTgt').textContent=j.tgt.v?`x ${j.tgt.x}`:'none';
  $('sFps').textContent=`${j.fps.toFixed(0)} / ${j.tfps.toFixed(0)}`;
  $('sLink').textContent=j.stm.v?String(j.stm.ok):'--';
  $('sInfo').textContent=`Camera ${j.cam.name} · tracked px ${j.tgt.px} · frames to STM32 ${j.tx} · bad from STM32 ${j.stm.bad}`+
    (j.wifi.sta?` · home WiFi ${j.wifi.sta}`:'');
  sysCard(j);sndCard(j.snd);

  // sensors (console theme shows them; data comes from STM32 telemetry, see docs/protocol.md)
  if(j.stm.v&&dist!=null){const a=j.stm.servo<=180?j.stm.servo:90;sweep[a]={d:dist,t:now};lastSonar=a;}
  $('sonarHd').textContent='Sonar'+(sonarOff?' · off':dist!=null?' · '+dist+' cm':'');
  [...$('cells').children].forEach((c,i)=>c.classList.toggle('on',j.stm.v&&!!(j.stm.line&(1<<i))));
  const lineNC=j.stm.v&&!!(j.stm.line&32);   // STM32: sensor pins not driven (no 5 V or a loose wire)
  $('lineHd').textContent='Line S1\u2013S5'+(lineNC?' \u00b7 not connected':'');
  $('xmark').style.left=(j.tgt.v?50+j.tgt.x/2:50)+'%';$('xmark').style.opacity=j.tgt.v?1:.25;
  if(theme==='console')drawSonar();

  // alerts (STM32 flags: bit0 obstacle stop, bit1 line lost, bit2 low battery)
  const a=[];
  if(estop)a.push(['E-STOP active \u2014 tap the stop button to release',0]);
  if(drvState===2)a.push([(thr||st)?'Another phone is driving \u2014 wait until it lets go':'Watching \u2014 another phone is driving',1]);
  if(j.app.agent>0)a.push(['Claude driving \u2014 press stop or the pad to take over',1]);
  if(!j.stm.v)a.push(['STM32 not responding',1]);
  if(j.stm.v&&(j.stm.flags&1))a.push(['Obstacle — stopped',0]);
  if((mode===3||(mode===2&&$('lassist').checked))&&lineNC)a.push(['Line sensor not connected \u2014 check its 5 V, GND and OUT wires',0]);
  else if(mode===3&&j.stm.v&&(j.stm.flags&64))a.push(['Line: black under every sensor \u2014 car lifted, or the sensor is too high (needs about 3 mm)',0]);
  else if(mode===3&&j.stm.v&&(j.stm.flags&32))a.push(['Line lost \u2014 stopped. Put the car back on the line',0]);
  else if(j.stm.v&&(j.stm.flags&2))a.push(['Line lost \u2014 turning to find it',1]);
  if(mode===2&&j.stm.v&&(j.stm.flags&128))a.push(['Line assist: the line is steering',1]);
  if(j.stm.v&&((j.stm.flags&4)||(v!=null&&v<6.8)))a.push(['Battery low',0]);
  if(mode===5&&j.stm.v&&(j.stm.flags&8))a.push(['Follow: band lost \u2014 turning to find it',1]);
  else if(mode===5&&j.stm.v&&(j.stm.flags&16))a.push(['Follow: waiting \u2014 show the band to the camera',1]);
  else if(mode===5&&!j.tgt.v)a.push(['Follow: band not in view',1]);
  const sn=j.snd;
  if(sn&&sn.ok){if(sn.ev<gSeen)gSeen=0;                       // board restarted: event ids start again
    if(sn.ev>gSeen&&sn.evAge>=0)a.push([`Guard: sound detected ${ago(sn.evAge)} \u2014 see Sound`,0]);
    else if(sn.guard)a.push([sn.lis?'Guard armed':'Guard armed \u2014 waits for the car to be parked',1]);}
  alerts(a);

  if(pendShow&&(mode===pendShow||now-pendT>1500))pendShow=0;
  document.querySelectorAll('#modes button').forEach(b=>{const m=+b.dataset.m;
    b.classList.toggle('on',j.stm.v&&m===mode);b.classList.toggle('pend',m===pendShow&&m!==mode);});
  $('mInfo').textContent=!j.stm.v?'STM32 not connected: mode buttons and driving need it.':
    {1:'Idle: motors off.',2:'Manual: drive with the controls below.',3:'Line: following the black line. Put the car on the line first.',4:'Avoid: driving around obstacles.',5:'Follow: following the coloured band. Stand where it should stop and press Set follow distance (Tracking).'}[mode]||'';
  const dimCtl=j.stm.v&&mode!==2;
  $('pad').classList.toggle('dim',dimCtl);$('stick').classList.toggle('dim',dimCtl);
  $('padHint').innerHTML=dimCtl?'<b>Switch to Manual</b> to drive.':'Hold to drive. Let go to stop.';

  // overlay, in 320x240 to match the video (canvas and image crop the same way in cockpit)
  const c=$('ov').getContext('2d');c.clearRect(0,0,320,240);
  c.strokeStyle='rgba(255,255,255,.35)';c.lineWidth=1;c.beginPath();c.moveTo(160,110);c.lineTo(160,130);c.moveTo(150,120);c.lineTo(170,120);c.stroke();
  if(j.tgt.v){const[b0,b1,b2,b3]=j.tgt.b.map(n=>n*2),cx=160+j.tgt.x*1.6;
    c.strokeStyle=col.tline||'#d4a72c';c.lineWidth=1.5;c.beginPath();c.moveTo(cx,0);c.lineTo(cx,240);c.stroke();
    c.strokeStyle=col.tgt||'#3fb950';c.lineWidth=2.5;
    if(theme==='cockpit'){const L=Math.max(8,Math.min(18,(b2-b0)/3));c.beginPath();
      [[b0,b1,1,1],[b2,b1,-1,1],[b0,b3,1,-1],[b2,b3,-1,-1]].forEach(([x,y,sx,sy])=>{c.moveTo(x+sx*L,y);c.lineTo(x,y);c.lineTo(x,y+sy*L);});c.stroke();}
    else c.strokeRect(b0,b1,b2-b0,b3-b1);}
  if(!tuneInit){tuneInit=true;fillTune(j.cfg);}
  if(j.cfg.trim!==undefined)showTrim(j.cfg.trim);
  lastTgt=j.tgt;if(!fMsgT||now-fMsgT>3000)$('fInfo').textContent=j.cfg.fsz?`Follow distance: band size ${j.cfg.fsz}`+(j.tgt.v?` (now ${j.tgt.sz})`:''):'';
}
// ---- System card: bars turn amber at 70 % and red at 85 %
const KB=b=>Math.round(b/1024)+' KB',MB=b=>(b/1048576).toFixed(1)+' MB';
function meter(bar,val,used,total,fmt){const p=total?Math.min(100,used/total*100):0;const e=$(bar);
  e.style.width=p+'%';e.style.background=p>85?'var(--bad)':p>70?'var(--warn)':'var(--ok)';
  $(val).textContent=total?`${fmt(used)} / ${fmt(total)}`:'--';return p;}
function sysCard(j){const r=j.res;if(!r)return;
  meter('mHeap','vHeap',r.heapT-r.heap,r.heapT,KB);
  $('mHeapPk').style.left=(r.heapT?(r.heapT-r.heapMin)/r.heapT*100:0)+'%';
  meter('mPs','vPs',r.psT-r.ps,r.psT,MB);meter('mApp','vApp',r.app,r.appT,MB);
  const u=r.up,h=Math.floor(u/3600),m=Math.floor(u%3600/60),sec=u%60;
  $('iMin').textContent=KB(r.heapMin);$('iUp').textContent=`${h}:${String(m).padStart(2,'0')}:${String(sec).padStart(2,'0')}`;
  $('iTemp').textContent=r.temp>-50?r.temp.toFixed(0)+' °C':'--';
  $('iRssi').textContent=j.wifi.sta?j.wifi.rssi+' dBm':'AP only';$('iCli').textContent=j.wifi.clients;}
// ---- Sound card + guard mode. Bar range: -90 dBFS (silence) .. -20 dBFS (very loud)
let gEv=-1,gSeen=+load('rc.gseen')||0,gThTimer=0,gThBusy=0;
const ago=s=>s<60?s+' s ago':s<3600?Math.floor(s/60)+' min ago':Math.floor(s/3600)+' h ago';
const dbP=d=>Math.max(0,Math.min(100,(d+90)/70*100));
function sndCard(s){
  if(!s||!s.ok){$('sndInfo').textContent='Microphone not available.';pill($('sndPill'),'no mic','bad');return;}
  const lis=!!s.lis,bar=$('sndBar');
  bar.style.width=dbP(s.db)+'%';bar.style.background=lis?'var(--ok)':'var(--mute)';
  $('sndV').textContent=s.db.toFixed(0)+' dB';
  $('sndBg').style.display=lis?'':'none';$('sndBg').style.left=dbP(s.bg)+'%';
  $('sndTh').style.display=lis&&s.guard?'':'none';$('sndTh').style.left=dbP(Math.max(s.bg+s.th,-60))+'%';
  pill($('sndPill'),!s.parked?'paused':lis?'listening':'settling',lis?'ok':'');
  $('sndInfo').textContent=!s.parked?'Paused while the motors run: they drown out everything.':
    !lis?'Car just stopped: waiting 2 s for it to settle.':
    `Room background ${s.bg.toFixed(0)} dB`+(s.guard?` \u00b7 guard triggers at ${Math.max(s.bg+s.th,-60).toFixed(0)} dB`:'');
  $('bGuard').textContent=s.guard?'Disarm':'Arm';$('bGuard').classList.toggle('armed',!!s.guard);
  if(!gThBusy){$('gTh').value=s.th;$('gThV').textContent='+'+s.th;}
  if(s.ev!==gEv){const fresh=gEv>=0&&s.ev>gEv;gEv=s.ev;loadGuard();
    if(fresh)try{navigator.vibrate&&navigator.vibrate([200,100,200]);}catch(e){}}
}
async function loadGuard(){try{const g=await (await fetch('/guard',{cache:'no-store'})).json();const now=Date.now();
  $('gal').innerHTML=g.events.map(e=>{const t=new Date(now-e.age*1000).toLocaleTimeString([],{hour:'2-digit',minute:'2-digit',second:'2-digit'});
    return `<a href="/guard.jpg?id=${e.id}" target="_blank" class="${e.id>gSeen?'new':''}">${e.photo?`<img src="/guard.jpg?id=${e.id}" alt="Guard photo ${e.id}">`:'<i></i>'}${t} \u00b7 ${e.db} dB</a>`;}).join('');
  $('gTools').hidden=!g.events.length;}catch(e){}}
$('bGuard').onclick=()=>{fetch('/guard?arm='+($('bGuard').classList.contains('armed')?0:1));buzz();};
$('gTh').oninput=()=>{gThBusy=1;$('gThV').textContent='+'+$('gTh').value;clearTimeout(gThTimer);
  gThTimer=setTimeout(async()=>{await fetch('/guard?th='+$('gTh').value);gThBusy=0;},200);};
$('bGSeen').onclick=()=>{gSeen=Math.max(gEv,0);store('rc.gseen',gSeen);loadGuard();};
$('bGClear').onclick=async()=>{await fetch('/guard?clear=1');gSeen=Math.max(gEv,0);store('rc.gseen',gSeen);loadGuard();};

async function tick(){
  try{
    let q=`/cmd?t=${thr}&s=${st}&c=${CID}`+($('assist').checked?'':'&o=1')+($('sonarOn').checked?'':'&so=1')+
      ($('lassist').checked?'&la=1':'');
    if(estopReq===1)q+='&e=1';else if(estopReq===2)q+='&r=1';estopReq=0;
    if(pendMode){q+=`&m=${pendMode}`;pendMode=0;}
    const r=await fetch(q,{cache:'no-store'});render(await r.json());
    if(wasOffline){wasOffline=false;camConnect();}
  }catch(e){pill($('cLink'),'offline','bad');wasOffline=true;}
  setTimeout(tick,100);
}

// ---- modes
const buzz=()=>{try{navigator.vibrate&&navigator.vibrate(15);}catch(e){}};
function setMode(m){pendMode=m;pendShow=m;pendT=Date.now();buzz();}
document.querySelectorAll('#modes button').forEach(b=>b.onclick=()=>setMode(+b.dataset.m));
// ---- driving: pad, joystick, keyboard
const spd=()=>+$('spd').value;
$('spd').oninput=()=>$('spdV').textContent=spd()+'%';
// Sensor switches (kept in this browser). Sonar off also turns Brake assist off: there is nothing to brake on.
$('sonarOn').checked=load('rc.sonar')!=='0';$('lassist').checked=load('rc.lassist')==='1';
const sonarSw=()=>{$('assist').disabled=!$('sonarOn').checked;if(!$('sonarOn').checked)$('assist').checked=false;};
$('sonarOn').onchange=()=>{store('rc.sonar',$('sonarOn').checked?1:0);sonarSw();buzz();};
$('lassist').onchange=()=>{store('rc.lassist',$('lassist').checked?1:0);buzz();};
sonarSw();
// Straight trim: saved on the T-SIMCam, sent to the STM32 twice a second (applies in every driving mode).
let trimTimer=0,trimBusy=0;
const trimTxt=v=>v>0?`R ${v}%`:v<0?`L ${-v}%`:'0';
function showTrim(v){if(trimBusy)return;$('trim').value=v;$('trimV').textContent=trimTxt(v);}
$('trim').oninput=()=>{const v=+$('trim').value;$('trimV').textContent=trimTxt(v);trimBusy=1;clearTimeout(trimTimer);
  trimTimer=setTimeout(async()=>{try{await fetch('/config?trim='+v+'&save=1');}catch(e){}setTimeout(()=>trimBusy=0,500);},300);};
function drive(t,s){thr=Math.round(t*spd());st=Math.round(s*spd());}
document.querySelectorAll('#pad button').forEach(b=>{
  const go=e=>{e.preventDefault();try{b.setPointerCapture(e.pointerId);}catch(x){}drive(+b.dataset.t,+b.dataset.s);b.classList.add('on');buzz();};
  const stop=()=>{drive(0,0);b.classList.remove('on');};
  b.addEventListener('pointerdown',go);['pointerup','pointercancel','lostpointercapture'].forEach(ev=>b.addEventListener(ev,stop));
  b.addEventListener('contextmenu',e=>e.preventDefault());
});
(()=>{const s=$('stick'),k=$('knob');let id=null;
  const move=e=>{const r=s.getBoundingClientRect(),R=r.width/2-24;let dx=e.clientX-r.left-r.width/2,dy=e.clientY-r.top-r.height/2;
    const d=Math.hypot(dx,dy);if(d>R){dx*=R/d;dy*=R/d;}
    k.style.transform=`translate(${dx}px,${dy}px)`;
    // Steer: wide dead zone, then a square curve, so a thumb pushing "up" a little to one side still drives straight.
    const t=-dy/R,sv=dx/R,u=Math.max(0,(Math.abs(sv)-.15)/.85);drive(Math.abs(t)<.08?0:t,Math.sign(sv)*u*u);};
  const end=()=>{id=null;k.classList.remove('drag');k.style.transform='';drive(0,0);};
  s.addEventListener('pointerdown',e=>{e.preventDefault();id=e.pointerId;try{s.setPointerCapture(id);}catch(x){}k.classList.add('drag');move(e);buzz();});
  s.addEventListener('pointermove',e=>{if(e.pointerId===id)move(e);});
  ['pointerup','pointercancel','lostpointercapture'].forEach(ev=>s.addEventListener(ev,e=>{if(e.pointerId===id)end();}));
  s.addEventListener('contextmenu',e=>e.preventDefault());})();
const keys={};const km={w:[1,0],arrowup:[1,0],s:[-1,0],arrowdown:[-1,0],a:[0,-1],arrowleft:[0,-1],d:[0,1],arrowright:[0,1]};
function keyDrive(){let t=0,s=0;for(const k in keys)if(keys[k]&&km[k]){t+=km[k][0];s+=km[k][1];}
  const T=Math.sign(t),S=Math.sign(s);drive(T,S*(T?0.6:1));keyShow(T,S);}
// Show held keys on screen: light the matching pad button, and move the joystick knob.
function keyShow(T,S){
  $('pad').querySelectorAll('button').forEach(b=>{if(b.classList.contains('stop'))return;
    b.classList.toggle('on',(T||S)&&Math.sign(+b.dataset.t)===T&&Math.sign(+b.dataset.s)===S);});
  const st=$('stick'),kn=$('knob');if(kn.classList.contains('drag'))return;
  const R=st.getBoundingClientRect().width/2-24;
  kn.style.transform=T||S?`translate(${S*R*(T?0.6:1)}px,${-T*R}px)`:'';}
addEventListener('keydown',e=>{if(e.target.tagName==='INPUT'||e.target.tagName==='SELECT')return;const k=e.key.toLowerCase();
  if(km[k]){keys[k]=1;keyDrive();e.preventDefault();}
  else if(k===' '){toggleStop();e.preventDefault();}
  else if(k>='1'&&k<='5')setMode(+k);
  else if(k==='m')toggleMask();
  else if(k==='t'){const n=Object.keys(THEMES);applyTheme(n[(n.indexOf(root.dataset.theme)+1)%n.length]);}});
addEventListener('keyup',e=>{keys[e.key.toLowerCase()]=0;keyDrive();});
addEventListener('blur',()=>{for(const k in keys)keys[k]=0;drive(0,0);});
document.addEventListener('visibilitychange',()=>{if(document.hidden)drive(0,0);});
// E-STOP is latched on the car: pressing sets it for every page, only an explicit release clears it.
function toggleStop(){estopReq=estop?2:1;estop=estop?0:1;showStop();buzz();}
function showStop(){$('estop').classList.toggle('on',!!estop);stopLabel();}
$('estop').onclick=toggleStop;
// ---- mask view
function toggleMask(){showMask=!showMask;$('mask').hidden=!showMask;
  ['bMask','bMask2'].forEach(id=>$(id).textContent=showMask?'Show camera':'Show mask');if(showMask)maskLoop();}
$('bMask').onclick=toggleMask;$('bMask2').onclick=toggleMask;
function maskLoop(){if(!showMask)return;const m=$('mask');m.onload=m.onerror=()=>setTimeout(maskLoop,250);m.src='/mask.bmp?'+Date.now();}
// ---- colour tuning
let tuneInit=false,tuneTimer=0,lastTgt=null,fMsgT=0;
$('bFollow').onclick=async()=>{fMsgT=Date.now();
  if(!lastTgt||!lastTgt.v){$('fInfo').textContent='Hold the band in view first.';return;}
  const sz=lastTgt.sz;await fetch('/config?fsz='+sz+'&save=1');buzz();
  $('fInfo').textContent=`Follow distance set: the car stops when the band looks this big (size ${sz}).`;};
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

applyTheme(root.dataset.theme);
tick();
</script></body></html>)HTML";
