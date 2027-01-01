// Glutkern-Anzeige fuer die Infoleiste (232 x 50): zeigt das Preset und wechselt von selbst, wenn gerade etwas anderes wichtiger ist.
// Reine Funktionen; "m" ist das Gedaechtnis einer Anzeige (anfangs {}). Die Felder s.app und s.tuner schickt Glutkern erst ab der Fassung nach dem 30.12.2026.
import { leiste, puls, zeit, Leer, Aufnahme, Spielt, Overdub } from './bild.js';
const hell = '#efe8d2', matt = '#a3ada7', glut = '#ffab5e', gruen = '#6fe08f', rot = [232, 52, 38], schrift = 'font-family="DIN Alternate" font-weight="bold"';
const rotTon = t => `rgb(${rot.map(v => Math.round(v * puls(t, 1000))).join(',')})`;
export const HALT = 700, NEU = 1800, NEU_REC = 1200, REC_RUHE = 2000;         // Mindestdauer einer Ansicht, Einblendung bei neuem Preset, dieselbe waehrend einer Aufnahme, Pause bis zur naechsten

// ---- Text einpassen. Breiten der DIN Alternate in Tausendsteln, ab Leerzeichen; Akzente zaehlen wie der Grundbuchstabe
const B = [240, 258, 333, 480, 480, 519, 648, 240, 278, 278, 352, 600, 240, 407, 240, 333, 480, 480, 480, 480, 480, 480, 480, 480, 480, 480, 240, 240, 600, 600, 600, 463, 800, 610, 610, 556, 630, 556, 537, 610, 648, 258, 481, 630, 556, 758, 684, 610, 593, 610, 610, 574, 500, 630, 556, 832, 536, 500, 519, 278, 333, 278, 600, 500, 240, 500, 519, 444, 519, 500, 278, 519, 537, 240, 258, 519, 258, 852, 537, 500, 519, 519, 389, 480, 278, 537, 444, 722, 480, 444, 444, 278, 222, 278, 600];
const mehr = { '–': 500, '…': 1000, 'ß': 537, '‘': 240, '’': 240, '„': 333, '“': 333, '”': 333, '−': 600, '·': 240, 'Æ': 907, 'æ': 778, 'Ø': 610, 'ø': 500 };
const teile = s => [...new Intl.Segmenter('de').segment(s)].map(x => x.segment);
const breite = (s, g) => teile(s).reduce((a, c) => a + (mehr[c] ?? B[c.normalize('NFD').charCodeAt(0) - 32] ?? 1000), 0) * g / 1000;
const kuerze = (s, g, w) => { if (breite(s, g) <= w) return s; const z = teile(s); while (z.length && breite(z.join('').trimEnd() + '…', g) > w) z.pop(); return z.join('').replace(/[\s–-]+$/, '') + '…'; };
const passt = (s, w, gross) => Math.min(gross, Math.floor(w / Math.max(0.001, breite(s, 1)) * 2) / 2);
const putz = s => String(s ?? '').replace(/[\u0000-\u001f\u007f\ufffe\uffff]/g, ' ').replace(/[\ud800-\udbff](?![\udc00-\udfff])|(?<![\ud800-\udbff])[\udc00-\udfff]/g, '').replace(/—/g, '–').replace(/\s+/g, ' ').trim().slice(0, 200);
const xml = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
const w = (x, y, g, f, z, a = 'start') => `<text x="${x}" y="${y}" text-anchor="${a}" ${schrift} font-size="${g}" fill="${f}">${xml(z)}</text>`;
const rahmen = z => `<svg xmlns="http://www.w3.org/2000/svg" width="232" height="50" viewBox="0 0 232 50"><rect width="232" height="50" fill="#000"/>${z}</svg>`;
const balken = (k, f) => `<rect x="4" y="35" width="224" height="8" rx="4" fill="#2c3531"/>${k > 0 ? `<rect x="4" y="35" width="${Math.max(8, Math.round(224 * Math.min(1, k)))}" height="8" rx="4" fill="${f}"/>` : ''}`;
const mitte = (s, f) => { const g = passt(s, 220, 22); return rahmen(w(116, Math.round(25 + g * 0.36), g, f, s, 'middle')); };

