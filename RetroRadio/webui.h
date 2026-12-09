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
const char MAIN_HTML[] = R"HTML(<!DOCTYPE html><html lang="de"><head><meta charset="utf-8"><title>RetroRadio</title><meta name="viewport" content="width=device-width,initial-scale=1"><link rel="stylesheet" href="/s.css">
</head><body><div class="wrap"><h1>RETRO&middot;RADIO</h1>

<div class="card"><div class="dial"><div class="st" id="st">&hellip;</div><div class="ti" id="ti"></div></div>
<div class="row" style="margin-top:10px">
<button onclick="cmd('prev')">&#9664;&#9664;</button><button id="pp" onclick="cmd(S.play?'stop':'play')">&#9654;</button>
<button onclick="cmd('next')">&#9654;&#9654;</button></div>
<label>Lautst&auml;rke <span id="vv"></span></label>
<input type="range" id="vol" min="0" max="20" oninput="vv.textContent=this.value" onchange="cmd('vol','&v='+this.value)">
<p class="small" id="info"></p></div>

<div class="card"><h2>Sender</h2><ul id="list"></ul></div>

<div class="card"><h2>Senderliste bearbeiten</h2>
<p class="small">Nur MP3-Streams &uuml;ber <b>http://</b> (kein https, kein AAC). Tipp: radio-browser.info, Filter Codec MP3.</p>
<ul class="ed" id="ed"></ul>
<div class="row" style="margin-top:8px"><button class="alt" onclick="add()">+ Sender</button><button onclick="saveSt()">Speichern</button></div>
<div class="msg" id="sm"></div></div>

<div class="card"><h2>Einstellungen</h2>
<label>Display-Helligkeit</label><input type="range" id="br" min="0" max="255" onchange="cmd('bright','&v='+this.value)">
<label>Schlaf-Timer</label><select id="sl" onchange="cmd('sleep','&m='+this.value)">
<option value="0">aus</option><option>15</option><option>30</option><option>60</option><option>90</option></select>
<div class="row" style="margin-top:12px"><button class="alt" onclick="cmd('standby','&on=1')">Standby</button>
<button class="alt" onclick="cmd('standby','&on=0')">Einschalten</button></div></div>

<div class="card"><h2>WLAN &auml;ndern</h2>
<label>SSID</label><input id="ws" maxlength="32"><label>Passwort</label><input id="wp" type="password" maxlength="63">
<button style="margin-top:10px" onclick="post('/api/wifi','ssid='+enc(ws.value)+'&pass='+enc(wp.value),'wm')">Speichern &amp; neu starten</button>
<div class="msg" id="wm"></div></div>

<div class="card"><h2>Admin-Passwort &auml;ndern</h2>
<label>Neues Passwort (mind. 6 Zeichen)</label><input id="ap1" type="password" maxlength="32">
<label>wiederholen</label><input id="ap2" type="password" maxlength="32">
<button style="margin-top:10px" onclick="if(ap1.value!==ap2.value){am.textContent='Stimmen nicht überein';return}post('/api/admin','pass='+enc(ap1.value),'am')">&Auml;ndern</button>
<div class="msg" id="am"></div></div>

<div class="card"><h2>Online-Update</h2>
<p id="uv" class="small"></p>
<div class="dial" id="ub" style="min-height:0;display:none"></div>
<label>Adresse der Manifest-Datei</label>
<input id="uu" placeholder="https://github.com/NAME/REPO/releases/latest/download/manifest.json">
<label style="display:flex;gap:8px;align-items:center"><input type="checkbox" id="ua" style="width:auto"> automatisch installieren (nur wenn das Radio still ist)</label>
<div class="row" style="margin-top:8px"><button class="alt" onclick="updSave()">Speichern</button><button class="alt" onclick="updAct('check')">Jetzt pr&uuml;fen</button>
<button id="ui" onclick="if(confirm('Update jetzt installieren? Das Radio startet danach neu.'))updAct('install')" style="display:none">Installieren</button></div>
<div class="msg" id="umsg"></div>
<p class="small" id="usig"></p></div>

