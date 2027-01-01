// Die Seite, die das Handy anzeigt. Alles in einer Datei, nichts wird aus dem Internet geladen.
// @TEXTE@ ersetzt Glutkern durch die Texte der eingestellten Sprache; der deutsche Text ist der Schluessel.
#pragma once
inline const char* const handySeite = R"SEITE(<!DOCTYPE html>
<html lang="@SPRACHE@"><head><meta charset="utf-8"><title>Glutkern</title>
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#1a201e"><meta name="mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-title" content="Glutkern"><meta name="apple-mobile-web-app-status-bar-style" content="black">
<link rel="icon" href="/icon.png"><link rel="apple-touch-icon" href="/icon.png">
<style>
:root{--night:#1a201e;--panel:#46534e;--raised:#2b3330;--line:#202725;--paper:#f0ead6;--soft:#c6cec1;--ivory:#e6dec4;--ember:#ff8b3d;--glow:#ffc681;--ink:#2a1a0c;--rot:#c8402c;--gruen:#5f9a6c}
*{box-sizing:border-box;margin:0;-webkit-tap-highlight-color:transparent}
[hidden]{display:none!important}
html,body{height:100%}
body{background:var(--night);color:var(--paper);font:500 16px/1.3 "Helvetica Neue",Roboto,system-ui,sans-serif;-webkit-user-select:none;user-select:none;-webkit-text-size-adjust:100%;overscroll-behavior:none}
button,input{font:inherit;color:inherit}
button{appearance:none;border:0;border-radius:6px;background:linear-gradient(#37413d,#262d2a);box-shadow:inset 0 1px 0 #ffffff24,0 2px 0 #0008;padding:0 8px;min-height:48px;font-family:"DIN Alternate","Helvetica Neue",Roboto,system-ui,sans-serif;font-weight:700;touch-action:manipulation;overflow:hidden;text-overflow:ellipsis}
button:active{transform:translateY(1px);filter:brightness(1.2)}
button:disabled{color:#c6cec166;box-shadow:none;background:#2b333080}
button:focus-visible,input:focus-visible{outline:3px solid var(--glow);outline-offset:2px}
button.an{background:linear-gradient(#f4eed9,#cfc6a9);color:var(--night)}
#app{min-height:max(100%,560px);max-width:1000px;margin:auto;display:grid;gap:12px;padding:calc(10px + env(safe-area-inset-top)) calc(12px + env(safe-area-inset-right)) calc(12px + env(safe-area-inset-bottom)) calc(12px + env(safe-area-inset-left));grid-template-rows:auto minmax(130px,1fr) auto auto;background:linear-gradient(#4e5c56,#3b4742)}
#preset,#setliste{display:grid;grid-template-columns:60px minmax(0,1fr) 60px;gap:8px}
#preset>button{min-height:84px;font-size:26px}
#preset svg{width:20px;height:28px;display:block;margin:auto;fill:none;stroke:currentColor;stroke-width:4;stroke-linecap:round;stroke-linejoin:round}
#preset #name{background:radial-gradient(ellipse at 50% 110%,#fff3cf,#d8b878);color:var(--ink);text-align:left;padding:8px 14px;box-shadow:inset 0 0 0 2px #12100c,inset 0 8px 12px #50300c40,0 1px 0 #ffffff33;font-size:24px;line-height:1.1}
#name small{display:block;font:500 13px/1.3 "Helvetica Neue",Roboto,system-ui,sans-serif;margin-bottom:3px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#name span{display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow:hidden;overflow-wrap:anywhere}
#setliste{grid-column:1/-1}
#setliste button{min-height:56px}
#setliste #stueck{background:var(--night);box-shadow:inset 0 3px 10px #0009,0 1px 0 #ffffff26;text-align:left;padding:6px 12px;font-size:16px;line-height:1.25}
#stueck span{display:flex;gap:10px;justify-content:space-between}
#stueck b,#stueck small{white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#stueck i{font-style:normal;white-space:nowrap;color:var(--glow);font-variant-numeric:tabular-nums}
#stueck small{display:block;font:500 14px/1.3 "Helvetica Neue",Roboto,system-ui,sans-serif;color:var(--soft)}
#stueck small.weg{color:#ffb09a;white-space:normal}
#szenen{display:grid;grid-template-columns:repeat(4,1fr);grid-auto-rows:1fr;gap:8px}
#szenen button{min-height:56px;font-size:18px;line-height:1.1;padding:4px;overflow-wrap:anywhere;hyphens:auto}
#szenen button small{display:block;font-size:12px;opacity:.75}
#solo{min-height:52px;font-size:18px;touch-action:none}
#solo.an{background:linear-gradient(#ffc681,#ff8b3d);color:var(--ink)}
#looper{background:var(--night);border-radius:8px;padding:12px;display:grid;gap:10px;box-shadow:inset 0 3px 10px #0009,0 1px 0 #ffffff26}
#lauf{display:flex;justify-content:space-between;align-items:baseline;gap:10px;font-size:15px;color:var(--soft)}
#zeit{font:700 26px/1 "DIN Alternate","Helvetica Neue",Roboto,sans-serif;font-variant-numeric:tabular-nums;color:var(--paper);white-space:nowrap}
#bahn{height:10px;border-radius:5px;background:#0b0e0d;overflow:hidden}
#bahn i{display:block;height:100%;width:100%;transform-origin:0 0;transform:scaleX(0);background:var(--ember);border-radius:5px}
#looper[data-z="1"] #bahn i{background:var(--rot)}#looper[data-z="3"] #bahn i{background:var(--gruen)}
#haupt{display:grid;grid-template-columns:2fr 1fr;gap:8px}
#haupt button{min-height:76px;font-size:22px}
#haupt .rot{background:linear-gradient(#d14a34,#9c2c1c);color:#fff}
#haupt .gruen{background:linear-gradient(#6aa878,#3f7350);color:#fff}
.vier{display:grid;grid-template-columns:repeat(4,1fr);gap:8px}
.vier button{font-size:14px;line-height:1.1;padding:0 2px;hyphens:auto}
.vier svg{width:26px;height:22px;display:block;margin:auto;fill:none;stroke:currentColor;stroke-width:2.6;stroke-linecap:round;stroke-linejoin:round}
#weg{position:relative}
#weg i{position:absolute;inset:0;background:var(--rot);transform:scaleX(0);transform-origin:0 0}
#weg.h i{transform:scaleX(1);transition:transform .7s linear}
#weg span{position:relative}
#warnung{position:fixed;left:12px;right:12px;top:calc(8px + env(safe-area-inset-top));z-index:5;background:#ffb09a;color:#30120a;border-radius:6px;padding:12px 14px;font-weight:600;box-shadow:0 6px 20px #000a}
.blatt{position:fixed;inset:0;z-index:4;background:var(--night);padding:calc(12px + env(safe-area-inset-top)) 12px 0;display:flex;flex-direction:column;gap:10px}
.kopf{display:flex;flex-wrap:wrap;gap:8px}
#art{flex:1;display:grid;grid-template-columns:1fr 1fr;gap:8px}
#art:not([hidden])~#suche,#setlauf{order:1;flex:1 1 100%}
input{flex:1;min-width:0;min-height:48px;border:0;border-radius:6px;background:#0b0e0d;padding:0 14px;font-size:17px;-webkit-user-select:text;user-select:text}
input::placeholder{color:#c6cec1b0}
#baenke{display:flex;gap:8px;overflow-x:auto;flex:none;padding-bottom:4px;scrollbar-width:none}
#baenke button{flex:none;min-height:44px;padding:0 16px;white-space:nowrap;font-size:15px}
#liste{overflow-y:auto;flex:1;-webkit-overflow-scrolling:touch;padding-bottom:calc(20px + env(safe-area-inset-bottom))}
#liste button{display:block;width:100%;text-align:left;background:none;box-shadow:0 1px 0 #ffffff1a;border-radius:0;min-height:54px;font-size:18px;padding:6px 12px}
#liste button.an{background:var(--ivory);border-radius:6px}
#liste small{display:block;font:500 13px "Helvetica Neue",Roboto,system-ui,sans-serif;opacity:.75}
#liste .nr,#liste .teil{padding-left:42px}
#liste button em{display:inline-block;width:30px;margin-left:-30px;font-style:normal;color:var(--glow)}
#liste button.an em{color:inherit}
#liste button.weg{color:var(--soft);background:none}
#liste small.weg{color:#ffb09a;opacity:1}
#liste button.an small.weg{color:#a8281a}
#liste p{padding:24px 12px;color:var(--soft)}
#koppeln form{margin:auto;width:100%;max-width:360px;display:grid;gap:16px}
#koppeln h1{font:700 28px/1.15 "DIN Alternate","Helvetica Neue",Roboto,sans-serif}
#koppeln p{color:var(--soft)}
#code{font:700 34px "DIN Alternate","Helvetica Neue",Roboto,sans-serif;letter-spacing:.24em;text-align:center;min-height:68px}
#koppeln #fehler{color:#ffb09a;min-height:1.3em}
@media (orientation:landscape) and (max-height:560px){#app{min-height:max(100%,320px);grid-template:auto 1fr auto/1fr 1fr}#solo{min-height:44px}#looper{grid-column:2;grid-row:1/4;align-content:end;padding:10px}#preset>button{min-height:72px}#setliste button{min-height:52px}#art:not([hidden])~#suche,#setlauf{order:0;flex-basis:0}#haupt button{min-height:56px}#looper button{min-height:44px}#szenen button{min-height:48px}}
@media (min-width:700px) and (min-height:561px){#app{grid-template-rows:auto minmax(160px,320px) auto auto;align-content:start}#szenen button{font-size:24px}}
@media (max-width:350px){#szenen button{font-size:16px}.vier button{font-size:12.5px}}
@media (prefers-reduced-motion:reduce){button:active{transform:none}}
</style></head><body>
<main id="app" hidden>
<section id="preset"><button id="zurueck"><svg viewBox="0 0 20 28"><path d="M15 4 5 14l10 10"/></svg></button><button id="name"><small></small><span></span></button><button id="vor"><svg viewBox="0 0 20 28"><path d="m5 4 10 10L5 24"/></svg></button>
<div id="setliste" hidden><button id="setvorher"><svg viewBox="0 0 20 28"><path d="M17 5 8 14l9 9M3 5v18"/></svg></button><button id="stueck"><span><b></b><i></i></span><small></small></button><button id="setweiter"><svg viewBox="0 0 20 28"><path d="m3 5 9 9-9 9M17 5v18"/></svg></button></div></section>
<section id="szenen"></section>
<button id="solo"></button>
<section id="looper"><div id="lauf"><span id="zustand" role="status"></span><span id="zeit"></span></div><div id="bahn"><i></i></div>
<div id="haupt"><button id="main"></button><button id="stop"></button></div>
<div class="vier"><button id="undo"><svg viewBox="0 0 26 22"><path d="M8 3 3 8l5 5M3 8h13a6 6 0 0 1 0 12h-5"/></svg></button><button id="redo"><svg viewBox="0 0 26 22"><path d="m18 3 5 5-5 5M23 8H10a6 6 0 0 0 0 12h5"/></svg></button><button id="weg"><i></i><span></span></button><button id="mehr" aria-expanded="false"></button></div>
<div class="vier" id="zusatz" hidden><button id="half"></button><button id="reverse"></button><button id="fade"></button><button id="end"></button><button id="arm"></button><button id="snap"></button><button id="save"></button><button id="load"></button></div></section>
</main>
<div class="blatt" id="auswahl" hidden><div class="kopf"><div id="art" hidden><button id="artp"></button><button id="arts"></button></div><input id="suche" type="search" autocomplete="off" autocorrect="off" spellcheck="false"><button id="setlauf" hidden></button><button id="zu"></button></div><div id="baenke"></div><div id="liste"></div></div>
<div class="blatt" id="koppeln" hidden><form><h1></h1><p id="wie"></p><input id="code" inputmode="numeric" autocomplete="one-time-code" maxlength="6" pattern="[0-9]*"><p id="fehler" role="alert"></p><button class="an" id="los"></button></form></div>
<div id="warnung" role="alert" hidden></div>
<script>
'use strict';
const X=@TEXTE@,T=k=>X[k]??k,$=id=>document.getElementById(id);
const merk={get(){try{return localStorage.getItem('glutkern')}catch{return null}},set(v){try{v?localStorage.setItem('glutkern',v):localStorage.removeItem('glutkern')}catch{}}};
let key=null,S=null,lauf=null,rev=0,runde=0,fehl=0,presets=null,bank=null,ohne=false,sets=[],satz=null,setrev=-1,beiSets=false,gemalt='';
const zeig=(id,an)=>{$(id).hidden=!an};
const setz=(el,t)=>{if(el.textContent!==t)el.textContent=t};

async function ruf(pfad,o={},ms=12000){const a=new AbortController,t=setTimeout(()=>a.abort(),ms);try{const r=await fetch(pfad,{...o,headers:{'X-Glutkern':key??''},signal:a.signal,cache:'no-store'});return{status:r.status,daten:await r.json()}}finally{clearTimeout(t)}}
function warnen(){const t=fehl>1?T('Keine Verbindung zu Glutkern')+'. '+T('Handy und Mac müssen im selben WLAN sein.'):S&&!S.audio&&ohne?T('In Glutkern läuft gerade kein Audio'):'';setz($('warnung'),t);zeig('warnung',!!t)}
async function tun(cmd,mehr={}){try{const r=await ruf('/tun',{method:'POST',body:JSON.stringify({cmd,...mehr})},4000);if(r.status===401)trennen()}catch{fehl=2;warnen()}}

// Eine Anfrage steht immer offen; Glutkern antwortet, sobald sich etwas aendert.
async function folgen(){const ich=++runde;while(ich===runde&&key){try{const r=await ruf('/stand?seit='+rev);if(ich!==runde)return;if(r.status===401){trennen();return}if(r.status!==200)throw 0;fehl=0;rev=r.daten.rev;lauf={pos:r.daten.pos,len:r.daten.len,um:performance.now()};if(r.daten.s){S=r.daten.s;ohne=!S.audio;malen()}warnen()}catch{if(ich!==runde)return;fehl++;rev=0;warnen();await new Promise(r=>setTimeout(r,Math.min(300*fehl,2000)))}}}
function trennen(){key=null;runde++;merk.set(null);history.replaceState(null,'',location.pathname);S=null;zeig('app',false);zeig('auswahl',false);zeig('koppeln',true)}
function rein(t){key=t;merk.set(t);history.replaceState(null,'',location.pathname+'#t='+t);zeig('koppeln',false);zeig('app',true);fehl=0;rev=0;folgen()}
async function koppeln(code){setz($('fehler'),'');$('los').disabled=true;try{const r=await ruf('/koppeln',{method:'POST',body:JSON.stringify({code})},5000);if(r.status===200){$('code').value='';rein(r.daten.token);return}setz($('fehler'),T(r.status===403?'Öffne in Glutkern zuerst Mehr → Handy-Fernbedienung.':r.status===429?'Zu viele Versuche. Warte kurz.':'Der Code stimmt nicht.'))}catch{setz($('fehler'),T('Keine Verbindung zu Glutkern'))}finally{$('los').disabled=false}history.replaceState(null,'',location.pathname);zeig('koppeln',true)}

const zeitText=ms=>{const s=Math.max(0,ms)/1000;return Math.floor(s/60)+':'+String(Math.floor(s%60)).padStart(2,'0')+'.'+Math.floor(s*10%10)};
function knopf(id,text,geht,an){const b=$(id);if(b.querySelector('svg'))b.ariaLabel=T(text);else setz(b.querySelector('span')??b,T(text));b.disabled=!geht;if(an!==undefined){b.classList.toggle('an',an);b.setAttribute('aria-pressed',an)}}
function malen(){
 const L=S.loop,z=L.state,laeuft=z===2||z===3,da=laeuft||z===4,n=$('name');
 setz(n.children[0],(S.bank||T('Eigene'))+(S.dirty?T(', geändert'):''));setz(n.children[1],S.preset||T('Neuer Sound'));
 const Z=S.sets,st=$('stueck');zeig('setliste',Z.run);if(Z.run){const u=st.lastChild;setz(st.querySelector('b'),Z.open);setz(st.querySelector('i'),Z.i+1+' / '+Z.n);setz(u,Z.bad||(Z.next?T('Als Nächstes:')+' '+Z.next:'')||'\u00a0');u.className=Z.bad?'weg':'';$('setvorher').disabled=Z.i<1;$('setweiter').disabled=Z.i>=Z.n-1}
 const box=$('szenen');if(!box.children.length)S.scenes.forEach((_,i)=>{const b=document.createElement('button');b.append(document.createElement('small'),document.createElement('span'));b.onclick=()=>tun('scene',{n:i});box.append(b)});
 S.scenes.forEach((s,i)=>{const b=box.children[i],eigen=s.name!==String(i+1);setz(b.children[0],eigen?String(i+1):'');setz(b.children[1],s.name);b.disabled=!s.used;b.classList.toggle('an',i===S.scene);b.setAttribute('aria-pressed',i===S.scene)});
 knopf('solo','Solo-Boost',true,!!S.boost);$('looper').dataset.z=z;
 const h=$('main');setz(h,T(['Aufnahme','Loop schließen','Overdub','Overdub aus','Abspielen'][z]));h.className=z===0||z===1?'rot':z===3?'gruen':'an';
 const extra=[L.half&&T('halbes Tempo'),L.rev&&T('rückwärts'),L.out===1&&T('blendet aus'),L.out===2&&T('stoppt am Ende')].filter(Boolean);
 setz($('zustand'),z===0?T(L.armed?'Wartet auf den ersten Ton':'Kein Loop'):z===1?T(L.wait?'läuft bis zum Taktende':'Nimmt auf'):[T(z===3?'Overdub läuft':z===4?'Gestoppt':'Spielt'),...extra].join(', '));
 knopf('stop','Stopp',z===1||laeuft);knopf('undo','Rückgängig',da&&L.undos>0);knopf('redo','Wiederholen',(z===2||z===4)&&L.redos>0);knopf('weg','Löschen',z!==0);
 knopf('half','Halbes Tempo',da,L.half);knopf('reverse','Rückwärts',da,L.rev);knopf('fade','Ausblenden',laeuft,L.out===1);knopf('end','Am Ende stoppen',laeuft,L.out===2);
 knopf('arm','Auto-Start',z===0,L.armed);knopf('snap','Ganze Takte',true,L.snap);knopf('save','Sichern',(z===2||z===4)&&!L.busy&&!L.saved);knopf('load','Laden',z===0&&!L.busy&&L.files);
 zeichnen();if(!$('auswahl').hidden){if(Z.rev!==setrev)setsHolen();liste()}
}
function zeichnen(){if(!S||!lauf)return;const z=S.loop.state,dt=performance.now()-lauf.um;let len=lauf.len,pos=lauf.pos;
 if(z===1){len=pos=Math.min(len+dt,90000)}else if((z===2||z===3)&&len>0&&S.audio){pos+=dt*(S.loop.half?.5:1)*(S.loop.rev?-1:1);pos=((pos%len)+len)%len}
 setz($('zeit'),z===0?'':z===1?zeitText(len):zeitText(pos)+' / '+zeitText(len));$('bahn').firstChild.style.transform='scaleX('+(z===0?0:z===1?len/90000:len?pos/len:0)+')'}
(function takt(){if(S&&S.loop.state>0&&S.loop.state<4)zeichnen();requestAnimationFrame(takt)})();

// Schritte einer Setlist. Nur neu bauen, wenn sich etwas geaendert hat, sonst geht ein Tippen verloren.
function schritte(){const z=sets.find(x=>x.n===satz),R=S?.sets,hier=!!R?.run&&R.open===satz,b=$('setlauf'),neu=JSON.stringify([z,hier&&R.i]);setz(b,T(hier?'Setlist beenden':'Von vorn starten'));b.disabled=!z?.s.length;b.classList.toggle('an',hier);if(neu===gemalt)return;gemalt=neu;
 $('liste').replaceChildren(...(z?.s??[]).map((s,i)=>{const b=document.createElement('button'),name=s.id.split('/').pop().replace(/\.glut$/,''),u=document.createElement('small'),jetzt=hier&&i===R.i;b.className=(s.part?'teil':'nr')+(jetzt?' an':'')+(s.gone?' weg':'');if(!s.part){const n=document.createElement('em');n.textContent=s.nr;b.append(n)}b.append(s.t);
  u.textContent=s.bad||[name,s.scene].filter(x=>x!==s.t).join(' · ');if(s.bad)u.className='weg';b.append(u);if(jetzt)b.setAttribute('aria-current','true');b.disabled=s.gone;b.onclick=()=>{tun('set_go',{list:satz,n:i,id:s.id});zeig('auswahl',false)};return b}));
 if(!z?.s.length){const p=document.createElement('p');p.textContent=T('Noch leer');$('liste').append(p)}
 [...$('baenke').children].forEach(b=>b.classList.toggle('an',b.dataset.b===satz))}
function liste(){if(beiSets){schritte();return}const box=$('liste');if(!presets)return;const q=$('suche').value.trim().toLocaleLowerCase(),alle=presets.banks.flatMap(b=>b.p.map(n=>({n,b:b.n,id:(b.n?b.n+'/':'')+n+'.glut'}))),fav=new Set(presets.fav);
 const da=q?alle.filter(p=>(p.n+' '+p.b).toLocaleLowerCase().includes(q)).slice(0,200):bank==='*'?alle.filter(p=>fav.has(p.id)):alle.filter(p=>p.b===bank);
 box.replaceChildren(...da.map(p=>{const b=document.createElement('button');b.textContent=p.n;if(q||bank==='*'){const s=document.createElement('small');s.textContent=p.b||T('Eigene');b.append(s)}if(S&&p.id===S.id){b.className='an';b.setAttribute('aria-current','true')}b.onclick=()=>{tun('preset',{id:p.id});zeig('auswahl',false)};return b}));
 if(!da.length){const p=document.createElement('p');p.textContent=T('Nichts gefunden');box.append(p)}
 [...$('baenke').children].forEach(b=>b.classList.toggle('an',!q&&b.dataset.b===bank))}
function chips(){const l=beiSets?sets.map(z=>[z.n,z.n]):[...(presets.fav.length?[['*',T('Favoriten')]]:[]),...presets.banks.map(b=>[b.n,b.n||T('Eigene')])];
 $('baenke').replaceChildren(...l.map(([b,t])=>{const k=document.createElement('button');k.textContent=t;k.dataset.b=b;k.onclick=()=>{if(beiSets)satz=b;else{bank=b;$('suche').value=''}liste();$('liste').scrollTop=0};return k}))}
function reiter(an){beiSets=an;gemalt='';zeig('art',sets.length>0);zeig('suche',!an);zeig('setlauf',an);for(const[id,x]of[['artp',!an],['arts',an]]){$(id).classList.toggle('an',x);$(id).setAttribute('aria-pressed',x)}
 chips();liste();document.querySelector('#baenke .an')?.scrollIntoView({inline:'center',block:'nearest'});document.querySelector('#liste .an')?.scrollIntoView({block:'center'})}
function setsNehmen(d){sets=d.sets;if(!sets.some(z=>z.n===satz))satz=sets.find(z=>z.n===S?.sets.open)?.n??sets[0]?.n??null}
// Am Mac hat sich etwas an den Setlists getan, waehrend die Auswahl offen ist
async function setsHolen(){setrev=S.sets.rev;try{const r=await ruf('/setlists');if(r.status!==200||$('auswahl').hidden)return;const vor=sets.map(z=>z.n).join('/');setsNehmen(r.daten);if(beiSets&&!sets.length)reiter(false);else{zeig('art',sets.length>0);if(beiSets){if(vor!==sets.map(z=>z.n).join('/'))chips();liste()}}}catch{}}
async function auswahl(){$('suche').value='';$('liste').replaceChildren();gemalt='';zeig('auswahl',true);setrev=S?.sets.rev;try{const[r,q]=await Promise.all([ruf('/presets'),ruf('/setlists')]);if(r.status===401||q.status===401){trennen();return}presets=r.daten;satz=S?.sets.open;setsNehmen(q.daten)}catch{fehl=2;warnen();zeig('auswahl',false);return}
 const namen=presets.banks.map(b=>b.n);bank=namen.includes(S?.bank??'')?S?.bank??'':namen[0]??'';reiter(!!S?.sets.run&&sets.length>0)}

$('zurueck').ariaLabel=T('Vorheriges Preset');$('vor').ariaLabel=T('Nächstes Preset');$('zurueck').onclick=()=>tun('preset_prev');$('vor').onclick=()=>tun('preset_next');$('name').onclick=auswahl;$('stueck').onclick=auswahl;
$('setvorher').ariaLabel=T('Setlist: Schritt zurück');$('setweiter').ariaLabel=T('Setlist: Schritt vor');$('setvorher').onclick=()=>tun('set_prev');$('setweiter').onclick=()=>tun('set_next');setz($('artp'),T('Presets'));setz($('arts'),T('Setlist'));$('artp').onclick=()=>reiter(false);$('arts').onclick=()=>reiter(true);
$('setlauf').onclick=()=>{if(S?.sets.run&&S.sets.open===satz)tun('set_stop');else{tun('set_start',{list:satz});zeig('auswahl',false)}};
setz($('zu'),T('Schließen'));$('zu').onclick=()=>zeig('auswahl',false);$('suche').placeholder=T('Suchen');$('suche').ariaLabel=T('Suchen');$('suche').oninput=liste;
for(const c of['undo','redo','half','reverse','fade','end','arm','snap','save','load'])$(c).onclick=()=>tun(c);
// Aufnahme und Stopp schon beim Beruehren, nicht erst beim Loslassen: der Loop soll sitzen.
for(const c of['main','stop']){let um=-1e9;$(c).addEventListener('pointerdown',e=>{if(e.button===0&&!$(c).disabled){um=performance.now();tun(c)}});$(c).onclick=e=>{if(e.detail===0&&performance.now()-um>600)tun(c)}}
// Solo-Boost: kurz tippen schaltet um, gehalten gilt er nur so lange. Das Loslassen wartet auf das Druecken.
{const w=$('solo');let d=null,um=-1e9;const hoch=()=>{const x=d;d=null;x?.then(()=>tun('boost_up'))};w.addEventListener('pointerdown',e=>{if(e.button!==0||d)return;um=performance.now();try{w.setPointerCapture(e.pointerId)}catch{}d=tun('boost_down')});for(const e of['pointerup','pointercancel'])w.addEventListener(e,hoch);w.addEventListener('contextmenu',e=>e.preventDefault());w.onclick=e=>{if(e.detail===0&&performance.now()-um>600)tun('boost')}}
{const w=$('weg');let t=0;const los=()=>{clearTimeout(t);t=0;w.classList.remove('h')},an=()=>{if(w.disabled||t)return;w.classList.add('h');t=setTimeout(()=>{los();tun('clear')},700)};w.addEventListener('pointerdown',an);for(const e of['pointerup','pointercancel','pointerleave','blur'])w.addEventListener(e,()=>{if(t)setz($('zustand'),T('Halten zum Löschen'));los()});w.addEventListener('keydown',e=>{if(e.key==='Enter'||e.key===' ')an()});w.addEventListener('keyup',los);w.addEventListener('contextmenu',e=>e.preventDefault())}
$('mehr').textContent=T('Mehr');$('mehr').onclick=()=>{const an=$('zusatz').hidden;zeig('zusatz',an);$('mehr').classList.toggle('an',an);$('mehr').setAttribute('aria-expanded',an)};
setz(document.querySelector('#koppeln h1'),T('Handy-Fernbedienung'));setz($('wie'),T('Öffne in Glutkern Mehr → Handy-Fernbedienung und tippe den Code ein.'));setz($('los'),T('Verbinden'));$('code').ariaLabel=T('Code');
document.querySelector('#koppeln form').onsubmit=e=>{e.preventDefault();koppeln($('code').value)};
document.addEventListener('visibilitychange',()=>{if(!document.hidden&&key){rev=0;folgen()}});
function anfang(){const h=new URLSearchParams(location.hash.slice(1)),k=h.get('k'),t=h.get('t')??merk.get();if(k){runde++;koppeln(k)}else if(t)rein(t);else zeig('koppeln',true)}
addEventListener('hashchange',()=>{if(location.hash.startsWith('#k='))anfang()});
anfang();
</script></body></html>
)SEITE";
