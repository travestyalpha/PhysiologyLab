TEXT(R"PAGE(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; base-uri 'none'">
<title>PhysiologyLab · Trial record</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#ecf1f4;color:#152e40;font:15px/1.5 "Segoe UI",sans-serif;font-variant-numeric:tabular-nums}main,header>div{max-width:1150px;margin:auto;padding:26px 34px}
header{background:#11293a;color:white;border-top:5px solid #18cbb5}header small{color:#7decd9}small,h3{font-weight:700;letter-spacing:.1em;text-transform:uppercase;font-size:12px}h1{font-size:clamp(25px,4vw,36px);margin:10px 0 1px;letter-spacing:-.03em}h2{font-size:20px;margin:0 0 10px}h3{margin:0 0 7px;color:#176b68}
aside{float:right;text-align:right;line-height:2.2}#state{background:#23495a;border-radius:6px;padding:6px 14px;font-weight:600}header p{color:#c7dbe6;margin:5px 0}section,article{background:white;border-radius:11px;border:1px solid #d3dfe6;padding:20px 23px;margin:0 0 16px;overflow:auto}.pair{display:grid;gap:16px;grid-template-columns:1fr 1fr}.pair article{border-top:4px solid #087e79}.pair article+article{border-color:#975621}
button,select{border:1px solid #a2b6c2;background:white;font:600 14px "Segoe UI";color:#132f41;padding:8px 13px;border-radius:6px;cursor:pointer}button:hover,select:hover{background:#d2f3ed}button:focus-visible,input:focus-visible,select:focus-visible{outline:3px solid #1a9d91}#play{background:#126c69;color:white;border-color:#126c69}p{margin:6px 0}.fine,td span{font-size:13px;color:#496272}b{font-weight:650}.row{display:flex;align-items:center;gap:12px;flex-wrap:wrap}.row>*{margin:0}.spread{justify-content:space-between}input{flex:1;min-width:110px;accent-color:#087e79}svg{display:block;width:100%;margin:10px 0}svg text{font:13px "Segoe UI";fill:#4f6575}.stats{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;background:#f1f6f8;padding:11px 16px;border-radius:7px}.stats strong{display:block;font-size:21px}.stats>div:nth-child(1){color:#07645e}.stats>div:nth-child(2){color:#8d4c1b}table{width:100%;border-collapse:collapse;font-size:14px}th,td{text-align:right;padding:7px 9px;border-bottom:1px solid #e2eaee}th{color:#385667;background:#f1f6f8}th:first-child,td:first-child,.events td:last-child,.events th:last-child{text-align:left}.events td:first-child{width:115px}.events td:nth-child(2){text-align:left;width:160px}td span{display:block}a{color:#016f69}footer{overflow-wrap:anywhere;color:#496272;font-size:13px}#note{margin:10px 0 0}
button:focus-visible,select:focus-visible,input:focus-visible,a:focus-visible{outline:3px solid #1470c5;outline-offset:3px}
@media(max-width:720px){main,header>div{padding:14px}.pair{grid-template-columns:1fr;gap:0}section,article{padding:13px}aside{float:none;display:flex;gap:12px;align-items:center}aside br{display:none}.stats{font-size:12px}.stats strong{font-size:16px}}
@media print{@page{margin:13mm;size:auto}body{background:white;font-size:10pt}main,header>div{padding:6px}header,header small,header p,#state{background:white;color:#142c3e}button,input,.controls{display:none}.events td{font-size:8pt}#events{break-inside:avoid}section,article{padding:10px;border:0;overflow:visible;margin:0 0 10px}tr,article,svg,.summary,#playback{break-inside:avoid}h2,h3{break-after:avoid}td,th{padding:3px;font-size:9pt}td span,.fine{font-size:8pt}.pair{grid-template-columns:1fr 1fr}a{color:inherit}select{appearance:none;border:0}#playback{break-before:avoid}*{print-color-adjust:exact}}
</style></head><body>
<header><div><aside><span id="state"></span><br><button id="print">Print / PDF</button></aside>
<small id="brand"></small><h1 id="name"></h1><p id="plan"></p><p id="reason"></p></div></header>
<main>
<section><h3>Learning objective</h3><b id="objective"></b><p id="comparison"></p><p class="fine" id="limit"></p></section>
<div id="outcomes" class="pair"></div>
<section id="playback"><div class="row spread"><h2>Recorded comparison</h2><select id="channel" aria-label="Trend channel"></select></div>
<div class="stats" id="readings"></div><svg id="plot" viewBox="0 0 1000 207" role="img" aria-label="Selected trend. A solid, B dashed."></svg>
<div class="row"><button id="play">Replay</button><button id="prev" aria-label="Previous sample">−</button><input id="seek" type="range" min="0" step="1" aria-label="Recorded time"><button id="next" aria-label="Next sample">+</button><b id="clock"></b></div>
<p id="note"></p><p class="fine" id="caption"></p></section>
<div id="summaries"></div>
<section class="summary"><h2>Recorded actions and observations</h2><p id="actionsHint" class="fine"></p><div id="events"></div></section>
<section id="context"><h2>Evidence and limits</h2></section><footer id="meta"></footer>
</main><script id="run" type="application/json">@@DATA@@</script>
<script>)PAGE")
TEXT(R"PAGE(
'use strict';
const d=JSON.parse(document.getElementById('run').textContent), $=id=>document.getElementById(id), tracks=d.tracks, channels=d.channels;
const set=(id,text)=>$(id).textContent=text, add=(p,tag,text,cls='')=>{const e=document.createElement(tag);e.textContent=text;e.className=cls;p.append(e);return e};
const states=['Alert','Impaired','Confused','Unresponsive','Dead'], label=i=>'AB'[i]+'  /  '+tracks[i].name;
const fmt=(c,v)=>v==null?'—':c===5?states[v]:v.toFixed(channels[c].digits);
const pad=x=>String(Math.floor(x)).padStart(2,'0'), time=s=>{const t=Math.round(s*100);return (t>=360000?pad(t/360000)+':':'')+pad(t%360000/6000)+':'+pad(t%6000/100)+'.'+pad(t%100)};
const table=(root,head,cls='')=>{const t=add(root,'table','',cls),h=t.createTHead().insertRow();head.forEach(v=>add(h,'th',v));return t.createTBody()};
set('state',d.status);set('brand','PhysiologyLab    /    '+d.audience+'    /    '+(d.branch?'Delay comparison':d.maturity||'Trial record'));
set('name',d.case);set('plan',[d.environment,d.endpoint].filter(Boolean).join('    ·    '));set('reason',d.reason);
set('objective',d.objective||'Incomplete record');set('comparison',(d.variable?'Compare '+d.variable+'. ':'')+(d.comparison||'Only available observations are shown.'));set('limit',d.review);
document.title=d.case+' · '+d.id.slice(0,8);$('print').onclick=()=>window.print();
const events=d.events.map(e=>[e.s,e.track<0?'Both':label(e.track),e.action]);
tracks.forEach((t,i)=>{
 const card=add($('outcomes'),'article','');add(card,'h3',label(i));add(card,'b',t.outcome||(!t.rows.length?'No samples':'Observation record'));
 (t.sites||[]).forEach(v=>add(card,'p',v));add(card,'p',t.equipment,'fine');
 /*full*/if(t.profile){add(card,'p',t.profile.massKg+' kg · '+t.profile.bloodMlPerKg+' mL/kg · '+t.exertionMET+' MET · stress '+t.stress,'fine');
 add(card,'p',t.observed+(d.branch?'':' · scene '+t.sceneSeconds.toFixed(2)+' s'+(t.nominalSpeedMps?' · nominal '+t.nominalSpeedMps.toFixed(2)+' m/s':'')+(t.peakImpulseNs?' · peak solver impulse '+t.peakImpulseNs.toFixed(2)+' N·s':'')),'fine')}/*end*/
 const section=add($('summaries'),'section','','summary');add(section,'h2',label(i)+'  /  '+(t.outcome?'Simulated outcomes':'Observed readings'));
 add(section,'p','Times use the patient clock. First and last refer to the available samples. A dash means no reading.','fine');
 const body=table(section,['Signal','First','Low','High','Last']);
 channels.forEach((c,k)=>{
  const rr=body.insertRow();rr.insertCell().textContent=c.name+' · '+c.unit;
  const a=t.rows.filter(r=>r[4+k]!=null);let lo=a[0],hi=lo;
  for(const r of a){if(r[4+k]<lo[4+k])lo=r;if(r[4+k]>hi[4+k])hi=r}
  for(const r of [a[0],lo,hi,a.at(-1)]){const cell=rr.insertCell();cell.textContent=r?fmt(k,r[4+k]):'—';if(r)add(cell,'span',time(r[0]))}
 });
 /*full*/(t.interventions||[]).forEach(e=>events.push([e.simulatedSeconds,label(i),'Model · '+e.event.replace('EHumanCare::','')+(e.injuryId?' / site '+e.injuryId:'')]));/*end*/
});
events.sort((a,b)=>a[0]-b[0]);const log=table($('events'),['Time','Track','Event'],'events');
for(const e of events){const r=log.insertRow();[time(e[0]),e[1],e[2]].forEach(x=>r.insertCell().textContent=x)}
set('actionsHint','Time jumps advance model time. A check records the available observations. The patient clock can differ from animation time.');
const ctx=$('context');add(ctx,'p',d.limits);add(ctx,'p',d.guideline);/*full*/if(d.scope)add(ctx,'p',d.scope);
if(d.pmid){const a=add(ctx,'a','Context study · PubMed '+d.pmid);a.href='https://pubmed.ncbi.nlm.nih.gov/'+d.pmid+'/';a.rel='noopener';a.target='_blank'}
if(d.randomness)add(ctx,'p','Seed '+d.seed+' · '+d.randomness);
if(d.overrides)add(ctx,'p','Instructor access · '+(d.overrides.join(' / ')||'No overrides'));/*end*/
add(ctx,'p',d.sources,'fine');add(ctx,'p','All readings are synthetic. The linked literature is optional for offline review.','fine');
set('meta',[d.id,d.parent?'Parent '+d.parent:'',d.startUtc+' → '+d.endUtc,d.build,d.model,'Unreal '+d.engine,d.schema].filter(Boolean).join('   ·   '));

)PAGE")
TEXT(R"PAGE(const axis=[...new Set(tracks.flatMap(t=>t.rows.map(r=>r[0])))].sort((a,b)=>a-b);
const start=axis[0]||0,end=axis.at(-1)||0,X=v=>89+893*(v-start)/Math.max(.00001,end-start);
const select=$('channel'),seek=$('seek'),svg=$('plot');let channel=d.branch?8:d.referenceId==='external'?15:d.referenceId==='cold'?1:d.referenceId==='fall'?10:0,timer;
channels.forEach((c,i)=>{const opt=add(select,'option',c.name+' · '+c.unit);opt.value=i});
select.value=channel;seek.max=Math.max(0,axis.length-1);seek.value=seek.max;
const find=(a,t)=>{let l=0,h=a.length;while(l<h){let m=(l+h)>>1;if(a[m][0]<=t)l=m+1;else h=m}return a[l-1]};
const ns='http://www.w3.org/2000/svg',shape=(tag,attrs,text='')=>{const e=document.createElementNS(ns,tag);for(const k in attrs)e.setAttribute(k,attrs[k]);e.textContent=text;svg.append(e);return e};
let cursor;
function draw(){
 const c=channel;svg.replaceChildren();let low=Infinity,high=-Infinity;
 for(const t of tracks)for(const r of t.rows)if(r[4+c]!=null){low=Math.min(low,r[4+c]);high=Math.max(high,r[4+c])}
 if(!isFinite(low)){low=0;high=1;shape('text',{x:400,y:78},'No recorded measurements')}
 if(c===5){low=0;high=4}else if(low===high){low-=.5;high+=.5}
 const Y=v=>166-(v-low)*144/(high-low);
 for(let j=0;j<5;j++){const v=low+(high-low)*j/4,y=Y(v);
 shape('line',{x1:89,x2:982,y1:y,y2:y,stroke:'#dfebee'});shape('text',{x:80,y:y+4,'text-anchor':'end'},c===5?states[v]:v.toFixed(Math.max(channels[c].digits,high-low<4?2:0)))}
 shape('text',{x:89,y:194},time(start));shape('text',{x:982,y:194,'text-anchor':'end'},time(end));
 for(const [s] of events)if(s>=start&&s<=end)shape('path',{d:'M'+X(s)+' 9v10',stroke:'#cc7e12','stroke-width':2});
 tracks.forEach((t,i)=>{
  let path='',dots='',last=null,n=0;
  for(const r of t.rows){
   const v=r[4+c];if(r[1]||v==null)last=null;if(v==null)continue;
   const x=X(r[0]).toFixed(2),y=Y(v).toFixed(2),discrete=d.audience==='Learner'&&'MCP'.includes(r[2][c]);
   if(last&&!discrete){path+=c===5?'H'+x+'V'+y:'L'+x+' '+y}
   else {path+='M'+x+' '+y;dots+='M'+x+' '+y+'h.1'}
   last=discrete?null:r;n++;
  }
  const color=i?'#ab5818':'#007d78';
  shape('path',{d:path,stroke:color,fill:'none','stroke-width':i?2.4:3,'stroke-dasharray':i?'7 4':'none'});
  if(n)shape('path',{d:dots,stroke:color,'stroke-width':i?5:7,'stroke-linecap':'round'});
 });
 cursor=shape('line',{y1:12,y2:171,stroke:'#122b3d','stroke-width':1.3});refresh()
}
function refresh(){
 const t=axis[+seek.value]??0,c=channel;set('clock',time(t));cursor.setAttribute('x1',X(t));cursor.setAttribute('x2',X(t));
 const vals=tracks.map(track=>{const r=find(track.rows,t);return r&&Math.abs(r[0]-t)<1e-6?r[4+c]:null});
 const out=$('readings');out.replaceChildren();
 const diff=vals.includes(null)?'—':c===5?(vals[0]===vals[1]?'Same state':'Different states'):fmt(c,vals[1]-vals[0]);
 [fmt(c,vals[0]),fmt(c,vals[1]),diff].forEach((v,i)=>{const a=add(out,'div',i<2?label(i):'B − A · matched time');add(a,'strong',v)});
 const ev=find(events,t+1e-7);set('note',ev?time(ev[0])+'   /   '+ev[1]+'   /   '+ev[2]:'');
}
function stop(){clearInterval(timer);timer=null;set('play','Replay')}
function move(n){seek.value=+seek.value+n;refresh()}
$('play').onclick=()=>{if(timer){stop();return}if(+seek.value>=+seek.max)seek.value=0;refresh();set('play','Pause');
 timer=setInterval(()=>{move(Math.max(1,Math.ceil(axis.length/500)));if(+seek.value>=+seek.max)stop()},45)};
$('next').onclick=()=>{stop();move(1)};$('prev').onclick=()=>{stop();move(-1)};
select.onchange=()=>{channel=+select.value;draw()};seek.oninput=()=>{stop();refresh()};
set('caption','A solid · B dashed · Gold ticks mark events. Step through recorded times. The last sample at a shared timestamp wins. Blank values have no measurement at that time. Playback speed follows sample count.');
if(axis.length)draw();else $('playback').hidden=true;
/*full*/
if(tracks.every(t=>t.final)){
 const box=document.createElement('section');$('summaries').before(box);box.id='balance';
 add(box,'h2','Blood volume · mL');
 const tbody=table(box,['Patient','Onset','Ongoing','Internal','External','Total lost','Replaced','In circulation']);
 tracks.forEach((t,i)=>{const b=t.final,r=tbody.insertRow();r.insertCell().textContent=label(i);
 for(const v of [b.initialLossLitres,b.totalBloodLostLitres-b.initialLossLitres,b.internalLossLitres,b.externalLossLitres,b.totalBloodLostLitres,b.bloodReplacedLitres,b.bloodLitres])r.insertCell().textContent=(v*1000).toFixed(1);
 const delta=b.normalBloodLitres+b.bloodReplacedLitres+b.plasmaReplenishedLitres+b.regeneratedLitres-b.totalBloodLostLitres-b.bloodLitres;
 add(box,'p',label(i)+' · Refill '+((b.plasmaReplenishedLitres+b.regeneratedLitres)*1000).toFixed(2)+' mL · Balance error '+(Math.abs(delta)*1000).toFixed(5)+' mL'+(d.branch?'':' · Estimated on floor '+(t.floorLitres*1000).toFixed(1)+' mL'),'fine');
 });
 add(box,'p','Onset plus ongoing and internal plus external each give total loss. Floor transfer is a subset of external loss. Refill and replacement affect circulating volume.','fine');
}
/*end*/
)PAGE")
TEXT(R"PAGE(
/*full*/
if(tracks.every(t=>t.fall)&&tracks.some(t=>t.fall.poses.length)){
 const s=document.createElement('section');$('outcomes').before(s);s.id='drop';
 const head=add(s,'div','','row spread');add(head,'h2','Impact review');add(head,'b','Recorded joints  /  ¼ speed','fine');
 const screen=add(s,'canvas','');screen.width=1920;screen.height=614;screen.style.cssText='width:100%;display:block;margin:14px 0;border-radius:8px';
 const g=screen.getContext('2d');g.scale(2,2);
 const controls=add(s,'div','','row'),run=add(controls,'button','Replay impact'),step=add(controls,'button','First contact'),pos=add(controls,'input',''),stamp=add(controls,'b',''),rotate=add(controls,'button','Rotate');
 run.id='impactPlay';pos.type='range';pos.min=0;pos.step=.0001;pos.setAttribute('aria-label','Seconds after release');
 const first=tracks.map(t=>t.fall.contacts[0]?.sceneS-t.fall.releaseS).filter(Number.isFinite);
 const duration=Math.max(...tracks.map(t=>(t.fall.poses.at(-1)?.[0]??t.fall.releaseS)-t.fall.releaseS),0);
 const atImpact=first.length?Math.min(...first):0;pos.max=duration;pos.value=atImpact+.02;
 let angle=.65,playing=0,picked=null,close=true;
 const zoom=add(controls,'button','Full height');zoom.onclick=()=>{close=!close;zoom.textContent=close?'Full height':'Impact zoom';render()};
 const bones=[[0,1],[1,2],[2,3],[3,4],[2,5],[5,6],[6,7],[2,8],[8,9],[9,10],[0,11],[11,12],[12,13],[0,14],[14,15],[15,16]];
 const summary=add(s,'div','','pair');summary.style.marginTop='12px';
 const probes=tracks.map((t,i)=>{
  const f=t.fall,card=add(summary,'article',''),h=f.contacts[0];
  add(card,'h3',label(i)+' · '+f.surface+' · '+f.mode);
  add(card,'b',f.requested+' requested  /  '+(h?.region||'Unknown')+' first');
  add(card,'p',f.match+' · '+(h?h.bone+' · '+(h.sceneS-f.releaseS).toFixed(3)+' s after release':'No hit')+(f.fallback?' · TIMEOUT':''));
  add(card,'p',t.peakImpulseNs.toFixed(2)+' N·s peak · '+f.peakTravelCm.toFixed(2)+' cm travel · '+f.peakReboundCm.toFixed(2)+' cm rebound','fine');
  const list=add(card,'select','');list.style.maxWidth='100%';list.setAttribute('aria-label',label(i)+' contact');
  const unique=new Set(),peak=f.contacts.reduce((a,h)=>!a||Math.hypot(...h.impulseNs)>Math.hypot(...a.impulseNs)?h:a,null);
  f.contacts.forEach((hit,k)=>{
   if(!unique.has(hit.bone)||hit.siteId||hit===peak){
    const o=add(list,'option',((hit.sceneS-f.releaseS)*1000).toFixed(0)+' ms · '+hit.bone+(hit.siteId?' · site '+hit.siteId:'')+(hit===peak?' · peak':''));
    o.value=k;unique.add(hit.bone)
   }
  });
  const detail=add(card,'p','','fine');
  function inspect(go){
   const hit=f.contacts[+list.value];if(!hit){detail.textContent='No resolved contacts';return}
   const v=hit.approachMps;
   detail.textContent=hit.region+' · '+(v==null?'Velocity missing':v.toFixed(2)+' m/s closing')+' · '+Math.hypot(...hit.impulseNs).toFixed(2)+' N·s · score '+(hit.score?.toFixed(1)??'—')+(hit.offPad?' · off pad':'');
   if(go){pauseDrop();picked=[i,hit];pos.value=hit.sceneS-f.releaseS+.0001;render()} else if(!hit.beforeMps){ detail.textContent+=' · unmeasured velocity'; }
  }
  list.onchange=()=>inspect(true);inspect(false);
  add(card,'div',f.contacts.length+' callbacks · '+f.omitted+' omitted · '+f.poses.length+' poses','fine');
  if(f.assigned)add(card,'div','Assigned · '+f.assigned,'fine');
  if(f.gameFrames?.length){
   const speeds=[...new Set(f.gameFrames.map(r=>r[2]))], dt=f.gameFrames.map(r=>r[1]*1000);
   const lo=Math.min(...dt).toFixed(2),hi=Math.max(...dt).toFixed(2);
   add(card,'div','Live '+speeds.join('× / ')+'× · game frame '+lo+(lo===hi?'':'–'+hi)+' ms','fine');
  }
  return list
 });
 function render(){
  const time=+pos.value;stamp.textContent='+'+time.toFixed(3)+' s';
  g.fillStyle='#122b3d';g.fillRect(0,0,960,307);
  tracks.forEach((t,i)=>{
   const f=t.fall,now=time+f.releaseS,frame=find(f.poses,now+.000051),left=i*480,color=i?'#ffc37f':'#58dfce';
   g.save();g.beginPath();g.rect(left,0,480,307);g.clip();g.translate(left,0);
   g.fillStyle=color;g.font='bold 14px Segoe UI';g.fillText((i?'B':'A')+'    '+f.surface,15,24);
   const base=225/(180+100*f.heightM),zoomAlpha=close?Math.min(1,Math.max(0,(time-atImpact+.20)/.21)):0;
   const scale=base+zoomAlpha*(1.22-base),project=(x,y,z)=>[236+scale*((x+100)*Math.cos(angle)-y*Math.sin(angle)),267-30*zoomAlpha-scale*z+scale*.17*((x+100)*Math.sin(angle)+y*Math.cos(angle))];
   function line(a,b,c,w){g.strokeStyle=c;g.lineWidth=w;g.lineCap='round';g.beginPath();g.moveTo(...a);g.lineTo(...b);g.stroke()}
   function dot(p,c,r){g.fillStyle=c;g.beginPath();g.arc(...p,r,0,Math.PI*2);g.fill()}
   const pad=-(frame?.[1]||0);
   for(let x=-350;x<=50;x+=50)line(project(x,-190,pad),project(x,190,pad),'#2b4758',1);
   for(let y=-180;y<=180;y+=45)line(project(-360,y,pad),project(70,y,pad),'#2b4758',1);
   line(project(-360,185,pad),project(70,185,pad),color,2);
   if(frame){
    const points=f.joints.map((_,j)=>project(...frame.slice(2+3*j,5+3*j)));
    for(const [a,b] of bones)line(points[a],points[b],a<3?'#ecf1f4':color,Math.max(3,(a<3?17:9)*scale));
    points.forEach((p,j)=>dot(p,j===4?'#ecf1f4':'#a6cad6',j===4?Math.max(5,scale*11):2));
    const h=picked?.[0]===i?picked[1]:findHit(f.contacts,now);
    if(h&&Math.abs(h.sceneS-now)<.18){
     const p=project(h.pointCm[0],h.pointCm[1]-(i?210:-210),h.pointCm[2]);
     dot(p,'#ffaa3e66',15);dot(p,'#ffd08b',5);
     g.fillStyle='#fff';g.font='bold 13px Segoe UI';g.fillText(h.bone+'    '+Math.hypot(...h.impulseNs).toFixed(1)+' N·s',165,25)
    }
   }
   g.restore()
  });
  g.fillStyle='#456275';g.fillRect(480,0,1,307)
 }
 function findHit(hits,now){let best=null;for(const h of hits){if(h.sceneS>now+.00005)break;if(now-h.sceneS<.06&&(!best||Math.hypot(...h.impulseNs)>Math.hypot(...best.impulseNs)))best=h}return best}
 function pauseDrop(){cancelAnimationFrame(playing);playing=0;run.textContent='Replay impact'}
 run.onclick=()=>{if(playing){pauseDrop();return}picked=null;const zero=performance.now();run.textContent='Pause';
  function tick(ts){pos.value=(ts-zero)/4000;render();if(+pos.value>=duration-.0001)pauseDrop();else playing=requestAnimationFrame(tick)}
  playing=requestAnimationFrame(tick)};
 pos.oninput=()=>{pauseDrop();picked=null;render()};step.onclick=()=>{pauseDrop();picked=null;pos.value=atImpact+.0001;render()};
 rotate.onclick=()=>{angle+=Math.PI/4;render()};render();
 add(s,'p','Select a first bone contact, peak or injury site to inspect the recorded frame. Each lane starts at its own release.','fine');
 add(s,'p',tracks[0].fall.sampling,'fine');
 if(tracks[0].fall.mode==='Physics')add(s,'p',tracks[0].fall.rules,'fine')
}
/*end*/
</script></body></html>)PAGE")
