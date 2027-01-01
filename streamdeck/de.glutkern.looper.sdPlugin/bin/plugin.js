// Glutkern Looper fuer Stream Deck. Lauscht nur auf diesem Rechner; jede laufende Glutkern-Instanz (App oder Plugin in der DAW) meldet sich hier an.
import net from 'node:net';
import { execFile } from 'node:child_process';
import { bild, lage, leiste, Leer, Aufnahme, Spielt, Overdub, Gestoppt } from './bild.js';
import { anzeige } from './anzeige.js';

const arg = n => process.argv[process.argv.indexOf(n) + 1], P = 'de.glutkern.looper.', PORT = Number(process.env.GLUTKERN_PORT) || 47811, SEITE = 'profiles/Looper', MEHR = 'profiles/LooperMehr', HALTEN = 600;
const ws = new WebSocket(`ws://127.0.0.1:${arg('-port')}`), uuid = arg('-pluginUUID');
const sende = o => { if (ws.readyState === 1) ws.send(JSON.stringify(o)); };
const melde = m => sende({ event: 'logMessage', payload: { message: m } });

// ---- Glutkern
const inst = new Set(); let gewaehlt = null, zaehler = 0;
const rang = i => (i.s.audio ? 4 : 0) + (i.s.state !== Leer ? 2 : 0);       // erst wer Ton hat, dann wer schon einen Loop hat, dann wer zuletzt benutzt wurde
function aktuell() {
  let b = null; for (const i of inst) if (i.s && (!b || rang(i) > rang(b) || (rang(i) === rang(b) && i.zuletzt > b.zuletzt))) b = i;
  if (gewaehlt && inst.has(gewaehlt) && gewaehlt.s.audio && [Aufnahme, Overdub].includes(gewaehlt.s.state)) return gewaehlt;   // mitten in der Aufnahme nie wechseln
  return gewaehlt = b;
}
const zustand = () => { const i = aktuell(); return i ? { da: true, ...i.s, nr: i.nr } : { da: false }; };
const befehl = (cmd, mehr) => { const i = aktuell(); if (!i) return false; i.sock.write(JSON.stringify({ cmd, ...mehr }) + '\n'); return true; };
const server = net.createServer(sock => {
  const i = { sock, nr: ++zaehler, s: null, zuletzt: Date.now() }; let rest = ''; inst.add(i); sock.setNoDelay(true); sock.setEncoding('utf8');
  sock.on('data', d => {
    rest += d; const z = rest.split('\n'); rest = z.pop(); if (rest.length > 65536) return sock.destroy();
    for (const l of z) try { const s = JSON.parse(l); if (typeof s.state !== 'number') return sock.destroy(); if (i.s && s.state !== i.s.state) i.zuletzt = Date.now(); if (i.s && s.fail > i.s.fail) for (const [c, k] of tasten) if (k.art === 'datei' && i === gewaehlt) warne(c); i.s = s; } catch { return sock.destroy(); }
    male();
  });
  sock.on('error', () => {}); sock.on('close', () => { inst.delete(i); male(); });
});
server.on('error', e => { melde(`Port ${PORT}: ${e.message}`); setTimeout(lausche, 2000); });
const lausche = () => server.listen(PORT, '127.0.0.1'); lausche();

// ---- Tasten
const tasten = new Map();                                                    // context -> { art, neo, geraet, o, letzte, ... }
function male() {
  const s = zustand(), t = Date.now();
  for (const [context, k] of tasten) {
    if (k.art === 'anzeige') { if (t - (k.wann ?? 0) < 90) continue; k.wann = t; }      // hoechstens etwa zehn Bilder je Sekunde
    if (k.neo) { const b = k.art === 'anzeige' ? anzeige(s, t, k.o, k.m ??= {}) : leiste(s, t); if (b !== k.letzte) { k.letzte = b; sende({ event: 'setFeedback', context, payload: { bild: 'data:image/svg+xml;base64,' + Buffer.from(b).toString('base64') } }); } continue; }
    const o = { nach: k.o.nach, halten: k.ab ? Math.min(1, (t - k.ab) / HALTEN) : 0, hinweis: t < (k.hinweis ?? 0) }, b = bild(k.art, s, t, o);
    if (b !== k.letzte) { k.letzte = b; sende({ event: 'setImage', context, payload: { image: 'data:image/svg+xml;charset=utf8,' + encodeURIComponent(b), target: 0 } }); }
  }
}
setInterval(() => { if (tasten.size) male(); }, 100);