// Zwei Zeilen: am liebsten am Gedankenstrich (Titel – Band), sonst dort, wo die laengere Zeile am kuerzesten wird
function zweiZeilen(s, platz) {
  let b = null; for (let i = s.indexOf(' '); i > 0; i = s.indexOf(' ', i + 1)) {
    let a = s.slice(0, i), c = s.slice(i + 1); const strich = /\s[–-]$/.test(a); if (strich) a = a.slice(0, -2); if (/^[–-]\s/.test(c)) continue;
    const g = passt([a, c].reduce((x, y) => breite(x, 1) > breite(y, 1) ? x : y), platz, 21), rang = g * (strich ? 1.25 : 1); if (!b || rang > b.rang) b = { rang, g, z: [a, c] };
  }
  return b;
}
const szene = (n, name) => putz(name) || `Szene ${Number(n) + 1}`;
export function presetBild(s, t, aufnahme = false) {
  const a = s.app, name = putz(a.preset) || 'Neuer Sound', X = 44, platz = 186;
  const kachel = aufnahme ? `<rect x="2" y="8" width="34" height="34" rx="6" fill="${rotTon(t)}"/>` + w(19, 34.5, 26, '#fff', String(Number(a.scene) + 1), 'middle') : `<rect x="2" y="8" width="34" height="34" rx="6" fill="${glut}"/>` + w(19, 34.5, 26, '#141a17', String(Number(a.scene) + 1), 'middle');
  const platzNr = a.set ? `${Number(a.set.i) + 1}/${Number(a.set.n)}` : '', unten = [s.audio ? '' : 'Kein Audio', platzNr, putz(a.part)].filter(Boolean).join(' · '), g = passt(name, platz, unten ? 24 : 27);
  const eine = (n, g) => rahmen(kachel + (unten ? w(X, 23, g, hell, n) + w(X, 43, 16, s.audio ? matt : glut, kuerze(unten, 16, platz)) : w(X, Math.round(25 + g * 0.36), g, hell, n)));
  if (g >= 18) return eine(name, g);
  const z = zweiZeilen(name, platz); if (!z || !s.audio) return eine(kuerze(name, 18, platz), 18);
  const h = Math.max(17, z.g); let [o, u] = z.z; if (z.g < 17) { const x = name.split(' '); o = ''; while (x.length > 1 && breite(`${o} ${x[0]}`.trim(), h) <= platz) o = `${o} ${x.shift()}`.trim(); if (!o) return eine(kuerze(name, 18, platz), 18); u = x.join(' '); }
  return rahmen(kachel + w(X, 21, h, hell, kuerze(o, h, platz)) + w(X, 43, h, hell, kuerze(u, h, platz)));
}
const NOTEN = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'H'];
function tunerBild(s, m, t) {
  let { note, cents } = s.tuner; if (note >= 0) { m.cents = m.note === note && t - m.gehoert < 500 ? m.cents + (cents - m.cents) * 0.5 : cents; m.note = note; m.gehoert = t; } else if (t - (m.gehoert ?? -1e9) < 700) note = m.note;      // kurze Aussetzer ueberbruecken, Zittern daempfen
  const da = note >= 0, c = da ? Math.round(Math.max(-50, Math.min(50, m.cents))) : 0, gut = da && Math.abs(c) < 3, x = 122 + c * 1.12, k = [];
  for (let i = -50; i <= 50; i += 10) k.push(`<rect x="${121 + i * 1.12}" y="${i % 50 ? 30 : 24}" width="2" height="${i % 50 ? 10 : 16}" fill="#5d6862"/>`);
  const n = da ? (note % 12 === 11 ? s.app?.h || 'H' : NOTEN[note % 12]) : '–';
  return rahmen(w(28, 38, n.length > 1 ? 34 : 38, gut ? gruen : da ? hell : '#5d6862', n, 'middle') + k.join('') + `<rect x="118" y="10" width="8" height="30" rx="2" fill="${gut ? gruen : '#28482f'}"/>` + (da && !gut ? `<rect x="${(x - 2.5).toFixed(1)}" y="7" width="5" height="36" rx="2" fill="${glut}"/>` : '') + (da ? w(230, 33, 21, gut ? gruen : hell, (c > 0 ? '+' : c < 0 ? '−' : '') + Math.abs(c), 'end') : w(230, 31, 16, matt, 'Tuner', 'end')));
}
function loopBild(s) {
  const besonders = s.out || s.half || s.rev; if (besonders) return null; const rechts = zeit(s.pos), platz = 200 - breite(rechts, 18) - 8;
  return rahmen(`<path d="M6 9V25L20 17Z" fill="${gruen}"/>` + w(27, 24, 19, hell, kuerze(putz(s.app.preset), 19, platz)) + w(228, 24, 18, hell, rechts, 'end') + balken(s.len > 0 ? s.pos / s.len : 0, gruen));
}
function rawBild(s, t) { return rahmen(`<circle cx="12" cy="17" r="7" fill="${rotTon(t)}"/>` + w(26, 24, 19, hell, 'Raw-Aufnahme') + w(228, 24, 18, hell, zeit(s.app.raw * 1000), 'end') + w(26, 44, 16, matt, kuerze(putz(s.app.preset), 16, 202))); }
function morphBild(s) { const o = s.app.morph, z = szene(o.to, o.part); return rahmen(w(4, 24, 19, glut, 'Morph') + `<path d="M64 17H80M74 11L80 17L74 23" fill="none" stroke="${glut}" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"/>` + w(90, 24, 19, hell, kuerze(z, 19, 138)) + balken(o.pos / 100, glut)); }
// Solo-Boost: grosses Schild statt der Szenen-Kachel, Preset und Szene bleiben lesbar
function soloBild(s) { const a = s.app, name = putz(a.preset) || 'Neuer Sound', X = 86, platz = 144, g = Math.max(18, passt(name, platz, 23)); return rahmen(`<rect x="2" y="6" width="76" height="38" rx="6" fill="${glut}"/>` + w(40, 34, 26, '#141a17', 'SOLO', 'middle') + w(X, 23, g, hell, kuerze(name, g, platz)) + w(X, 43, 16, s.audio ? matt : glut, s.audio ? kuerze(szene(a.scene, a.part), 16, platz) : 'Kein Audio')); }
function taktBild(s) { const a = s.app, z = String(Math.round(a.bpm * 10) / 10).replace('.', ','), g = z.length > 3 ? 27 : 32, x = 4 + breite(z, g); return rahmen(w(4, 36, g, glut, z) + w(x + 5, 36, 15, matt, 'BPM') + w(106, 22, 18, hell, a.drums ? a.metro ? 'Drums + Metro' : 'Drums' : 'Metronom') + w(106, 43, 16, matt, kuerze(putz(a.preset), 16, 122))); }

