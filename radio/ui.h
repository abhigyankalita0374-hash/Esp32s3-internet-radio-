const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>ESP32 Radio</title>
<style>
*{box-sizing:border-box}body{margin:0;font-family:system-ui,sans-serif;color:#e8f4ff;background:radial-gradient(at 20% 0,#14305a,#070b14 60%,#150f2b);min-height:100vh;display:flex}
nav{width:150px;padding:16px 10px}nav a,nav button{display:block;width:100%;text-align:left;margin:4px 0;text-decoration:none}
main{flex:1;padding:16px;max-width:760px}
.g{background:#ffffff0d;border:1px solid #7fdcff33;border-radius:22px;padding:20px;margin-bottom:14px}
button,a,input,textarea{font:inherit;color:inherit;background:#ffffff10;border:1px solid #7fdcff33;border-radius:12px;padding:9px 13px}
button{cursor:pointer}.on{background:#0bb8e655;border-color:#4fe3ff}
#art{width:180px;height:180px;border-radius:24px;display:grid;place-items:center;font-size:80px;background:linear-gradient(135deg,#00d4ff,#3552ff,#8b5cf6);margin:auto}
h1{margin:14px 0 4px}.c{text-align:center}small{color:#8fb6cf}
.big{width:70px;height:70px;border-radius:50%;background:#e8f4ff;color:#07101f;margin:0 14px;font-size:24px}
input[type=range]{width:100%;padding:0;accent-color:#4fe3ff}
.row{display:flex;gap:6px;margin:6px 0}.row>:first-child{flex:1;text-align:left;overflow:hidden}
.in{width:100%;margin:4px 0}section{display:none}section.on{display:block;background:none}
@media(max-width:600px){body{display:block}nav{width:auto;display:flex;overflow-x:auto;gap:6px}nav a,nav button{width:auto;white-space:nowrap}}
</style>
<nav><button data-t=p class=on>Player</button><button data-t=s>Stations</button><button data-t=e>Audio</button><button data-t=y>System</button><a href=/setup>Wi-Fi &amp; Pins</a></nav>
<main>
<section id=p class=on><div class="g c"><div id=art></div><h1 id=name></h1><div id=title></div><small id=st></small>
<p><button id=prev>&#9198;</button><button class=big id=tg></button><button id=next>&#9197;</button></p>
<small>Volume</small><input type=range id=vol min=0 max=21></div><div class=g><b>Favourites</b><div id=fav></div></div></section>
<section id=s><div class=g><input class=in id=find placeholder=Search><div id=list></div></div>
<div class=g><b id=ft>Add station</b><input class=in id=nm placeholder=Name><input class=in id=url placeholder="http://stream-url"><button id=add>Save station</button></div>
<div class=g><b>Import / export</b><textarea class=in id=txt rows=6></textarea><button id=imp>Import this list</button></div></section>
<section id=e><div class=g>Bass<input type=range id=bass min=-12 max=6>Mid<input type=range id=mid min=-12 max=6>Treble<input type=range id=tre min=-12 max=6>Balance<input type=range id=bal min=-16 max=16><button id=mono></button> <button id=flat>Flat</button></div></section>
<section id=y><div class=g id=sys></div><button id=rb>Restart device</button></section>
</main>
<script>
const $=i=>document.getElementById(i);let S={},L=[],edit=-1,drag=0;
const post=u=>fetch(u,{method:'POST'}).then(load);
const cmd=(c,v=0)=>post('/api/cmd?c='+c+'&v='+v);
const parse=t=>t.split('\n').filter(x=>x.includes('http')).map(x=>{let i=x.indexOf('|'),n=i<0?x:x.slice(0,i);return{f:n[0]=='*',n:n.replace(/^\*/,''),u:x.slice(i+1).trim()}});
const text=()=>L.map(s=>(s.f?'*':'')+s.n+'|'+s.u).join('\n');
function save(cur){let t=text();if(t.length>3500)return alert('Station list is full');let b=new FormData();b.append('list',t);b.append('cur',Math.max(0,L.indexOf(cur)));fetch('/api/stations',{method:'POST',body:b}).then(()=>{draw();load()})}
function btn(p,t,f){let b=document.createElement('button');b.textContent=t;b.onclick=f;p.append(b)}
function row(p,s,i,full){let d=document.createElement('div');d.className='row';btn(d,s.n,()=>cmd('play',i));if(full){
btn(d,s.f?'★':'☆',()=>{s.f=!s.f;save(L[S.cur])});
btn(d,'↑',()=>{if(i){let c=L[S.cur];[L[i-1],L[i]]=[L[i],L[i-1]];save(c)}});
btn(d,'✎',()=>{edit=i;$('nm').value=s.n;$('url').value=s.u;$('ft').textContent='Edit station'});
btn(d,'✕',()=>{if(confirm('Delete '+s.n+'?')){let c=L[S.cur];L.splice(i,1);edit=-1;save(c)}})}p.append(d)}
function draw(){let q=$('find').value.toLowerCase();$('list').textContent='';$('fav').textContent='';
L.forEach((s,i)=>{if(s.n.toLowerCase().includes(q))row($('list'),s,i,1);if(s.f)row($('fav'),s,i)});$('txt').value=text()}
async function load(){try{S=await(await fetch('/api/state')).json()}catch(e){$('st').textContent='Radio not reachable';return}
let t=S.list;if(t!==S.old){L=parse(t)}let s=L[S.cur]||{n:'No station'};
$('name').textContent=s.n;$('art').textContent=s.n[0];$('title').textContent=S.title;
$('st').textContent=!S.want?'Stopped':S.on?'Playing · buffer '+Math.round(S.buf/1024)+' KB':'Connecting or stream unavailable (retrying)';
$('tg').textContent=S.want?'■':'▶';$('mono').textContent=S.mono?'Mono':'Stereo';
if(!drag)for(let k of['vol','bass','mid','tre','bal'])$(k).value=S[k];
$('sys').innerText=`Firmware 2.0\nChip: ${S.chip}\nIP: ${S.ip}\nWi-Fi: ${S.rssi} dBm\nFree heap: ${S.heap} KB\nFree PSRAM: ${S.psram} KB\nUptime: ${S.up} min`;
if($('list').dataset.v!==text()){$('list').dataset.v=text();draw()}}
document.querySelectorAll('[data-t]').forEach(b=>b.onclick=()=>document.querySelectorAll('[data-t],section').forEach(x=>x.classList.toggle('on',x==b||x.id==b.dataset.t)));
for(let k of['vol','bass','mid','tre','bal']){$(k).oninput=()=>drag=1;$(k).onchange=()=>{drag=0;cmd(k,$(k).value)}}
$('tg').onclick=()=>cmd(S.want?'stop':'play',S.cur);
$('prev').onclick=()=>L.length&&cmd('play',(S.cur+L.length-1)%L.length);
$('next').onclick=()=>L.length&&cmd('play',(S.cur+1)%L.length);
$('mono').onclick=()=>cmd('mono',S.mono?0:1);$('flat').onclick=()=>cmd('flat');
$('rb').onclick=()=>cmd('reboot');$('find').oninput=draw;
$('add').onclick=()=>{let u=$('url').value.trim(),n=$('nm').value.replace(/[|*\n]/g,'').trim()||'Station';if(!u.startsWith('http'))return alert('Enter a link starting with http');
let c=L[S.cur];if(edit<0)L.push({n,u});else Object.assign(L[edit],{n,u});edit=-1;$('nm').value=$('url').value='';$('ft').textContent='Add station';save(c)};
$('imp').onclick=()=>{let n=parse($('txt').value);if(n.length){L=n;save()}};
load();setInterval(load,3000);
</script>)HTML";
