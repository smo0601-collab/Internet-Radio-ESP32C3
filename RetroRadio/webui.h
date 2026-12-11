// RetroRadio – Web-Oberfläche (HTML/CSS/JS im Flash)
#pragma once

// ---------------------------------------------------------------------------
// Gemeinsames Aussehen (Retro: Holz, Creme, Messing)
// ---------------------------------------------------------------------------
const char STYLE_CSS[] = R"CSS(
:root{--wood:#6b3e1f;--wood2:#8a5530;--cream:#f4ead2;--brass:#c9a24a;--ink:#2a1d12;--ok:#3d7a3a;--bad:#a33}
*{box-sizing:border-box}body{margin:0;font-family:Georgia,'Times New Roman',serif;background:var(--wood);
background-image:repeating-linear-gradient(90deg,#6b3e1f 0 6px,#714222 6px 9px,#663b1d 9px 14px);color:var(--ink)}
.wrap{max-width:560px;margin:0 auto;padding:14px}
h1{color:var(--cream);text-align:center;font-weight:normal;letter-spacing:.15em;margin:8px 0 14px;text-shadow:0 2px 0 #3b2010}
.card{background:var(--cream);border-radius:14px;padding:14px 16px;margin-bottom:14px;box-shadow:0 3px 0 #3b2010,inset 0 0 0 3px var(--brass)}
h2{margin:0 0 10px;font-size:1.05em;letter-spacing:.08em;text-transform:uppercase;color:var(--wood)}
label{display:block;font-size:.85em;margin:8px 0 3px}
input,select{width:100%;padding:9px 10px;border:1px solid #b9a77f;border-radius:8px;font:inherit;background:#fffaf0}
button{font:inherit;padding:9px 14px;border:0;border-radius:8px;background:var(--wood2);color:var(--cream);cursor:pointer}
button.alt{background:#d9c9a3;color:var(--ink)}button.bad{background:var(--bad)}
button:active{transform:translateY(1px)}
.row{display:flex;gap:8px;align-items:center}.row>*{flex:1}
.dial{background:#1d140c;color:#ffd27a;border-radius:10px;padding:12px;font-family:monospace;min-height:64px}
.dial .st{font-size:1.3em}.dial .ti{opacity:.85;margin-top:4px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.small{font-size:.8em;opacity:.75}.msg{margin-top:8px;font-size:.9em}
ul{list-style:none;padding:0;margin:0}li{display:flex;gap:6px;align-items:center;padding:5px 0;border-bottom:1px dashed #cdbb93}
li .n{flex:1;cursor:pointer}li.on .n{font-weight:bold;color:var(--wood)}
.ed li input{padding:6px}.ed li button{padding:6px 9px}
input[type=range]{padding:0;accent-color:var(--wood2)}
pre.diag{background:#2a1d12;color:#f4ead2;padding:8px;border-radius:6px;font:11px/1.35 Menlo,Consolas,monospace;white-space:pre-wrap;word-break:break-word;max-height:360px;overflow:auto;margin:6px 0 0}
.tabs{display:flex;gap:4px;margin:0 0 12px;flex-wrap:wrap}
.tabs button{flex:1;min-width:0;padding:9px 2px;background:#4e2c15;color:#e9d9b4;border-radius:8px 8px 0 0;font-size:.8em;box-shadow:inset 0 -3px 0 #3b2010}
.tabs button.on{background:var(--cream);color:var(--wood);box-shadow:inset 0 3px 0 var(--brass)}
.tab{display:none}.tab.on{display:block}
.times{display:flex;gap:8px}.times>div{flex:1}
a{color:var(--wood2)}
.dsp label{display:flex;gap:10px;align-items:flex-start;margin:0;padding:9px 4px;border-bottom:1px dashed #cdbb93;font-size:1em;cursor:pointer}
.dsp input{width:auto;margin-top:4px}.dsp b{display:block}.dsp span{font-size:.8em;opacity:.75}
.eqr{display:flex;align-items:center;gap:8px;margin-top:4px}.eqr span{width:62px;font-size:.85em}.eqr b{width:52px;text-align:right;font-size:.85em;white-space:nowrap}
.eqr input{flex:1;margin:0}
details.kl summary{cursor:pointer;margin-top:8px;font-size:.9em}
)CSS";

// ---------------------------------------------------------------------------
// Einrichtungsseite (Hotspot-Modus, ohne Login)
// ---------------------------------------------------------------------------
const char SETUP_HTML[] = R"HTML(<!DOCTYPE html><html lang="de"><head><meta charset="utf-8"><title>RetroRadio einrichten</title><meta name="viewport" content="width=device-width,initial-scale=1"><link rel="stylesheet" href="/s.css">
</head><body><div class="wrap"><h1>RETRO&middot;RADIO</h1>
<div class="card"><h2>WLAN einrichten</h2>
<form method="post" action="/save" onsubmit="return chk()">
<label>Netzwerk</label>
<div class="row"><select id="sel" onchange="ssid.value=this.value"><option value="">Suche ...</option></select>
<button type="button" class="alt" style="flex:0" onclick="scan(1)">&#8635;</button></div>
<label>oder Name (SSID) eingeben</label><input id="ssid" name="ssid" required maxlength="32">
<label>WLAN-Passwort</label><input name="pass" type="password" maxlength="63">
<h2 style="margin-top:18px">Admin-Passwort f&uuml;r die Web-Oberfl&auml;che</h2>
<label>Passwort (mind. 6 Zeichen, Benutzer ist &bdquo;admin&ldquo;)</label><input id="a1" name="admin" type="password" maxlength="32">
<label>wiederholen</label><input id="a2" type="password" maxlength="32">
<p class="small" id="ah"></p>
<button style="width:100%;margin-top:10px">Speichern &amp; verbinden</button>
</form><div class="msg" id="m"></div></div></div>
<script>
let need=%NEEDADMIN%;
document.getElementById('ah').textContent=need?'Bitte jetzt ein Admin-Passwort festlegen.':'Leer lassen, um das bisherige Passwort zu behalten.';
function chk(){let a=a1.value,b=a2.value;if(need&&a.length<6){m.textContent='Admin-Passwort: mindestens 6 Zeichen.';return false}
if(a&&a.length<6){m.textContent='Admin-Passwort: mindestens 6 Zeichen.';return false}
if(a!==b){m.textContent='Die Admin-Passwörter stimmen nicht überein.';return false}return true}
function scan(r){fetch('/scan'+(r?'?refresh=1':'')).then(r=>r.json()).then(l=>{sel.innerHTML='<option value="">-- bitte wählen --</option>';
l.forEach(n=>{let o=document.createElement('option');o.value=n.s;o.textContent=n.s+'  ('+n.r+' dBm'+(n.e?', 🔒':'')+')';sel.appendChild(o)})})}
scan(0);
</script></body></html>)HTML";

const char SAVED_HTML[] = R"HTML(<!DOCTYPE html><html lang="de"><head><meta charset="utf-8"><title>Gespeichert</title><meta name="viewport" content="width=device-width,initial-scale=1"><link rel="stylesheet" href="/s.css">
</head><body><div class="wrap"><h1>RETRO&middot;RADIO</h1><div class="card"><h2>Gespeichert</h2>
<p>Das Radio startet neu und verbindet sich mit deinem WLAN. Die Adresse der Web-Oberfl&auml;che steht danach im Display
(Men&uuml; &rarr; Info), meist geht auch <b>http://retroradio.local</b>.</p>
<p class="small">Verbinde dein Handy jetzt wieder mit deinem normalen WLAN.</p></div></div></body></html>)HTML";

// ---------------------------------------------------------------------------
// Bedienoberfläche (mit Login)
// ---------------------------------------------------------------------------
const char MAIN_HTML[] = R"HTML(<!DOCTYPE html><html lang="de"><head><meta charset="utf-8"><title>RetroRadio</title><meta name="viewport" content="width=device-width,initial-scale=1"><link rel="stylesheet" href="/s.css?v=)HTML" FW_VERSION R"HTML(">
<style>.tab{display:none}.tab.on{display:block}</style>
</head><body><div class="wrap"><h1>RETRO&middot;RADIO</h1>

<div class="card"><div class="dial"><div class="st" id="st">&hellip;</div><div class="ti" id="ti"></div></div>
<div class="row" style="margin-top:10px">
<button onclick="cmd('prev')">&#9664;&#9664;</button><button id="pp" onclick="cmd(S.play?'stop':'play')">&#9654;</button>
<button onclick="cmd('next')">&#9654;&#9654;</button></div>
<label>Lautst&auml;rke <span id="vv"></span></label>
<input type="range" id="vol" min="0" max="20" oninput="vv.textContent=this.value" onchange="cmd('vol','&v='+this.value)">
<details class="kl" id="kl"><summary>Klang: Bass &middot; Mitten &middot; H&ouml;hen</summary>
<div class="eqr"><span>Bass</span><input type="range" id="eq0" min="-10" max="10" oninput="eqv(0)" onchange="eqs()"><b id="ev0"></b></div>
<div class="eqr"><span>Mitten</span><input type="range" id="eq1" min="-10" max="10" oninput="eqv(1)" onchange="eqs()"><b id="ev1"></b></div>
<div class="eqr"><span>H&ouml;hen</span><input type="range" id="eq2" min="-10" max="10" oninput="eqv(2)" onchange="eqs()"><b id="ev2"></b></div>
<button class="alt" style="margin-top:8px" onclick="for(let i=0;i<3;i++){$('eq'+i).value=0;eqv(i)}eqs()">Klang zur&uuml;cksetzen</button>
</details></div>

<div class="tabs" id="tabs"><button data-t="radio">Sender</button><button data-t="edit">Liste</button><button data-t="disp">Anzeige</button><button data-t="set">Zeiten</button><button data-t="sys">System</button><button data-t="diag">Diagnose</button></div>

<div class="tab" id="t-radio"><div class="card"><h2>Sender</h2><ul id="list"></ul><p class="small" id="info" style="margin-top:8px"></p></div></div>

<div class="tab" id="t-edit"><div class="card"><h2>Senderliste bearbeiten</h2>
<p class="small"><span id="fmt">&hellip;</span>. Tipp: radio-browser.info.</p>
<ul class="ed" id="ed"></ul>
<div class="row" style="margin-top:8px"><button class="alt" onclick="add()">+ Sender</button><button onclick="saveSt()">Speichern</button></div>
<div class="msg" id="sm"></div></div>
<div class="card"><h2>Exportieren / Importieren</h2>
<p class="small">Exportiert wird die Liste, wie sie gerade oben steht. Beim Import werden Textlisten (Name, Tab, URL), M3U/M3U8, PLS, CSV, JSON und reine URL-Listen erkannt. Danach erscheint die Liste oben. Erst mit <b>Speichern</b> landet sie im Radio.</p>
<div class="row"><button class="alt" onclick="expSt('m3u')">Export .m3u</button><button class="alt" onclick="expSt('txt')">Export .txt</button><button class="alt" onclick="expSt('json')">Export .json</button></div>
<div class="row" style="margin-top:8px"><input type="file" id="imf" accept=".m3u,.m3u8,.pls,.txt,.csv,.json,text/*,application/json"></div>
<div class="row" style="margin-top:8px"><button onclick="impSt(0)">Importieren: Liste ersetzen</button><button class="alt" onclick="impSt(1)">Importieren: anhängen</button></div>
<div class="msg" id="im"></div></div></div>

<div class="tab" id="t-disp"><div class="card"><h2>Anzeige am Radio</h2>
<div class="dsp" id="dsp"></div>
<p class="small" style="margin-top:8px">Auch am Radio w&auml;hlbar: Men&uuml; &rarr; Anzeige. Beim Senderwechsel erscheint kurz die Senderskala.</p></div></div>

<div class="tab" id="t-set"><div class="card"><h2>An- und Auszeit</h2>
<p class="small">Jeden Tag zur Auszeit aus, zur Anzeit wieder an. Die Uhrzeit holt sich das Radio aus dem Internet. <span id="clk"></span></p>
<label>Was soll passieren?</label><select id="sm0"><option value="0">nichts (Zeitplan aus)</option><option value="1">nur das Display ausschalten</option><option value="2">Radio in Standby (Musik aus, Display aus)</option></select>
<div class="times"><div><label>Aus um</label><input type="time" id="soff"></div><div><label>An um</label><input type="time" id="son"></div></div>
<button style="margin-top:10px" onclick="post('/api/cmd?c=sched','m='+sm0.value+'&on='+son.value+'&off='+soff.value,'sm1')">Speichern</button>
<div class="msg" id="sm1"></div>
<p class="small" style="margin-top:8px">Bei &bdquo;nur Display&ldquo; schaltet ein Tastendruck das Display f&uuml;r 30 s ein. Bei &bdquo;Standby&ldquo; weckt jede Taste das Radio.</p></div>
<div class="card"><h2>Schlaf-Timer</h2>
<select id="sl" onchange="cmd('sleep','&m='+this.value)"><option value="0">aus</option><option value="15">15 min</option><option value="30">30 min</option><option value="60">60 min</option><option value="90">90 min</option></select>
<div class="row" style="margin-top:12px"><button class="alt" onclick="cmd('standby','&on=1')">Standby</button>
<button class="alt" onclick="cmd('standby','&on=0')">Einschalten</button></div></div></div>

<div class="tab" id="t-sys"><div class="card"><h2>Firmware-Update</h2>
<p class="small">Installiert: <b id="fv"></b>. Neue Versionen gibt es auf GitHub unter <a href="https://github.com/smo0601-collab/Internet-Radio-ESP32C3/releases" target="_blank">Releases</a>. Dort die Datei <b>RetroRadio_&hellip;_update.bin</b> herunterladen und hier hochladen (nicht die &hellip;_erstinstallation.bin). WLAN, Passwort und Senderliste bleiben erhalten. Selbst kompiliert: in der Arduino IDE <i>Sketch &rarr; Kompilierte Bin&auml;rdatei exportieren</i> und die <b>RetroRadio.ino.bin</b> nehmen.</p>
<input type="file" id="fw" accept=".bin"><button style="margin-top:8px" onclick="upd()">Hochladen</button>
<div class="msg" id="um"></div></div>
<div class="card"><h2>WLAN &auml;ndern</h2>
<label>SSID</label><input id="ws" maxlength="32"><label>Passwort</label><input id="wp" type="password" maxlength="63">
<button style="margin-top:10px" onclick="post('/api/wifi','ssid='+enc(ws.value)+'&pass='+enc(wp.value),'wm')">Speichern &amp; neu starten</button>
<div class="msg" id="wm"></div></div>
<div class="card"><h2>Admin-Passwort &auml;ndern</h2>
<label>Neues Passwort (mind. 6 Zeichen)</label><input id="ap1" type="password" maxlength="32">
<label>wiederholen</label><input id="ap2" type="password" maxlength="32">
<button style="margin-top:10px" onclick="if(ap1.value!==ap2.value){am.textContent='Stimmen nicht überein';return}post('/api/admin','pass='+enc(ap1.value),'am')">&Auml;ndern</button>
<div class="msg" id="am"></div></div>
<div class="card"><h2>Neustart</h2><button class="bad" onclick="if(confirm('Neu starten?'))post('/api/restart','','rm')">Radio neu starten</button><div class="msg" id="rm"></div></div></div>

<div class="tab" id="t-diag"><div class="card"><h2>Diagnose</h2>
<p class="small">&bdquo;Puffer leer&ldquo; = Netz/Funk zu langsam, &bdquo;Ausgabe blockiert&ldquo; = Prozessor &uuml;berlastet. Das Protokoll &uuml;bersteht Abst&uuml;rze und Neustarts.</p>
<pre class="diag" id="dg">&hellip;</pre>
<div class="row" style="margin-top:8px"><button class="alt" onclick="showLog()">Protokoll anzeigen</button>
<button class="alt" onclick="location.href='/api/log?dl=1'">Herunterladen</button></div>
<div class="row" style="margin-top:8px"><button class="alt" onclick="showLog(1)">Absturz-Protokoll</button>
<button class="bad" onclick="if(confirm('Protokoll und Zähler löschen?'))post('/api/diag/reset','','dm')">L&ouml;schen</button></div>
<div class="msg" id="dm"></div>
<pre class="diag" id="lg" style="display:none"></pre></div></div>

<p class="small" style="color:var(--cream);text-align:center" id="ver"></p>
</div>
<script>
let S={},ST=[],T='radio',schedInit=0;const $=id=>document.getElementById(id),enc=encodeURIComponent;
function esc(s){return s.replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
function tab(t){if(!$('t-'+t))t='radio';T=t;document.querySelectorAll('.tab').forEach(e=>e.classList.toggle('on',e.id=='t-'+t));
 document.querySelectorAll('#tabs button').forEach(b=>b.classList.toggle('on',b.dataset.t==t));history.replaceState(null,'','#'+t);if(t=='diag')diag();if(t=='disp'&&S.ver)drawDsp()}
document.querySelectorAll('#tabs button').forEach(b=>b.onclick=()=>tab(b.dataset.t));
function cmd(c,x){return fetch('/api/cmd?c='+c+(x||''),{method:'POST'}).then(poll)}
function post(u,b,m){fetch(u,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:b})
 .then(r=>r.text()).then(t=>$(m).textContent=t).catch(()=>$(m).textContent='Fehler')}
function poll(){return fetch('/api/status').then(r=>r.json()).then(s=>{S=s;
 $('st').textContent=s.standby?'Standby':(s.idx+1)+'  '+s.name;
 $('ti').textContent=s.standby?'':({0:'Gestoppt',1:'Verbinde ...',2:s.title||'♪',3:'Sender nicht erreichbar',4:'Puffere '+s.buf+' %'}[s.state]);
 $('pp').innerHTML=s.play?'&#9632;':'&#9654;';
 if(document.activeElement!==$('vol')){$('vol').value=s.vol;$('vv').textContent=s.vol}
 if(document.activeElement!==$('sl'))$('sl').value=s.sleep;
 if(s.eq)for(let i=0;i<3;i++)if(document.activeElement!==$('eq'+i)){$('eq'+i).value=s.eq[i];eqv(i)}
 if(!schedInit){schedInit=1;drawDsp();$('sm0').value=s.sch;$('son').value=s.son;$('soff').value=s.soff}
 $('clk').textContent=s.time?'Jetzt: '+s.time+' Uhr.':'Uhrzeit noch nicht verfügbar.';
 $('info').textContent='WLAN '+s.ssid+' · '+s.rssi+' dBm · '+s.ip+' · Puffer '+s.bufkb+' KB ('+s.buf+' %)';
 $('fv').textContent='v'+s.ver+(s.chip?' ('+s.chip+')':'');if(s.fmt)$('fmt').innerHTML=s.fmt;
 $('ver').textContent='RetroRadio v'+s.ver+' · freier Speicher '+Math.round(s.heap/1024)+' KB';
 document.querySelectorAll('#list li').forEach((li,i)=>li.className=i==s.idx?'on':'')})}
function loadSt(){fetch('/api/stations').then(r=>r.text()).then(t=>{ST=t.split('\n').filter(l=>l.includes('\t')).map(l=>l.split('\t'));
 $('list').innerHTML=ST.map((s,i)=>'<li><span class="n" onclick="cmd(\'play\',\'&i='+i+'\')">'+(i+1)+'. '+esc(s[0])+'</span></li>').join('');drawEd();poll()})}
function drawEd(){$('ed').innerHTML=ST.map((s,i)=>'<li><div style="flex:1"><input value="'+esc(s[0])+'" oninput="ST['+i+'][0]=this.value" placeholder="Name">'+
 '<input value="'+esc(s[1])+'" oninput="ST['+i+'][1]=this.value" placeholder="http://..." style="margin-top:3px"></div>'+
 '<button class="alt" onclick="mv('+i+',-1)">&#9650;</button><button class="alt" onclick="mv('+i+',1)">&#9660;</button>'+
 '<button class="bad" onclick="ST.splice('+i+',1);drawEd()">&#10005;</button></li>').join('')}
function mv(i,d){let j=i+d;if(j<0||j>=ST.length)return;[ST[i],ST[j]]=[ST[j],ST[i]];drawEd()}
function add(){ST.push(['Neuer Sender','http://']);drawEd()}
function dl(name,type,txt){let a=document.createElement('a');a.href=URL.createObjectURL(new Blob([txt],{type:type}));a.download=name;document.body.appendChild(a);a.click();setTimeout(()=>{URL.revokeObjectURL(a.href);a.remove()},500)}
function expSt(f){let L=ST.map(s=>[s[0].replace(/[\t\r\n]/g,' ').trim(),s[1].trim()]).filter(s=>s[1]),d=new Date(),n='RetroRadio_Sender_'+d.toISOString().slice(0,10);
 if(f=='m3u')dl(n+'.m3u','audio/x-mpegurl','#EXTM3U\n'+L.map(s=>'#EXTINF:-1,'+s[0]+'\n'+s[1]).join('\n')+'\n');
 else if(f=='json')dl(n+'.json','application/json',JSON.stringify(L.map(s=>({name:s[0],url:s[1]})),null,1));
 else dl(n+'.txt','text/plain',L.map(s=>s[0]+'\t'+s[1]).join('\n')+'\n');
 $('im').textContent=L.length+' Sender exportiert.'}
function parseList(t){t=t.replace(/^﻿/,'').replace(/\r/g,'');let R=[],u=/^https?:\/\/\S+$/i,nm=x=>(x||'').replace(/[\t\n]/g,' ').trim();
 let tt=t.trim();
 if(tt[0]=='['||tt[0]=='{'){try{let j=JSON.parse(tt);if(!Array.isArray(j))j=j.stations||j.sender||Object.values(j).find(Array.isArray)||[];
  j.forEach(e=>{if(typeof e=='string'){if(u.test(e.trim()))R.push(['',e.trim()]);return}
   let url=e.url_resolved||e.url||e.stream||e.link||'';if(u.test(String(url).trim()))R.push([nm(e.name||e.title||e.titel),String(url).trim()])});return R}catch(x){}}
 if(/^\[playlist\]/im.test(t)){let F={},N={};t.split('\n').forEach(l=>{let m=l.match(/^\s*(File|Title)(\d+)\s*=\s*(.*)$/i);if(m)(m[1].toLowerCase()=='file'?F:N)[m[2]]=m[3].trim()});
  Object.keys(F).sort((a,b)=>a-b).forEach(k=>{if(u.test(F[k]))R.push([nm(N[k]),F[k]])});return R}
 let name='';t.split('\n').forEach(l=>{l=l.trim();if(!l)return;
  if(/^#EXTINF/i.test(l)){let c=l.indexOf(',');name=c>=0?l.slice(c+1):'';return}
  if(l[0]=='#')return;
  if(u.test(l)){R.push([nm(name),l]);name='';return}
  let m=l.match(/^(.*?)[\t;,|]\s*"?(https?:\/\/[^\s"]+)"?\s*$/i)||l.match(/^"?(https?:\/\/[^\s";,]+)"?[\t;,|]\s*(.*)$/i);
  if(m){if(/^"?https?:/i.test(m[1]))R.push([nm(m[2].replace(/^"|"$/g,'')),m[1].replace(/"/g,'')]);else R.push([nm(m[1].replace(/^"|"$/g,'')),m[2]])}});
 return R}
function impSt(app){let f=$('imf').files[0],m=$('im');if(!f){m.textContent='Bitte zuerst eine Datei wählen.';return}
 if(f.size>200000){m.textContent='Die Datei ist zu groß.';return}
 f.text().then(t=>{let R=parseList(t),https=!S.chip||S.chip.indexOf('S3')<0,skip=0;
  R=R.filter(s=>{if(https&&/^https:/i.test(s[1])){skip++;return false}return s[1].length<=250});
  R.forEach(s=>{if(!s[0]){try{s[0]=new URL(s[1]).hostname.replace(/^www\./,'')}catch(x){s[0]='Sender'}}s[0]=s[0].slice(0,40)});
  if(!R.length){m.textContent='In der Datei wurden keine passenden Sender gefunden.'+(skip?' '+skip+' https-Sender übersprungen (geht nur mit dem ESP32-S3).':'');return}
  let neu=app?ST.concat(R):R,cut=0;if(neu.length>50){cut=neu.length-50;neu=neu.slice(0,50)}
  ST=neu.map(s=>[s[0],s[1]]);drawEd();
  m.textContent=R.length+' Sender '+(app?'angehängt':'übernommen')+(skip?', '+skip+' https-Sender übersprungen (nur ESP32-S3)':'')+(cut?', '+cut+' abgeschnitten (höchstens 50)':'')+'. Bitte prüfen und oben auf Speichern tippen.';
  $('sm').textContent='Noch nicht gespeichert.'})}
function saveSt(){let b=ST.map(s=>s[0].replace(/[\t\n]/g,' ').trim()+'\t'+s[1].trim()).join('\n');
 fetch('/api/stations',{method:'POST',headers:{'Content-Type':'text/plain'},body:b}).then(r=>r.text().then(t=>{$('sm').textContent=t;if(r.ok)loadSt()}))}
function upd(){let f=$('fw').files[0],m=$('um');if(!f){m.textContent='Bitte Datei wählen';return}
 if(f.size>1960000){m.textContent='Die Datei ist zu groß ('+Math.round(f.size/1024)+' KB). Für die Web-Oberfläche die RetroRadio_…_update.bin nehmen, nicht die …_erstinstallation.bin.';return}
 f.slice(0,1).arrayBuffer().then(b=>{if(new Uint8Array(b)[0]!=0xE9){m.textContent='Das ist keine ESP32-Firmware. Bitte RetroRadio_…_update.bin wählen.';return}
 let fd=new FormData();fd.append('fw',f,f.name);let x=new XMLHttpRequest();x.open('POST','/update');
 x.upload.onprogress=e=>m.textContent=e.loaded<e.total?'Hochladen ... '+Math.round(e.loaded*100/e.total)+' %':'Wird geschrieben und geprüft ...';
 x.onload=()=>{m.textContent=x.status==401?'Nicht angemeldet: Seite neu laden, anmelden und erneut versuchen.':x.responseText;if(x.status==200)setTimeout(()=>location.reload(),12000)};
 x.onerror=()=>m.textContent='Verbindung abgebrochen. Nach dem Neustart unter Diagnose → Protokoll anzeigen nachsehen.';x.send(fd)})}
const DSP=[['Klassisch','Sendername, Titel als Lauftext und Senderskala'],['VU-Meter','Analoges Zeigerinstrument, folgt der Musik'],
 ['Equalizer','16 Pegelbalken mit Spitzenwert-Anzeige'],['Oszilloskop','Die echte Wellenform der Musik, live'],
 ['Welle','Drei Sinuskurven, Höhe und Tempo folgen der Musik'],
 ['Klangfigur','Staub auf einer schwingenden Platte sammelt sich zu Klangfiguren, wechselt mit der Musik'],
 ['Magisches Auge','Grün leuchtende Abstimmanzeige alter Röhrenradios, der Schatten schließt sich mit dem Pegel'],
 ['Kassette','Spulen drehen sich, Band wandert, Zählwerk und Pegelstreifen auf dem Etikett'],
 ['Lautsprecher','Membran pumpt mit dem Pegel, bei Schlägen laufen Schallwellen nach außen'],
 ['Sternenflug','Sterne fliegen auf dich zu, Tempo nach Pegel, Warp-Stoß bei Schlägen'],
 ['Wasserfall','Frequenzspektrum läuft von oben nach unten durch, Bass links, Höhen rechts'],
 ['Kreis-Spektrum','Frequenzbalken strahlen rund um ein Oval, in der Mitte die Uhrzeit']];
function drawDsp(){$('dsp').innerHTML=DSP.map((d,i)=>'<label><input type="radio" name="ds" value="'+i+'"'+(S.disp==i?' checked':'')+' onchange="cmd(\'disp\',\'&s='+i+'\')"><div><b>'+d[0]+'</b><span>'+d[1]+'</span></div></label>').join('')}
function eqv(i){let v=+$('eq'+i).value;$('ev'+i).textContent=(v>0?'+':'')+v+' dB'}
function eqs(){cmd('eq','&b='+$('eq0').value+'&m='+$('eq1').value+'&t='+$('eq2').value)}
function diag(){fetch('/api/diag').then(r=>r.text()).then(t=>$('dg').textContent=t).catch(()=>{})}
function showLog(c){fetch('/api/log'+(c?'?crash=1':'')).then(r=>r.text()).then(t=>{let l=$('lg');l.style.display='block';l.textContent=t;l.scrollTop=l.scrollHeight})}
tab(location.hash.slice(1)||'radio');loadSt();setInterval(poll,2500);setInterval(()=>{if(T=='diag')diag()},5000);
</script></body></html>)HTML";