// ---- Seiten
// Stream Deck merkt sich nur das eine vorherige Profil. Direkt von „Looper“ nach „Looper Mehr“ und zurück ginge es deshalb nur noch zwischen
// diesen beiden hin und her. Zwischen den eigenen Seiten geht es darum immer über das Profil davor, dann bleibt es das vorherige.
const ort = new Map(), umwege = new Map();                                   // Gerät -> 'seite' | 'mehr' | 'beide' (Mehr, geöffnet aus Looper)
const zeige = (g, profile) => sende({ event: 'switchToProfile', context: uuid, device: g, payload: profile ? { profile } : {} });
const drin = g => [...tasten.values()].some(k => k.art === 'heim' && k.geraet === g) ? ort.get(g) : undefined;
function weiter(g, ms) { const u = umwege.get(g); if (!u) return; clearTimeout(u.uhr); u.uhr = setTimeout(() => { umwege.delete(g); zeige(g, u.ziel); }, ms); }
function gehe(g, art) {
  if (umwege.has(g)) return; const von = drin(g), ueber = (ziel, neu) => { ort.set(g, neu); umwege.set(g, { ziel }); zeige(g); weiter(g, 500); };
  if (art === 'heim') { if (von === 'beide') return ueber(SEITE, 'seite'); ort.delete(g); return zeige(g); }
  const ziel = art === 'mehr' ? MEHR : SEITE; if (von) return ueber(ziel, art === 'mehr' && von !== 'mehr' ? 'beide' : art); ort.set(g, art); zeige(g, ziel);
}

const warne = context => sende({ event: 'showAlert', context });
function druck(context, k, mehrfach) {
  const s = zustand();
  if (['seite', 'mehr', 'heim'].includes(k.art)) return gehe(k.geraet, k.art);
  if (!s.da) return k.art === 'haupt' ? execFile('/usr/bin/open', ['-a', 'Glutkern'], e => { if (e) warne(context); }) : warne(context);
  const l = lage(k.art, s); if (k.art === 'solo' && l.cmd) { befehl(l.cmd); if (mehrfach) befehl('boost_up'); else k.solo = true; return; } if (l) return l.cmd && befehl(l.cmd);
  switch (k.art) {
    case 'haupt': return s.audio ? befehl(k.o.nach === 'play' ? 'main' : 'dub') : warne(context);
    case 'play': if (s.state !== Leer) befehl(s.state === Spielt || s.state === Overdub ? 'stop' : 'play'); return;
    case 'undo': if (s.undo) befehl('undo'); return;
    case 'loeschen':
      if (s.state === Leer) return; if (mehrfach || k.o.sofort) return befehl('clear');
      k.ab = Date.now(); k.uhr = setTimeout(() => { k.ab = 0; befehl('clear'); }, HALTEN); return male();
    case 'lauter': case 'leiser': {
      const schritt = () => befehl('level', { steps: k.art === 'lauter' ? 1 : -1 }); schritt();
      if (!mehrfach) k.uhr = setTimeout(() => { k.takt = setInterval(schritt, 120); }, 400);
    }
  }
}
function los(k) { if (k.solo) { k.solo = false; befehl('boost_up'); } clearTimeout(k.uhr); clearInterval(k.takt); if (k.ab) { k.ab = 0; k.hinweis = Date.now() + 1200; } }

ws.addEventListener('open', () => sende({ event: arg('-registerEvent'), uuid }));
ws.addEventListener('close', () => process.exit(0));
ws.addEventListener('message', ({ data }) => {
  const m = JSON.parse(data), { event, context, payload: p } = m; const k = tasten.get(context);
  if (event === 'willAppear') {
    const neo = p.controller === 'Neo'; tasten.set(context, { art: m.action.slice(P.length), neo, geraet: m.device, o: p.settings ?? {} });
    if (neo) sende({ event: 'setFeedbackLayout', context, payload: { layout: 'layouts/leiste.json' } }); male();
  }
  else if (event === 'willDisappear') { if (k) los(k); tasten.delete(context); if (k?.art === 'heim') weiter(k.geraet, 100); }
  else if (event === 'didReceiveSettings') { if (k) { k.o = p.settings ?? {}; k.wann = 0; male(); } }
  else if (event === 'keyDown') druck(context, k ?? { art: m.action.slice(P.length), geraet: m.device, o: p.settings ?? {} }, !!p.isInMultiAction);
  else if (event === 'keyUp') { if (k) { los(k); male(); } }
  else if (event === 'systemDidWakeUp' || event === 'deviceDidConnect') { for (const x of tasten.values()) { x.letzte = null; x.wann = 0; } male(); }
});
