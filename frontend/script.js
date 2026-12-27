const body = document.getElementById('jobsBody');
let jobs = [
  {name:'A',type:'Training',arrival:0,duration:2,powerKW:20,priority:2,deadline:6},
  {name:'B',type:'Inference',arrival:0,duration:1,powerKW:8,priority:5,deadline:3},
  {name:'C',type:'Batch',arrival:1,duration:1,powerKW:10,priority:3,deadline:5}
];
const DEFAULT_TEMP=[35,34,32,30,28,27,26,25,24,23,22,21,20,19,19,20,22,24,27,30,32,34,35,36];
const DEFAULT_HUM=[70,65,60,55,50,48,45,45,45,42,40,38,35,35,36,38,40,42,45,50,55,60,65,70];
let temperature=[...DEFAULT_TEMP], humidity=[...DEFAULT_HUM];
const hourLabel=h=>{const v=(14+h)%24, ap=v>=12?'PM':'AM';return `${v%12||12} ${ap}`;};
function renderEnvironment(){
  document.getElementById('environmentBody').innerHTML=temperature.map((t,i)=>`<tr><td>${i}</td><td>${hourLabel(i)}</td><td><input type="number" min="-20" max="60" step=".1" data-env="temperature" data-hour="${i}" value="${t}"></td><td><input type="number" min="0" max="100" step=".1" data-env="humidity" data-hour="${i}" value="${humidity[i]}"></td></tr>`).join('');
}
document.getElementById('environmentBody').addEventListener('change',e=>{const k=e.target.dataset.env;if(!k)return;const i=Number(e.target.dataset.hour),v=Number(e.target.value);if(!Number.isFinite(v)){showError('Enter a valid environment value.');return;} (k==='temperature'?temperature:humidity)[i]=v;});
document.getElementById('resetEnvironment').addEventListener('click',()=>{temperature=[...DEFAULT_TEMP];humidity=[...DEFAULT_HUM];renderEnvironment();clearError();});
const esc = s => String(s).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
function renderJobs(){
  body.innerHTML = jobs.map((j,i)=>`<tr data-i="${i}">
    <td><input class="name-input" data-k="name" value="${esc(j.name)}" maxlength="30"></td>
    <td><select data-k="type"><option ${j.type==='Training'?'selected':''}>Training</option><option ${j.type==='Inference'?'selected':''}>Inference</option><option ${j.type==='Batch'?'selected':''}>Batch</option></select></td>
    <td><input type="number" min="0" max="48" data-k="arrival" value="${j.arrival}"></td>
    <td><input type="number" min="1" max="24" data-k="duration" value="${j.duration}"></td>
    <td><input type="number" min=".1" max="10000" step=".1" data-k="powerKW" value="${j.powerKW}"></td>
    <td><select data-k="priority">${[1,2,3,4,5].map(n=>`<option ${j.priority===n?'selected':''}>${n}</option>`).join('')}</select></td>
    <td><input type="number" min="0" max="72" data-k="deadline" value="${j.deadline}"></td>
    <td><button class="remove" title="Remove workload" data-remove="${i}">×</button></td>
  </tr>`).join('');
  document.getElementById('mJobs').textContent=jobs.length;
}
body.addEventListener('change',e=>{
  const tr=e.target.closest('tr'); if(!tr || !e.target.dataset.k) return;
  const i=+tr.dataset.i, k=e.target.dataset.k;
  jobs[i][k]=['arrival','duration','powerKW','priority','deadline'].includes(k)?Number(e.target.value):e.target.value;
});
body.addEventListener('click',e=>{
  if(e.target.dataset.remove!==undefined){jobs.splice(+e.target.dataset.remove,1);renderJobs();}
});
document.getElementById('addJob').addEventListener('click',()=>{
  if(jobs.length>=20){showError('A maximum of 20 workloads is supported.');return;}
  jobs.push({name:'Job '+(jobs.length+1),type:'Training',arrival:0,duration:1,powerKW:5,priority:3,deadline:8});renderJobs();
renderEnvironment();
});
function showError(msg){const el=document.getElementById('error');el.textContent=msg;el.classList.remove('hidden');}
function clearError(){document.getElementById('error').classList.add('hidden');}
const fmt=(n,d=2)=>Number(n).toFixed(d);
function updateCard(prefix,r){
  document.getElementById(prefix+'Water').innerHTML=fmt(r.water)+' <small>L</small>';
  document.getElementById(prefix+'Energy').textContent=fmt(r.energy);
  document.getElementById(prefix+'Span').textContent=r.makespan;
  document.getElementById(prefix+'Miss').textContent=r.violations;
}
function renderTimeline(fcfs,aqua){
  const all=[...fcfs.entries,...aqua.entries];
  const min=0, max=Math.max(12,...all.map(e=>e.finish),...all.map(e=>e.start));
  const scale=(v)=>((v-min)/(max-min))*100;
  const ticks=Array.from({length:Math.min(9,max+1)},(_,i)=>i*Math.ceil(max/8));
  const axis=`<div class="time-axis"><div></div><div class="ticks">${ticks.map(t=>`<span>${timeAt(t)}</span>`).join('')}</div></div>`;
  const lane=(name,entries,cls)=>`<div class="lane"><div class="lane-name">${name}</div><div class="track">${entries.map(e=>`<div class="job-block ${cls}" style="left:${scale(e.start)}%;width:${Math.max(.8,scale(e.finish)-scale(e.start))}%" title="${esc(e.name)}: ${e.startLabel}–${e.finishLabel}">${esc(e.name)}</div>`).join('')}</div></div>`;
  document.getElementById('timeline').classList.remove('empty');
  document.getElementById('timeline').innerHTML=axis+lane('FCFS',fcfs.entries,'fcfs')+lane('AquaSched',aqua.entries,'aqua');
}
function timeAt(h){let mins=(14*60+h*60)%(24*60),hr=Math.floor(mins/60),suffix=hr>=12?'PM':'AM';return `${hr%12||12} ${suffix}`;}
function renderRows(fcfs,aqua){
  const rows=[];
  for(const [name,r] of [['FCFS',fcfs],['AquaSched',aqua]]){
    for(const e of r.entries) rows.push(`<tr><td><b>${name}</b></td><td>${esc(e.name)}</td><td>${e.startLabel}</td><td>${e.finishLabel}</td><td>${fmt(e.energy)} kWh</td><td>${fmt(e.water)} L</td><td><span class="${e.missed?'bad':'good'}">${e.missed?'MISSED':'Met'}</span></td></tr>`);
  }
  document.getElementById('resultRows').innerHTML=rows.join('');
}
function svgLineChart(points, key, color, maxValue, suffix=''){
  const W=620,H=190,L=42,R=12,T=12,B=30, iw=W-L-R, ih=H-T-B;
  const max=Math.max(1,maxValue||Math.max(...points.map(p=>p[key])));
  const coords=points.map((p,i)=>[L+(i/(Math.max(1,points.length-1)))*iw,T+ih-(p[key]/max)*ih]);
  const line=coords.map((c,i)=>`${i?'L':'M'}${c[0].toFixed(1)},${c[1].toFixed(1)}`).join(' ');
  const labels=points.map((p,i)=>i%4===0?`<text x="${coords[i][0]}" y="${H-8}" text-anchor="middle">${esc(p.time)}</text>`:'').join('');
  return `<svg viewBox="0 0 ${W} ${H}" role="img" aria-label="${key} line chart"><line x1="${L}" y1="${T+ih}" x2="${W-R}" y2="${T+ih}" stroke="#dce6e8"/><line x1="${L}" y1="${T}" x2="${L}" y2="${T+ih}" stroke="#dce6e8"/><path d="${line}" fill="none" stroke="${color}" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"/><path d="${line} L${coords.at(-1)[0]},${T+ih} L${coords[0][0]},${T+ih} Z" fill="${color}" opacity=".09"/>${coords.filter((_,i)=>i%3===0).map(c=>`<circle cx="${c[0]}" cy="${c[1]}" r="3.5" fill="${color}"/>`).join('')}<text x="5" y="${T+5}">${max}${suffix}</text>${labels}</svg>`;
}
function renderCharts(data){
  const water=Math.max(data.fcfs.water,data.aqua.water,1), pct=Math.max(5,water*1.12);
  document.getElementById('waterChart').classList.remove('empty-chart');
  document.getElementById('waterChart').innerHTML=`<div class="bar-chart"><div class="bar-row"><span>FCFS</span><div class="bar-track"><i class="bar-fcfs" style="width:${data.fcfs.water/pct*100}%"></i></div><b>${fmt(data.fcfs.water)} L</b></div><div class="bar-row"><span>AquaSched</span><div class="bar-track"><i class="bar-aqua" style="width:${data.aqua.water/pct*100}%"></i></div><b>${fmt(data.aqua.water)} L</b></div></div>`;
  const env=data.environment;
  document.getElementById('environmentChart').classList.remove('empty-chart');
  document.getElementById('environmentChart').innerHTML=`<div class="chart-legend"><span><i class="legend-line temp-line"></i> Temperature °C</span><span><i class="legend-line hum-line"></i> Humidity %</span></div><div class="svg-chart">${svgLineChart(env,'temperature','#d58b42',Math.max(40,...env.map(x=>x.temperature)),'°')}</div><div class="svg-chart secondary-line">${svgLineChart(env,'humidity','#4d8eb8',100,'%')}</div>`;
  document.getElementById('intensityChart').classList.remove('empty-chart');
  document.getElementById('intensityChart').innerHTML=`<div class="svg-chart">${svgLineChart(env,'intensity','#138b80',Math.max(...env.map(x=>x.intensity))*1.12,'')}</div>`;
}
document.getElementById('runBtn').addEventListener('click',async()=>{
  clearError();
  const btn=document.getElementById('runBtn');btn.disabled=true;btn.textContent='Running simulation…';
  try{
    const response=await fetch('/api/simulate',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({baseIntensity:Number(document.getElementById('baseIntensity').value),jobs,temperature,humidity})});
    const data=await response.json();if(!response.ok)throw new Error(data.error||'Simulation failed.');
    updateCard('fcfs',data.fcfs);updateCard('aqua',data.aqua);
    document.getElementById('mWater').innerHTML=fmt(data.aqua.water)+' <small>L</small>';
    document.getElementById('mEnergy').innerHTML=fmt(data.aqua.energy)+' <small>kWh</small>';
    document.getElementById('mViolations').textContent=data.aqua.violations;
    document.getElementById('savingValue').textContent=data.reduction===null?'N/A':`${fmt(data.reduction)}%`;
    document.getElementById('savingText').textContent=data.reduction===null?'FCFS water use is zero, so percentage change is undefined.':data.reduction>0?'AquaSched uses less estimated water than FCFS.':data.reduction<0?'AquaSched uses more estimated water than FCFS.':'Both policies have equal estimated water use.';
    renderTimeline(data.fcfs,data.aqua);renderRows(data.fcfs,data.aqua);renderCharts(data);
    document.getElementById('runStatus').textContent='Last run: '+new Date().toLocaleTimeString();
  }catch(err){showError(err.message);}finally{btn.disabled=false;btn.textContent='▶ Run simulation';}
});
renderJobs();
renderEnvironment();