<div class="card"><h2>Firmware-Datei hochladen</h2>
<p class="small">In der Arduino-IDE: Sketch &rarr; Kompilierte Bin&auml;rdatei exportieren, dann die <b>RetroRadio.ino.bin</b> hier hochladen.</p>
<input type="file" id="fw" accept=".bin"><button style="margin-top:8px" onclick="upd()">Hochladen</button>
<div class="msg" id="um"></div>
<div class="row" style="margin-top:14px"><button class="bad" onclick="if(confirm('Neu starten?'))post('/api/restart','','um')">Neu starten</button></div></div>

<p class="small" style="color:var(--cream);text-align:center" id="ver"></p>
</div>
<script>
let S={},ST=[];const $=id=>document.getElementById(id),enc=encodeURIComponent;
function esc(s){return s.replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
function cmd(c,x){return fetch('/api/cmd?c='+c+(x||''),{method:'POST'}).then(poll)}
function post(u,b,m){fetch(u,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:b})
 .then(r=>r.text()).then(t=>$(m).textContent=t).catch(()=>$(m).textContent='Fehler')}
function poll(){return fetch('/api/status').then(r=>r.json()).then(s=>{S=s;
 $('st').textContent=s.standby?'Standby':(s.idx+1)+'  '+s.name;
 $('ti').textContent=s.standby?'':({0:'Gestoppt',1:'Verbinde ...',2:s.title||'♪',3:'Sender nicht erreichbar'}[s.state]);
 $('pp').innerHTML=s.play?'&#9632;':'&#9654;';
 if(document.activeElement!==$('vol')){$('vol').value=s.vol;$('vv').textContent=s.vol}
 if(document.activeElement!==$('br'))$('br').value=s.bright;
 if(document.activeElement!==$('sl'))$('sl').value=s.sleep;
 $('info').textContent='WLAN '+s.ssid+' · '+s.rssi+' dBm · '+s.ip;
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
function saveSt(){let b=ST.map(s=>s[0].replace(/[\t\n]/g,' ').trim()+'\t'+s[1].trim()).join('\n');
 fetch('/api/stations',{method:'POST',headers:{'Content-Type':'text/plain'},body:b}).then(r=>r.text().then(t=>{$('sm').textContent=t;if(r.ok)loadSt()}))}
function upd(){let f=$('fw').files[0];if(!f){$('um').textContent='Bitte Datei wählen';return}
 let fd=new FormData();fd.append('fw',f,f.name);let x=new XMLHttpRequest();x.open('POST','/update');
 x.upload.onprogress=e=>$('um').textContent='Hochladen ... '+Math.round(e.loaded*100/e.total)+' %';
 x.onload=()=>$('um').textContent=x.responseText;x.onerror=()=>$('um').textContent='Fehler beim Hochladen';x.send(fd)}
function loadUpd(){fetch('/api/update').then(r=>r.json()).then(u=>{
 $('uv').textContent='Installiert: v'+u.cur+(u.avail?'  \u00b7  verf\u00fcgbar: v'+u.avail:'');
 if(document.activeElement!==$('uu'))$('uu').value=u.url;$('ua').checked=u.auto;
 $('ui').style.display=u.avail?'':'none';
 $('ub').style.display=u.avail?'':'none';$('ub').textContent=u.avail?('Neu in v'+u.avail+(u.notes?': '+u.notes:'')):'';
 $('umsg').textContent=u.msg||'';
 $('usig').textContent=u.signed?'Updates werden nur mit g\u00fcltiger Signatur installiert.':'Hinweis: kein Signatur-Schl\u00fcssel im Radio, gepr\u00fcft wird nur die SHA-256-Pr\u00fcfsumme (siehe Anleitung).'})}
function updSave(){fetch('/api/update',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},
 body:'action=save&url='+enc($('uu').value)+'&auto='+($('ua').checked?1:0)}).then(r=>r.text()).then(t=>{$('umsg').textContent=t;loadUpd()})}
function updAct(a){$('umsg').textContent=a=='check'?'Pr\u00fcfe ...':'Starte Update ...';
 fetch('/api/update',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'action='+a})
 .then(r=>r.text()).then(t=>{$('umsg').textContent=t;if(a=='check')loadUpd()}).catch(()=>$('umsg').textContent='Keine Antwort (Radio startet evtl. neu)')}
loadSt();loadUpd();setInterval(poll,2500);
</script></body></html>)HTML";