// ---- Was ist gerade dran? Weiter vorn geht vor.
const RANG = ['tuner', 'aufnahme', 'raw', 'solo', 'morph', 'loop', 'takt', 'preset'];
function lageVon(s) {
  const a = s.app; if (s.tuner) return 'tuner'; if (s.audio && (s.state === Aufnahme || s.state === Overdub || s.armed)) return 'aufnahme'; if (a.raw >= 0) return 'raw'; if (a.boost) return 'solo'; if (a.morph) return 'morph';
  if (s.audio && s.state === Spielt) return 'loop'; if (a.drums || a.metro) return 'takt'; return 'preset';
}
const male = (art, s, m, t) => art === 'tuner' ? tunerBild(s, m, t) : art === 'aufnahme' ? leiste(s, t) : art === 'raw' ? rawBild(s, t) : art === 'solo' ? soloBild(s) : art === 'morph' ? morphBild(s) : art === 'loop' ? loopBild(s) ?? leiste(s, t) : art === 'takt' ? taktBild(s) : presetBild(s, t);
// s: Zustand wie in bild.js, dazu app, tuner und nr (welche Glutkern-Instanz). o.zeigt: 'preset' fuer nur das Preset, sonst automatisch
export function anzeige(s, t, o, m) {
  const nur = o?.zeigt === 'preset', setz = (art, b) => { if (m.art !== art) { m.art = art; m.seit = t; } m.bild = b; return b; };
  if (!s.da) { m.stand = null; m.neuBis = 0; return setz('aus', mitte('Glutkern ist aus', '#7f8a83')); }
  if (typeof s.app?.preset !== 'string') { m.stand = null; return setz('alt', nur ? rahmen(w(116, 21, 18, hell, 'Preset-Anzeige', 'middle') + w(116, 42, 16, matt, 'Glutkern bitte aktualisieren', 'middle')) : s.audio && s.state === Leer && !s.armed ? mitte('Glutkern bereit', hell) : leiste(s, t)); }      // aeltere App: nur Looper
  if (nur) return s.app.boost ? setz('solo', soloBild(s)) : setz('preset', presetBild(s, t));
  const jetzt = lageVon(s), rec = jetzt === 'aufnahme' || jetzt === 'raw', stand = JSON.stringify([s.app.preset, s.app.scene]);
  if (m.stand && m.nr === s.nr && m.stand !== stand && jetzt !== 'preset' && jetzt !== 'solo' && !(rec && t < (m.ruheBis ?? 0))) { m.neuBis = t + (rec ? NEU_REC : NEU); m.ruheBis = m.neuBis + REC_RUHE; }
  m.stand = stand; m.nr = s.nr; if (rec && m.neuBis > t + NEU_REC) m.neuBis = t + NEU_REC;
  if (jetzt !== 'tuner' && jetzt !== 'solo' && t < (m.neuBis ?? 0)) return setz('neu', presetBild(s, t, rec));
  if (RANG.includes(m.art) && RANG.indexOf(jetzt) > RANG.indexOf(m.art) && t - m.seit < HALT) return m.bild;      // zu Unwichtigerem erst nach der Mindestdauer
  return setz(jetzt, male(jetzt, s, m, t));
}
