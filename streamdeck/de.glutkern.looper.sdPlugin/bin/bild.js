// Zeichnet Tasten (144 x 144) und Infoleiste (232 x 50) als SVG. Reine Funktionen, damit sie sich ohne Geraet pruefen lassen.
export const Leer = 0, Aufnahme = 1, Spielt = 2, Overdub = 3, Gestoppt = 4;
const hell = '#efe8d2', matt = '#7f8a83', rot = [232, 52, 38], gruen = [62, 190, 88], glut = '#ffab5e';
const schrift = 'font-family="DIN Alternate" font-weight="bold"';
const farbe = (c, k) => `rgb(${c.map(v => Math.round(v * k)).join(',')})`;
export const zeit = ms => { const s = Math.floor(ms / 1000); return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`; };
// Weiches Blinken: 0.35 bis 1, in Stufen, damit gleiche Bilder nicht doppelt gesendet werden
export const puls = (t, dauer) => 0.35 + 0.65 * Math.round(8 * (0.5 + 0.5 * Math.cos(2 * Math.PI * t / dauer))) / 8;

const text = (s, y, g, f, x = 72) => `<text x="${x}" y="${y}" text-anchor="middle" ${schrift} font-size="${g}" fill="${f}">${s}</text>`;
function ring(anteil, f, r = 41, b = 7) {
  const cx = 72, cy = 57, a = Math.min(0.9999, Math.round(anteil * 96) / 96), w = 2 * Math.PI * a;
  const bahn = `<circle cx="${cx}" cy="${cy}" r="${r}" fill="none" stroke="#000" stroke-opacity="0.38" stroke-width="${b}"/>`;
  return a <= 0 ? bahn : bahn + `<path d="M${cx} ${cy - r}A${r} ${r} 0 ${a > 0.5 ? 1 : 0} 1 ${(cx + r * Math.sin(w)).toFixed(2)} ${(cy - r * Math.cos(w)).toFixed(2)}" fill="none" stroke="${f}" stroke-width="${b}" stroke-linecap="round"/>`;
}
const zeichen = {
  punkt: f => `<circle cx="72" cy="57" r="20" fill="${f}"/>`,
  play: f => `<path d="M60 36L60 78L95 57Z" fill="${f}" stroke="${f}" stroke-width="5" stroke-linejoin="round"/>`,
  stopp: f => `<rect x="54" y="39" width="36" height="36" rx="5" fill="${f}"/>`,
  plus: f => `<path d="M72 37V77M52 57H92" stroke="${f}" stroke-width="10" stroke-linecap="round"/>`,
  minus: f => `<path d="M52 57H92" stroke="${f}" stroke-width="10" stroke-linecap="round"/>`,
  zurueck: f => `<path d="M50 48H80A17 17 0 0 1 80 82H58" fill="none" stroke="${f}" stroke-width="9" stroke-linecap="round"/><path d="M58 30L38 48L58 66Z" fill="${f}" stroke="${f}" stroke-width="4" stroke-linejoin="round"/>`,
  korb: f => `<path d="M46 39H98M62 38V30H82V38" fill="none" stroke="${f}" stroke-width="7" stroke-linecap="round" stroke-linejoin="round"/><path d="M52 48L56 86H88L92 48Z" fill="${f}" stroke="${f}" stroke-width="5" stroke-linejoin="round"/>`,
  schleife: f => `<path d="M72 57C60 36 34 36 34 57S60 78 72 57S110 36 110 57S84 78 72 57Z" fill="none" stroke="${f}" stroke-width="9" stroke-linejoin="round"/>`,
  pfeil: f => `<path d="M88 30L56 57L88 84" fill="none" stroke="${f}" stroke-width="11" stroke-linecap="round" stroke-linejoin="round"/>`,
};
const taste = (grund, inhalt) => `<svg xmlns="http://www.w3.org/2000/svg" width="144" height="144" viewBox="0 0 144 144"><rect width="144" height="144" fill="${grund}"/>${inhalt}</svg>`;
const dunkel = '#242c28';
const einfach = (z, wort, an) => taste(dunkel, zeichen[z](an ? hell : '#4a544e') + text(wort, 130, 26, an ? hell : '#5d6862'));

// Neue Funktionen (App ab "ver" 2). Zeile unten: was der naechste Druck tut. Orange heisst eingeschaltet, matt heisst: geht gerade nicht.
const gelb = [255, 171, 94], neu = {
  redo: f => `<path d="M94 48H64A17 17 0 0 0 64 82H86" fill="none" stroke="${f}" stroke-width="9" stroke-linecap="round"/><path d="M86 30L106 48L86 66Z" fill="${f}" stroke="${f}" stroke-width="4" stroke-linejoin="round"/>`,
  halb: f => `<text x="72" y="82" text-anchor="middle" ${schrift} font-size="62" fill="${f}">½</text>`,
  rueck: f => `<path d="M70 36V78L40 57ZM104 36V78L74 57Z" fill="${f}" stroke="${f}" stroke-width="5" stroke-linejoin="round"/>`,
  ausblenden: f => `<path d="M34 34V80H112Z" fill="${f}" stroke="${f}" stroke-width="5" stroke-linejoin="round"/>`,
  ende: f => `<path d="M40 38V76L74 57Z" fill="${f}" stroke="${f}" stroke-width="5" stroke-linejoin="round"/><path d="M100 34V80" stroke="${f}" stroke-width="10" stroke-linecap="round"/>`,
  auto: f => `<path d="M30 57H44L54 34L68 80L78 50L84 57H88" fill="none" stroke="${f}" stroke-width="7" stroke-linecap="round" stroke-linejoin="round"/><circle cx="104" cy="57" r="11" fill="${f}"/>`,
  takt: f => `<path d="M34 34V80M72 34V80M110 34V80" stroke="${f}" stroke-width="7" stroke-linecap="round"/><path d="M34 57H110" stroke="${f}" stroke-width="7"/>`,
  sichern: f => `<path d="M72 26V60M55 46L72 63L89 46" fill="none" stroke="${f}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/><path d="M38 66V84H106V66" fill="none" stroke="${f}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>`,
  laden: f => `<path d="M72 64V30M55 45L72 28L89 45" fill="none" stroke="${f}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/><path d="M38 66V84H106V66" fill="none" stroke="${f}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>`,
  haken: f => `<path d="M46 58L64 77L100 36" fill="none" stroke="${f}" stroke-width="11" stroke-linecap="round" stroke-linejoin="round"/>`,
  solo: f => `<path d="M72 26L104 58H86V84H58V58H40Z" fill="${f}" stroke="${f}" stroke-width="5" stroke-linejoin="round"/>`,
  mehr: f => `<circle cx="44" cy="57" r="10" fill="${f}"/><circle cx="72" cy="57" r="10" fill="${f}"/><circle cx="100" cy="57" r="10" fill="${f}"/>`,
};
const tot = '#4a544e', totText = '#5d6862';
const feld = (z, wort, art, t = 0) => {                                       // art: aus (geht nicht), bereit, an, laeuft (pulsiert)
  const f = art === 'aus' ? tot : art === 'bereit' ? hell : art === 'an' ? glut : farbe(gelb, puls(t, 1000)), g = wort.length > 8 ? 20 : wort.length > 7 ? 23 : 26;
  return taste(art === 'an' || art === 'laeuft' ? '#4a3018' : dunkel, neu[z](f) + text(wort, 130, g, art === 'aus' ? totText : hell));
};
// Was eine neue Taste gerade kann: { z: Zeichen, wort, art, cmd }. Ohne cmd tut ein Druck nichts. Das Plugin und die Bilder nutzen dieselbe Auskunft.
export function lage(art, s) {
  const kann = s.da && s.ver >= 2, laeuft = kann && s.audio && (s.state === Spielt || s.state === Overdub), loop = laeuft || (kann && s.audio && s.state === Gestoppt), x = (z, wort, a, cmd) => ({ z, wort, art: a, cmd });
  switch (art) {
    case 'redo': return loop && s.redos > 0 && s.state !== Overdub ? x('redo', 'REDO', 'bereit', 'redo') : x('redo', 'REDO', 'aus');
    case 'halb': return !loop ? x('halb', 'TEMPO', 'aus') : s.half ? x('halb', 'NORMAL', 'an', 'half') : x('halb', 'HALB', 'bereit', 'half');
    case 'rueck': return !loop ? x('rueck', 'RÜCKW.', 'aus') : s.rev ? x('rueck', 'VORWÄRTS', 'an', 'reverse') : x('rueck', 'RÜCKW.', 'bereit', 'reverse');
    case 'ausblenden': return !laeuft ? x('ausblenden', 'FADE', 'aus') : s.out === 1 ? x('ausblenden', 'WEITER', 'laeuft', 'fade') : x('ausblenden', `FADE ${String(Math.round(s.fade * 10) / 10).replace('.', ',')} s`, 'bereit', 'fade');
    case 'ende': return !laeuft ? x('ende', 'BIS ENDE', 'aus') : s.out === 2 ? x('ende', 'WEITER', 'laeuft', 'end') : x('ende', 'BIS ENDE', 'bereit', 'end');
    case 'auto': return !kann || !s.audio || s.state !== Leer ? x('auto', 'AUTO', 'aus') : s.armed ? x('auto', 'ABBRUCH', 'laeuft', 'arm') : x('auto', 'AUTO', 'bereit', 'arm');
    case 'takt': return !kann ? x('takt', 'TAKTE', 'aus') : s.snap ? x('takt', 'FREI', 'an', 'snap') : x('takt', 'TAKTE', 'bereit', 'snap');
    case 'datei':
      if (!kann) return x('sichern', 'SICHERN', 'aus'); if (s.busy) return x(s.state === Leer ? 'laden' : 'sichern', 'MOMENT', 'laeuft');
      if (s.state === Leer) return s.files && s.audio && !s.armed ? x('laden', 'LADEN', 'bereit', 'load') : x('laden', 'LADEN', 'aus');
      if (s.saved) return x('haken', 'GESICHERT', 'aus'); return s.state === Spielt || s.state === Gestoppt ? x('sichern', 'SICHERN', 'bereit', 'save') : x('sichern', 'SICHERN', 'aus');
    case 'solo': return typeof s.app?.boost !== 'boolean' ? x('solo', 'SOLO', 'aus') : x('solo', 'SOLO', s.app.boost ? 'an' : 'bereit', 'boost_down');      // Loslassen schickt boost_up, das Halten misst Glutkern
    default: return null;
  }
}

// s: { da, audio, state, len, pos, undo, level }, t: Millisekunden, o: { nach, halten (0..1), hinweis }
export function bild(art, s, t, o = {}) {
  const n = lage(art, s); if (n) return feld(n.z, n.wort, n.art, t); if (art === 'mehr') return feld('mehr', 'MEHR', 'bereit');
  if (!s.da) {
    if (art === 'haupt') return taste('#1a1f1c', zeichen.schleife('#56625b') + text('GLUTKERN', 114, 19, matt) + text('ÖFFNEN', 134, 19, glut));
    if (art === 'heim') return taste(dunkel, zeichen.pfeil(hell) + text('ZURÜCK', 130, 26, hell));
    const aus = { play: ['play', 'PLAY'], undo: ['zurueck', 'UNDO'], loeschen: ['korb', 'LÖSCHEN'], lauter: ['plus', 'LAUTER'], leiser: ['minus', 'LEISER'], seite: ['schleife', 'LOOPER'] }[art];
    return einfach(...aus, false);
  }
  const lauf = s.len > 0 ? s.pos / s.len : 0, rotTon = () => farbe(rot, puls(t, 1000)), gruenTon = () => farbe(gruen, puls(t, 800));
  switch (art) {
    case 'haupt':
      if (!s.audio) return taste(dunkel, zeichen.schleife(matt) + text('KEIN', 114, 21, glut) + text('AUDIO', 135, 21, glut));
      if (s.state === Leer) return taste(dunkel, ring(s.armed ? 1 : 0, farbe(gelb, puls(t, 1000))) + zeichen.punkt(farbe(rot, 1)) + text('REC', 133, 32, hell));
      if (s.state === Aufnahme) return taste(rotTon(), ring(s.len / 90000, '#fff') + text(zeit(s.len), 67, 30, '#fff') + text(s.wait ? 'TAKT …' : o.nach === 'play' ? 'PLAY' : 'DUB', 133, 32, '#fff'));
      if (s.state === Overdub) return taste(gruenTon(), ring(lauf, '#fff') + zeichen.plus('#fff') + text('PLAY', 133, 32, '#fff'));
      if (s.state === Spielt) return taste('#17492a', ring(lauf, '#7dea98') + zeichen.plus(hell) + text('DUB', 133, 32, hell));
      return taste(dunkel, ring(0, '') + zeichen.play('#7dea98') + text('PLAY', 133, 32, hell));
    case 'play':
      if (s.state === Spielt || s.state === Overdub) return taste(dunkel, zeichen.stopp(hell) + text('STOPP', 130, 28, hell));
      return s.state === Leer ? einfach('play', 'PLAY', false) : taste(dunkel, zeichen.play('#7dea98') + text('PLAY', 130, 28, hell));
    case 'undo': return einfach('zurueck', 'UNDO', s.undo);
    case 'loeschen': {
      if (o.halten > 0) return taste(farbe(rot, 0.25 + 0.45 * o.halten), ring(o.halten, '#fff') + text('HALTEN', 130, 26, '#fff') + zeichen.stopp('none'));
      return o.hinweis ? taste(dunkel, zeichen.korb(glut) + text('HALTEN', 130, 26, glut)) : einfach('korb', 'LÖSCHEN', s.state !== Leer);
    }
    case 'lauter': case 'leiser': {
      const k = Math.round(Math.max(0, Math.min(1, (s.level + 40) / 46)) * 104);
      return taste(dunkel, zeichen[art === 'lauter' ? 'plus' : 'minus'](hell) + text(`${s.level > 0 ? '+' : ''}${String(Math.round(s.level)).replace('-', '−')} dB`, 118, 25, hell) + `<rect x="20" y="128" width="104" height="6" rx="3" fill="#111613"/><rect x="20" y="128" width="${Math.max(6, k)}" height="6" rx="3" fill="${glut}"/>`);
    }
    case 'seite': {
      const g = s.state === Aufnahme ? rotTon() : s.state === Overdub ? gruenTon() : s.state === Spielt ? '#17492a' : dunkel;
      return taste(g, zeichen.schleife(hell) + text(s.state === Leer ? 'LOOPER' : s.state === Aufnahme ? zeit(s.len) : zeit(s.state === Gestoppt ? s.len : s.pos), 130, 28, hell));
    }
    default: return taste(dunkel, zeichen.pfeil(hell) + text('ZURÜCK', 130, 26, hell));
  }
}
export function leiste(s, t) {
  const besonders = s.armed || s.wait || s.out || ((s.half || s.rev) && s.state === Spielt);
  const w = (x, y, g, f, z, a = 'start') => `<text x="${x}" y="${y}" text-anchor="${a}" ${schrift} font-size="${g}" fill="${f}">${z}</text>`;
  const wort = !s.da ? 'Glutkern ist aus' : !s.audio ? 'Kein Audio' : !besonders ? ['Looper bereit', 'Aufnahme', 'Loop spielt', 'Overdub', 'Gestoppt'][s.state] : s.armed ? 'Wartet auf Ton' : s.wait ? 'Bis Taktende' : s.out === 1 ? 'Blendet aus' : s.out === 2 ? 'Stoppt am Ende' : s.state === Overdub ? 'Overdub' : ['', '½ Tempo', 'Rückwärts', '½ rückwärts'][(s.half ? 1 : 0) + (s.rev ? 2 : 0)];
  const f = !s.da || !s.audio ? matt : [s.armed ? farbe(gelb, puls(t, 1000)) : matt, farbe(rot, puls(t, 1000)), s.out ? farbe(gelb, puls(t, 1000)) : 'rgb(62,190,88)', farbe(gruen, puls(t, 800)), hell][s.state];
  const a = !s.da || !s.len ? 0 : s.state === Aufnahme ? s.len / 90000 : s.state === Gestoppt ? 0 : s.pos / s.len;
  const rechts = !s.da || s.state === Leer ? '' : s.state === Aufnahme ? zeit(s.len) : s.state === Gestoppt ? zeit(s.len) : `${zeit(s.pos)} / ${zeit(s.len)}`;
  return `<svg xmlns="http://www.w3.org/2000/svg" width="232" height="50" viewBox="0 0 232 50"><rect width="232" height="50" fill="#000"/><circle cx="12" cy="17" r="7" fill="${f}"/>${w(26, 23, 18, hell, wort)}${w(228, 23, 17, hell, rechts, 'end')}<rect x="4" y="35" width="224" height="8" rx="4" fill="#2c3531"/>${a > 0 ? `<rect x="4" y="35" width="${Math.max(8, Math.round(224 * Math.min(1, a)))}" height="8" rx="4" fill="${f}"/>` : ''}</svg>`;
}
