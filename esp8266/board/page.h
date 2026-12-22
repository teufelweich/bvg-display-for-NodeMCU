#pragma once
static const char page[] PROGMEM=R"PAGE(<!doctype html>
<html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ÖPNV · Einrichtung</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#111315;color:#fafafa;font:16px/1.45 system-ui,sans-serif}
main{width:min(100%,480px);margin:auto;padding:28px 22px}header,.row{display:flex;align-items:center;justify-content:space-between;gap:12px}
b{background:#ffda24;color:#171717;padding:4px 11px;border-radius:6px;letter-spacing:1px}
h1{font-size:27px;margin:26px 0 6px}p,small,output{color:#c3c6cb}p{margin:6px 0 18px}
label,output{display:block;margin:16px 0 6px;font-weight:600}input,select,button{width:100%;font:inherit;padding:12px;border-radius:10px;border:1px solid #494d51;color:white;background:#202326;min-width:0}
button{background:#ffda24;color:#131313;font-weight:700;cursor:pointer;margin-top:18px;border:0}
button:disabled{opacity:.55}.alt{background:#303438;color:white}.row>*{flex:1}
#search{flex:0 0 auto;width:auto;margin:0}progress{width:100%;accent-color:#ffda24;margin:14px 0 0;height:6px}
.red{color:#ff857a}.green{color:#80df95}section[hidden],button[hidden]{display:none}
article{white-space:pre-line;background:#202326;padding:14px;border-radius:12px;margin:12px 0}
output{color:#ffda24}input:focus,select:focus{outline:2px solid #ffda24}
</style></head>
<body><main><header><b>ÖPNV</b><small id="count"></small></header><progress id="progress" max="4"></progress>
<section id="wifi"><h1>WLAN verbinden</h1>
<p>Verbinde die Anzeige mit deinem 2,4-GHz-WLAN. Bleib bis zum Abschluss mit dem ÖPNV-Setup verbunden, auch ohne Internet.</p>
<label for="nearby">Verfügbare WLANs</label>
<div class="row"><select id="nearby"><option value="">Manuell eingeben</option></select>
<button id="refresh" class="alt" style="flex:0 0 auto;width:auto;margin:0">Neu suchen</button></div>
<label for="ssid">WLAN-Name (SSID)</label><input id="ssid" placeholder="Oder Namen direkt eingeben" autocomplete="off" autocapitalize="none" spellcheck="false" maxlength="32">
<label for="pw">WLAN-Passwort</label><input type="password" id="pw" autocomplete="off" maxlength="63">
<button id="connect">Verbinden</button><button id="reuse" class="alt" hidden>Gespeichertes WLAN verwenden</button>
<small>Die Zugangsdaten bleiben auf der Anzeige.</small></section>
<section id="route" hidden><h1 id="heading"></h1><p>Wähle die Haltestelle und den Bus für diese Hälfte.</p>
<label for="q">Haltestelle</label><div class="row"><input id="q" maxlength="65"><button id="search" class="alt">Suchen</button></div>
<label for="stop">Haltestelle auswählen</label><select id="stop"></select>
<label for="dir">Linie und Richtung</label><select id="dir"></select>
<small>Die Suche zeigt Busse der nächsten zwei Stunden. Die Steglitz-Voreinstellung bleibt verfügbar.</small>
<label for="short">Kurzname auf der Anzeige</label><input id="short" maxlength="22">
<button id="preset" class="alt">Steglitz-Voreinstellung</button>
<div class="row"><div><label class="red" for="red">Rot bis (min)</label><input id="red" type="number" min="0" max="59"></div>
<div><label class="green" for="green">Grün ab (min)</label><input id="green" type="number" min="1" max="60"></div></div>
<p>Rot bedeutet wahrscheinlich zu spät. Bei Grün ist der Bogen voll. Er schrumpft bis zur Abfahrt auf null.</p></section>
<section id="review" hidden><h1>Deine Anzeige</h1><article id="first"></article><article id="second"></article>
<p>Beim Speichern startet die Anzeige neu. Das Setup-WLAN wird ausgeschaltet.</p></section>
<output id="msg" aria-live="polite"></output>
<div class="row"><button id="back" class="alt" hidden>Zurück</button><button id="next" hidden>Weiter</button></div>
</main><script>
const $=id=>document.getElementById(id);
let step=0,rows=[],busy=false;
const presets=[0,1].map(i=>({stop:'900063104',station:'Bismarckstr./Bergstr.',line:'',direction:'',
 label:i?'S Priesterweg':'U W.-Schreiber-Pl.',red:2,green:6}));
function title(r,i){return r.line?r.line+' · '+r.direction:i?'170 · S Priesterweg':'181 / N81 · U Walther-Schreiber-Platz'}
function option(el,text,data){const o=new Option(text);o.data=data;el.add(o)}
function showRoute(r){
 $('q').value=r.station;$('stop').length=0;option($('stop'),r.station,r);
 $('dir').length=0;option($('dir'),title(r,step-1),r);
 $('short').value=r.label;$('red').value=r.red;$('green').value=r.green;
}
function show(n){
 step=n;$('msg').textContent='';$('progress').value=n+1;$('count').textContent='Schritt '+(n+1)+' von 4';
 $('wifi').hidden=n!==0;$('route').hidden=n!==1&&n!==2;$('review').hidden=n!==3;
 $('back').hidden=$('next').hidden=!n;$('next').textContent=n===3?'Speichern':'Weiter';
 if(n===1||n===2){$('heading').textContent=n===1?'Obere Hälfte':'Untere Hälfte';showRoute(rows[n-1])}
 if(n===3)rows.forEach((r,i)=>$(i?'second':'first').textContent=(i?'Unten':'Oben')+' · '+r.station+'\n'+title(r,i)+'\nRot bis '+r.red+' min · Grün ab '+r.green+' min');
 window.scrollTo(0,0)
}
async function call(path,values={}){
 const abort=new AbortController();
 const timer=setTimeout(()=>abort.abort(),path==='status'?4000:60000);
 try{
  const res=await fetch('/'+path,{method:'POST',headers:{'X-OPNV':'setup'},body:new URLSearchParams(values),signal:abort.signal});
  if(!res.ok)throw Error(await res.text());return await res.json()
 }finally{clearTimeout(timer)}
}
async function run(fn){
 if(busy)return;busy=true;$('msg').textContent='';
 const controls=document.querySelectorAll('button,input,select');controls.forEach(e=>e.disabled=true);
 try{await fn()}catch(e){$('msg').textContent=e instanceof TypeError?'Mit dem Setup-WLAN verbinden und Seite neu laden.':e.message}
 finally{busy=false;controls.forEach(e=>e.disabled=false)}
}
async function scan(){
 $('msg').textContent='Suche nach 2,4-GHz-Netzen …';
 for(let i=0;i<24;i++){
  const found=await call('networks',{start:i===0?'1':'0'});
  if(found===null){await new Promise(resolve=>setTimeout(resolve,500));continue}
  const list=$('nearby'),seen=new Set();list.length=1;
  for(const [name,signal,open] of found.sort((a,b)=>b[1]-a[1])){
   if(seen.has(name))continue;
   seen.add(name);
   const strength=signal>=-60?'stark':signal>=-75?'mittel':'schwach';
   const item=new Option(name+' · '+(open?'offen':strength),name);
   item.disabled=open;list.add(item)
  }
  list.value=seen.has($('ssid').value)?$('ssid').value:'';
  $('msg').textContent=seen.size?'':'Keine WLANs gefunden. Namen direkt eingeben.';
  return
 }
 throw Error('Suche dauert zu lange. Bitte erneut versuchen.')
}
$('refresh').onclick=()=>run(scan);
$('nearby').onchange=()=>{
 $('ssid').value=$('nearby').value;$('pw').value='';
 ($('ssid').value?$('pw'):$('ssid')).focus()
};
$('ssid').oninput=()=>{$('nearby').value='';$('pw').value=''};
function connected(status){
 $('reuse').hidden=false;show(1);
 if(!status.clock)$('msg').textContent='WLAN verbunden. Die Uhr wird im Hintergrund gestellt. Voreinstellungen sind sofort verfügbar.'
}
function wifiError(s){
 if(!s)return 'Setup-WLAN erneut verbinden und http://192.168.4.1/ öffnen.';
 if(s.dhcp)return 'WLAN gefunden, aber keine IP-Adresse erhalten. DHCP im Router prüfen.';
 if(s.reason===201||s.wifi===1)return 'WLAN nicht gefunden. Netzwerkname, Reichweite und 2,4 GHz prüfen.';
 if([15,202,204].includes(s.reason)||s.wifi===6)return 'WLAN-Anmeldung fehlgeschlagen. Passwort und WPA2-Kompatibilität prüfen.';
 if(s.waitingForIP)return 'Mit dem Router verbunden. Die IP-Zuweisung dauert noch. Mit „Verbindung prüfen“ weiter warten.';
 return 'Router nicht verbunden. WLAN-Status '+s.wifi+', Grund '+s.reason+'.'
}
async function waitWifi(){
 const deadline=Date.now()+45000;
 let status;
 $('msg').textContent='Verbinde mit dem Heim-WLAN …';
 while(Date.now()<deadline){
  await new Promise(resolve=>setTimeout(resolve,1000));
  try{status=await call('status')}
  catch(e){
   if(!(e instanceof TypeError)&&e.name!=='AbortError')throw e;
   status=null;$('msg').textContent='Setup-WLAN wieder verbinden. Die Prüfung läuft weiter …';continue
  }
  if(status.ready){connected(status);return}
  $('msg').textContent=status.waitingForIP?'Warte auf IP-Adresse vom Router …':'Verbinde mit dem Heim-WLAN …'
 }
 $('reuse').hidden=false;
 $('reuse').textContent='Verbindung prüfen';
 throw Error(wifiError(status))
}
$('connect').onclick=()=>run(async()=>{
 if(!$('ssid').value||$('pw').value.length<8)throw Error('WLAN-Name und Passwort prüfen.');
 await call('connect',{ssid:$('ssid').value,password:$('pw').value});$('pw').value='';await waitWifi()
});
$('reuse').onclick=()=>run(waitWifi);
$('preset').onclick=()=>showRoute(presets[step-1]);
function shortName(s){return s.replace(/ via .*/,'').replace(/ä/g,'ae').replace(/ö/g,'oe').replace(/ü/g,'ue').replace(/ß/g,'ss').normalize('NFD').replace(/[^\x20-\x7e]/g,'').slice(0,22)}
$('dir').onchange=()=>{$('short').value=shortName($('dir').selectedOptions[0].data.direction)};
async function directions(){
 $('dir').length=0;$('short').value='';$('msg').textContent='Busse suchen …';
 const stop=$('stop').selectedOptions[0].data.stop;
 const routes=await call('directions',{stop});
 for(const [line,direction] of routes)option($('dir'),line+' · '+direction,{line,direction});
 if(!routes.length)throw Error('Keine Busse gefunden.');
 $('dir').onchange();$('msg').textContent=''
}
$('stop').onchange=()=>run(directions);
$('search').onclick=()=>run(async()=>{
 $('msg').textContent='Haltestellen suchen …';
 const stops=await call('stops',{q:$('q').value.trim()});
 if(!stops.length)throw Error('Keine Bushaltestelle gefunden.');
 $('stop').length=0;
 for(const [stop,station] of stops)option($('stop'),station+' · '+stop,{stop,station});
 await directions()
});
$('back').onclick=()=>show(step-1);
$('next').onclick=()=>run(async()=>{
 if(step===3){
  await call('save',{rows:JSON.stringify(rows)});
  $('back').hidden=$('next').hidden=true;$('msg').textContent='Gespeichert. Die Anzeige startet neu.';return
 }
 const s=$('stop').selectedOptions[0]?.data,d=$('dir').selectedOptions[0]?.data;
 const red=$('red').valueAsNumber,green=$('green').valueAsNumber,label=$('short').value.trim();
 if(!s||!d||!label||/[^\x20-\x7e]/.test(label))throw Error('Bus und Kurzname prüfen. Bitte ae, oe, ue und ss verwenden.');
 if(!Number.isInteger(red)||!Number.isInteger(green)||red<0||green>60||red>=green)throw Error('Ganze Minuten von 0 bis 60 wählen. Grün muss größer als Rot sein.');
 rows[step-1]={stop:s.stop,station:s.station,line:d.line,direction:d.direction,label,red,green};show(step+1)
});
show(0);run(async()=>{
 const state=await call('status');rows=state.rows||presets;
 $('reuse').hidden=!state.joining;
 if(state.ready)connected(state);
 else if(!state.joining)await scan()
});
</script></body></html>)PAGE";
