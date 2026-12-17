// Test the actual embedded DSP/timing functions without browser or JUCE.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const html=fs.readFileSync(require('node:path').join(__dirname,'../UI/index.html'),'utf8');
const js=html.split('<script>')[1].split('</script>')[0];
const context=vm.createContext({console,Float32Array,Math,Number});
function section(from,to){return js.slice(js.indexOf(from),js.indexOf(to,js.indexOf(from)));}
vm.runInContext(`
const SR=48000,clamp=(n,a,b)=>Math.max(a,Math.min(b,n));
let tempo=140,fit=true,mode='listen',rate=8,modifier='normal',fxOnly=true,spaceBars=.5,spaceTarget='word';
let capturePosition={musical:true,timed:true,originBeat:8,captureBpm:140,numerator:4,denominator:4};
let a=.12,b=.3,take=[new Float32Array(SR),new Float32Array(SR)],cache=null,levels=Array(32).fill(100);
for(let ch of take)for(let i=0;i<ch.length;i++)ch[i]=.2*Math.sin(i*.05);
let s={repeats:3,length:73,build:42,tone:0};
for(let k of ['rush','tape','arp','octave','dirt','phone','wide','pan','space'])s[k]={on:false,value:65,choice:0};
function bpm(){return tempo}function shape(){return 1}function repeatFx(k){return s[k].on?s[k].value/100:0}function phoneBand(){return [500,2600]}
`+section('function formatBeat(', 'function stop(){'),context);
const run=code=>vm.runInContext(code,context);
const near=(x,y,tol=1e-8)=>assert.ok(Math.abs(x-y)<tol,`${x} != ${y}`);
function check(){
  const p=run('plan()');
  assert.ok(p.placement);
  near(p.placement.startBeat+p.outputLead*run('bpm()')/60,p.placement.anchorBeat,run('bpm()')/60/48000);
  if(run('fit&&mode!=="raw"')){
    near(p.placement.startBeat/p.placement.grid,Math.round(p.placement.startBeat/p.placement.grid));
    near(p.t/p.grid,Math.round(p.t/p.grid));
  }
  return p;
}
let p=check();near(p.placement.sourceBeat,8+.12*140/60);
assert.match(run('formatBeat(8)'),/Takt 3 · Beat 1/);
let wet=run('cache=null;getRender()[0]');
assert.ok(wet.some(x=>Math.abs(x)>.01));
assert.ok(Math.abs(wet.length-Math.round(p.outputLead*48000))<=1);
run('fxOnly=false;cache=null');
let dry=run('getRender()[0]');
assert.ok(dry.length>wet.length);
assert.ok(dry.slice(Math.round(p.outputLead*48000)+100).some(x=>Math.abs(x)>.01));
run('fxOnly=true;s.space.on=true;s.space.choice=2;cache=null');
p=check();assert.ok(p.rev>p.t);
run('modifier="trip"');check();
run('modifier="dot"');check();
run('modifier="full"');check();
run('modifier="normal";tempo=123');p=check();near(p.placement.sourceBeat,8+.12*140/60);
run('mode="context";fxOnly=false');check();
run('mode="listen";fit=false');check();
run('fit=true;capturePosition.originBeat=.5;tempo=140;fxOnly=true;cache=null');
p=check();assert.equal(p.placement.startBeat,0);assert.equal(p.placement.clipped,true);assert.ok(p.adjustFrames<0);
assert.ok(run('getRender()[0].length')>0);
run('capturePosition=null;cache=null');assert.equal(run('plan().placement'),null);
console.log('PASS: grid, timing, FX ONLY, reverse riser, triplet/dotted/full, tempo changes, clipping at zero and unknown position');
