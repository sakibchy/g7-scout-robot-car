// Tests the control page's obstacle warnings (banner, beeps, voice) with a fake page: node tsimcam/tools/test_warnings.js
const fs=require('fs'),vm=require('vm');
const src=fs.readFileSync(require('path').join(__dirname,'..','src','page.h'),'utf8');
const block=src.slice(src.indexOf('// ---- obstacle warnings: banner'),src.indexOf('function render(j){'));
const els={},spoken=[],tones=[];let interval=null,perf=0,clock=0;
const el=id=>els[id]||(els[id]={id,checked:false,disabled:false,className:'',textContent:''});
const ctx={$:el,load:k=>null,store:()=>{},buzz:()=>{},thr:0,addEventListener:()=>{},document:{hidden:false},
  Date:{now:()=>clock},performance:{now:()=>perf},setInterval:f=>{interval=f;},Math,
  window:{speechSynthesis:{}},SpeechSynthesisUtterance:function(t){this.text=t;},
  speechSynthesis:{cancel(){},speak(u){if(u.text)spoken.push(u.text);}}};
ctx.window.AudioContext=function(){this.state='running';this.currentTime=0;this.destination={};
  this.createOscillator=()=>({frequency:{},connect:x=>x,start(){},stop(){},set f(v){}});
  this.createGain=()=>({gain:{setValueAtTime(){},exponentialRampToValueAtTime(){}},connect:x=>x});this.resume=()=>{};};
const origOsc=null;
vm.createContext(ctx);vm.runInContext(block+';this.proximity=proximity;this.unlockSound=unlockSound;this.getProx=()=>prox;',ctx);
ctx.unlockSound();
// count tones by wrapping tone()
vm.runInContext('const _t=tone;tone=(f,ms,at)=>{__tones.push(f);};',Object.assign(ctx,{__tones:tones}));
function feed(mode,d,ms,step,flags=0){for(let t=0;t<ms;t+=step){clock+=step;ctx.proximity(typeof d==='function'?d(t):d,mode,clock,flags);}}
function beepsFor(ms){tones.length=0;for(let t=0;t<ms;t+=25){perf+=25;interval();}return tones.slice();}
const P=()=>ctx.getProx(),B=()=>els.prox.className+' | '+els.proxT.textContent;
function report(name){console.log(name.padEnd(46),'|',B().padEnd(34),'| beeping',P().beep);}
spoken.length=0;
ctx.thr=0;feed(2,30,2000,100);report('Manual, parked at 30 cm, no input');
let b=beepsFor(2000);console.log('   beeps in 2 s:',b.length);
ctx.thr=60;feed(2,40,1000,100);report('Manual, W held, 40 cm (steady)');
b=beepsFor(2000);console.log('   beeps in 2 s:',b.length,'(expect ~5: every 0.58 s)');
ctx.thr=60;feed(2,25,1000,100);b=beepsFor(2000);console.log('   at 25 cm, beeps in 2 s:',b.length,'(every 0.28 s)');
ctx.thr=0;feed(2,200,1000,100);report('Manual, clear 200 cm');
ctx.thr=60;feed(2,t=>Math.round(95-t/10),600,100);report('Manual, closing 100 cm/s from 95 cm');
b=beepsFor(1000);console.log('   tones in 1 s:',b.length,'freqs',[...new Set(b)].join('/'));
ctx.thr=0;feed(2,15,600,100);report('Manual, 15 cm');
ctx.thr=0;feed(4,200,500,100);feed(4,45,800,100);report('Avoid, 45 cm, no input');
ctx.thr=0;feed(5,200,500,100);feed(5,40,800,100);report('Follow, person at 40 cm');
feed(5,15,500,100);report('Follow, 15 cm');
feed(1,10,500,100);report('Idle, 10 cm');
console.log('spoken so far:',JSON.stringify(spoken));spoken.length=0;
feed(5,80,300,100,16);feed(5,80,2000,100,0);feed(5,80,2000,100,8);feed(5,80,2000,100,16);
console.log('Follow states wait->follow->search->wait spoken:',JSON.stringify(spoken));
els.snd.checked=false;ctx.thr=60;feed(2,30,600,100);console.log('Sounds off: beeps in 2 s:',beepsFor(2000).length);
