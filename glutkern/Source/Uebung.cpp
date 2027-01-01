#include "Uebung.h"
#include "PluginProcessor.h"
using namespace juce;
using namespace gk;
namespace
{
const char* ids[Practice::NumParams] { "klick_pegel", "takt", "teilung", "klick_klang", "steigern", "steigern_um", "steigern_takte", "steigern_bis", "einzaehlen", "groove", "set", "becken", "drum_pegel", "fills", "drum_start", "pegel", "tempo", "halbtoene", "schleife" };
const Metronome::Meter meters[] { { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 }, { 6, 8 }, { 7, 8 } };
File store() { return library::root().getChildFile("uebung.xml"); }
}

Practice::Practice()
{
    // Freie Parameter ohne Host: so arbeiten die vorhandenen Regler der Oberflaeche damit, und kein Projekt aendert sich.
    const auto num = [this](int i, float lo, float hi, float def, std::function<String(float)> show, float step = 1) { p[i] = std::make_unique<AudioParameterFloat>(ParameterID(ids[i], 1), ids[i], NormalisableRange<float>(lo, hi, step), def, AudioParameterFloatAttributes().withStringFromValueFunction([show](float v, int) { return show(v); })); };
    const auto pick = [this](int i, StringArray c, int def) { p[i] = std::make_unique<AudioParameterChoice>(ParameterID(ids[i], 1), ids[i], c, def); }; const auto sw = [this](int i) { p[i] = std::make_unique<AudioParameterBool>(ParameterID(ids[i], 1), ids[i], false); };
    const auto dB = [](float v) { return String(v, 1) + " dB"; }; const auto U = [](const char* s) { return String(CharPointer_UTF8(s)); };
    num(MLevel, -40, 6, -9, dB, 0.5f); pick(MMeter, { "2/4", "3/4", "4/4", "5/4", "6/8", "7/8" }, 2); pick(MDivide, { "Viertel", "Achtel", "Triolen", "Sechzehntel" }, 0); pick(MSound, { "Klick", "Holz", "Piep", "Hi-Hat" }, 0); sw(MTrain);
    num(MStep, 1, 20, 5, [](float v) { return "+" + String(roundToInt(v)) + " BPM"; }); num(MBars, 1, 32, 4, [](float v) { return roundToInt(v) == 1 ? T("1 Takt") : String(roundToInt(v)) + " " + T("Takte"); }); num(MTarget, 40, 240, 160, [](float v) { return String(roundToInt(v)) + " BPM"; });
    pick(CountIn, { U("Aus"), "1 Takt", "2 Takte" }, 0); num(TLevel, -40, 6, -6, dB, 0.5f); num(TSpeed, 50, 120, 100, [](float v) { return String(roundToInt(v)) + " %"; }); num(TShift, -12, 12, 0, [](float v) { const int k = roundToInt(v); return (k > 0 ? "+" : "") + String(k) + " " + T("HT"); }); sw(TLoop);
    { StringArray g; for (auto& x : grooves) g.add(x.name); pick(DGroove, g, 0); } pick(DKit, { "Rock", "Club", "Elektro" }, 0); pick(DCymbal, { "Nach Groove", "Hi-Hat offen", "Ride" }, 0); num(DLevel, -40, 6, -6, dB, 0.5f); pick(DFill, { "Ohne", "Alle 4 Takte", "Alle 8 Takte", "Alle 16 Takte" }, 2); pick(DStart, { "Sofort", "Mit dem Loop" }, 0);
    click.follower = &drums; click.accent[0] = Metronome::Strong; restore(); saved = text(); grooveSeen = roundToInt(value(DGroove)); meterSeen = roundToInt(value(MMeter));
}
Practice::~Practice() { ++job; pool.removeAllJobs(true, 20000); save(); }

// ---- Speichern
Practice::Entry* Practice::entry(const File& f) { for (auto& e : list) if (e.path == f.getFullPathName()) return &e; return nullptr; }
void Practice::keep() { if (auto* e = current == File() ? nullptr : entry(current)) { for (int i = TLevel; i < NumParams; ++i) e->v[i] = value(i); e->a = a; e->b = b; } }
void Practice::apply(const Entry& e) { for (int i = TLevel; i < NumParams; ++i) set(i, e.v[i]); a = e.a; b = e.b; }
String Practice::text() const
{
    XmlElement x("Uebung"); for (int i = 0; i < TLevel; ++i) x.setAttribute(ids[i], value(i)); String s; for (auto& v : click.accent) s << int(v); x.setAttribute("betonung", s);
    for (auto& e : list) { auto* q = x.createNewChildElement("Track"); q->setAttribute("datei", e.path); const bool on = File(e.path) == current; for (int i = TLevel; i < NumParams; ++i) q->setAttribute(ids[i], on ? value(i) : e.v[i]); q->setAttribute("a", on ? a : e.a); q->setAttribute("b", on ? b : e.b); } return x.toString();
}
void Practice::save() { const auto t = text(); if (t == saved) return; library::root().createDirectory(); if (store().replaceWithText(t)) saved = t; }
void Practice::restore()
{
    const auto x = parseXML(store()); if (! x) return; for (int i = 0; i < TLevel; ++i) if (x->hasAttribute(ids[i])) set(i, float(x->getDoubleAttribute(ids[i]))); const auto s = x->getStringAttribute("betonung"); for (int i = 0; i < jmin(s.length(), (int) Metronome::MaxBeats); ++i) click.accent[i] = jlimit(0, 2, int(s[i] - '0'));
    for (auto* q : x->getChildWithTagNameIterator("Track")) { Entry e; e.path = q->getStringAttribute("datei"); if (! File::isAbsolutePath(e.path) || (int) list.size() >= MaxRecent) continue; for (int i = TLevel; i < NumParams; ++i) e.v[i] = float(q->getDoubleAttribute(ids[i], value(i))); e.a = jmax(0.0, q->getDoubleAttribute("a")); e.b = jmax(0.0, q->getDoubleAttribute("b")); list.push_back(e); }
}
void Practice::reread() { list.clear(); restore(); if (current != File() && entry(current) == nullptr) { Entry e; e.path = current.getFullPathName(); list.insert(list.begin(), e); keep(); } saved = text(); }      // uebung.xml kam aus einer Sicherung. Ein geladener Track bleibt geladen
Array<File> Practice::recent() const { Array<File> r; for (auto& e : list) r.add(File(e.path)); return r; }
void Practice::forgetRecent() { keep(); std::erase_if(list, [this](auto& e) { return File(e.path) != current; }); }

// ---- Laden
std::shared_ptr<Track> Practice::read(const File& f, double rate, String& why, const std::function<bool()>& stop)
{
    const auto fail = [&](const char* s) { why = T(s) + " " + f.getFileName(); return std::shared_ptr<Track>(); }; if (! f.existsAsFile()) return fail("Datei nicht gefunden:");
    AudioFormatManager m; m.registerBasicFormats(); std::unique_ptr<AudioFormatReader> in(m.createReaderFor(f)); if (! in || in->lengthInSamples <= 0 || in->sampleRate < 1000 || in->numChannels < 1) return fail("Datei nicht lesbar:"); if (double(in->lengthInSamples) / in->sampleRate > MaxMinutes * 60.0 + 1) return fail("Länger als 30 Minuten:");
    auto t = std::make_shared<Track>(); t->file = f; t->sr = rate; const double step = in->sampleRate / rate; const int64 total = in->lengthInSamples; t->len = int(std::ceil(double(total) / step)); for (auto& c : t->pcm) c.resize((size_t) t->len);
    // Abtastrate umrechnen: gefensterter Sinc, beim Heruntersetzen mit passendem Tiefpass. Stueckweise, damit lange Dateien wenig Speicher brauchen.
    const bool same = std::abs(step - 1) < 1.0e-9; const double cut = jmin(1.0, 1.0 / step) * (same ? 1.0 : 0.97); const int half = same ? 0 : int(std::ceil(24 / cut)), Res = 512; std::vector<float> k; if (! same) { k.resize(size_t((half + 1) * Res + 2)); for (size_t i = 0; i < k.size(); ++i) { const double x = double(i) / Res, y = MathConstants<double>::pi * x * cut, z = x / half; k[i] = z >= 1 ? 0.0f : float(cut * (y < 1e-9 ? 1 : std::sin(y) / y) * (0.42 + 0.5 * std::cos(MathConstants<double>::pi * z) + 0.08 * std::cos(MathConstants<double>::twoPi * z))); } }
    const int Block = 65536; AudioBuffer<float> b(2, int(Block * step) + 2 * half + 16); float top = 0;
    for (int o = 0; o < t->len; o += Block)
    {
        if (stop()) return {}; const int n = jmin(Block, t->len - o); const int64 first = int64(std::floor(o * step)) - half; const int need = jmin(b.getNumSamples(), int(std::ceil(n * step)) + 2 * half + 4); b.clear(); if (! in->read(&b, 0, need, first, true, true)) return fail("Datei nicht lesbar:"); if (in->numChannels == 1) b.copyFrom(1, 0, b, 0, 0, need);
        for (int c = 0; c < 2; ++c)
        {
            const float* s = b.getReadPointer(c); auto* d = t->pcm[c].data() + o; for (int i = 0; i < n; ++i) { float y; if (same) y = s[i]; else { const double x = (o + i) * step - double(first); const int j = int(x); double v = 0; for (int q = jmax(0, j - half + 1); q <= jmin(need - 1, j + half); ++q) { const float e = float(std::abs(x - q)) * Res; const int w = int(e); v += s[q] * (k[(size_t) w] + (e - float(w)) * (k[size_t(w + 1)] - k[(size_t) w])); } y = float(v); } if (! std::isfinite(y)) y = 0; top = jmax(top, std::abs(y)); d[i] = int16(jlimit(-32768, 32767, roundToInt(y * 32768.0f))); }
        }
    }
    t->peak.assign(Track::Bars, 0); for (int i = 0; i < t->len; ++i) { auto& q = t->peak[size_t(int64(i) * Track::Bars / t->len)]; q = jmax(q, jmax(std::abs(t->raw(0, i)), std::abs(t->raw(1, i)))); } for (auto& q : t->peak) q /= jmax(0.02f, top);
    // Anschlaege: sprunghafter Anstieg der hoehenbetonten Energie gegenueber den letzten 40 ms
    const int h = jmax(32, int(rate * 0.004)); std::vector<float> e; for (int i = 1; i + h <= t->len; i += h) { double v = 0; for (int j = i; j < i + h; ++j) for (int c = 0; c < 2; ++c) { const float x = t->raw(c, j) - t->raw(c, j - 1); v += x * x; } e.push_back(float(10 * std::log10(v / h + 1.0e-9))); }
    const int gap = int(rate * 0.055); for (int i = 1; i < (int) e.size(); ++i) { if (stop()) return {}; float before = -90; for (int j = jmax(0, i - 10); j < i; ++j) before = jmax(before, e[(size_t) j]); if (e[(size_t) i] < before + 6 || e[(size_t) i] < -62) continue; int at = 1 + i * h; float best = 0; for (int j = at; j < jmin(t->len, at + h); ++j) best = jmax(best, std::abs(t->raw(0, j) - t->raw(0, j - 1)) + std::abs(t->raw(1, j) - t->raw(1, j - 1))); for (int j = at; j < jmin(t->len, at + h); ++j) if (std::abs(t->raw(0, j) - t->raw(0, j - 1)) + std::abs(t->raw(1, j) - t->raw(1, j - 1)) > best * 0.3f) { at = j; break; } if (t->hits.empty() || at - t->hits.back() > gap) t->hits.push_back(at); }
    return t;
}
void Practice::request()
{
    const int id = ++job; now = State::Loading; problem.clear(); if (sr <= 0) return;       // ohne laufendes Audio wird geladen, sobald die Abtastrate feststeht
    pool.addJob([this, id, f = current, rate = sr.load()] { if (id != job) return; Result r; r.id = id; r.t = read(f, rate, r.problem, [this, id] { return id != job; }); const ScopedLock sl(resultLock); if (id == job) result = std::move(r); });
}
void Practice::open(const File& f)
{
    none = waiting = false; keep(); wanted = false; a = b = 0; for (int i = TLevel; i < NumParams; ++i) p[i]->setValue(p[i]->getDefaultValue()); Entry e; if (auto* old = entry(f)) { e = *old; apply(e); } else { e.path = f.getFullPathName(); for (int i = TLevel; i < NumParams; ++i) e.v[i] = value(i); }
    std::erase_if(list, [&](auto& x) { return x.path == e.path; }); list.insert(list.begin(), e); if (list.size() > MaxRecent) list.resize(MaxRecent); current = f; shownTrack = nullptr; nextTrack = nullptr; swap = true; where = 0; resume = 0; jump = -1; request();
}
void Practice::close() { waiting = false; keep(); ++job; wanted = false; current = File(); now = State::Empty; problem.clear(); a = b = 0; shownTrack = nullptr; nextTrack = nullptr; swap = true; where = 0; }
void Practice::withoutTrack() { close(); none = true; }
void Practice::load(const File& f, const std::array<float, 4>& v, double from, double to)
{
    static_assert(NumParams - TLevel == 4); if (f == File()) { withoutTrack(); return; } waiting = wanted = false; if (f != current || now == State::Failed) open(f);
    for (int i = TLevel; i < NumParams; ++i) set(i, v[size_t(i - TLevel)]); a = jmax(0.0, from); b = jmax(0.0, to); if (now == State::Ready) fitLoop(); const double s = value(TLoop) > 0.5f ? a : 0; where = s; if (now == State::Ready) jump = s; else resume = s;
}
void Practice::fitLoop() { if (b > length()) b = 0; if (a > length() - MinLoop) a = 0; if (b > 0 && b - a < MinLoop) b = 0; pushLoop(); }
void Practice::begin(bool withDrums)
{
    recall(); if (current == File() && ! withDrums) return; if (now == State::Failed) request(); if (now == State::Loading) { wanted = beatOn = false; waiting = true; waitingDrums = withDrums; return; } launch(withDrums);
}
void Practice::launch(bool withDrums)
{
    waiting = false; const bool track = current != File(); if (withDrums) readyDrums(); drums.fillWanted = false; ++both; if (track) { const double s = value(TLoop) > 0.5f ? a : 0; jump = s; where = s; resume = 0; wanted = true; } beatOn = withDrums; fromTop = true; ++both;
}
void Practice::prepare(double rate)
{
    prepared = false; click.prepare(rate); drums.prepare(rate); kitRate = 0; kitSeen = -1; drumWas = loopWas = false; drumsLead = false; loopShown = 0; for (auto& d : deck) d.prepare(rate); blendLen = int(rate * 0.012); level.reset(rate, 0.02); level.setCurrentAndTargetValue(Decibels::decibelsToGain(value(TLevel))); gate.reset(rate, 0.003); gate.setCurrentAndTargetValue(0); blend = 0; rolling = wantedWas = metroWas = false; pendingJump = -1;
    if (rate != sr) { sr = rate; cur = nullptr; usedTrack = nullptr; } else if (cur) jump = where.load(); prepared = true;      // neu geladen wird in tick()
}
void Practice::tick()
{
    // Groove und Taktart gehoeren zusammen: wer das eine waehlt, bekommt das passende andere dazu.
    if (const int g = roundToInt(value(DGroove)), m = roundToInt(value(MMeter)); g != grooveSeen || (beatOn && m != meterSeen)) { const auto same = [&](int i) { return meters[m].beats == grooves[i].meter.beats && meters[m].unit == grooves[i].meter.unit; }; if (g == grooveSeen && ! same(g)) set(DGroove, float(fitting(g, meters[m]))); else if (g != grooveSeen && ! same(g) && beatOn) for (int i = 0; i < (int) std::size(meters); ++i) if (meters[i].beats == grooves[g].meter.beats && meters[i].unit == grooves[g].meter.unit) set(MMeter, float(i)); }
    grooveSeen = roundToInt(value(DGroove)); meterSeen = roundToInt(value(MMeter)); if (beatOn) loadKit();
    if (const double rate = sr; rate != rateSeen) { rateSeen = rate; if (current != File()) { resume = where; shownTrack = nullptr; nextTrack = nullptr; swap = true; request(); } }
    Result r; { const ScopedLock sl(resultLock); std::swap(r, result); }
    if (r.id != 0 && r.id == job) { if (r.t) { shownTrack = r.t; alive.push_back(r.t); now = State::Ready; fitLoop(); if (resume > 0) jump = std::exchange(resume, 0.0); nextTrack = r.t.get(); swap = true; if (waiting) launch(waitingDrums); } else { now = State::Failed; problem = r.problem; wanted = waiting = false; } }
    if (! swap) std::erase_if(alive, [this](auto& t) { return t != shownTrack && t.get() != usedTrack && t.get() != nextTrack; });
    if (++ticks % 100 == 0) save();
}

// ---- Bedienung
void Practice::setMetronome(bool on) { metro = on; }
void Practice::setDrums(bool on)
{
    if (on) readyDrums(); drums.fillWanted = false; beatOn = on;
}
void Practice::keepMeter() { grooveSeen = roundToInt(value(DGroove)); meterSeen = roundToInt(value(MMeter)); }
void Practice::readyDrums()
{
    const auto& w = grooves[roundToInt(value(DGroove))].meter; for (int i = 0; i < (int) std::size(meters); ++i) if (meters[i].beats == w.beats && meters[i].unit == w.unit) set(MMeter, float(i)); grooveSeen = roundToInt(value(DGroove)); meterSeen = roundToInt(value(MMeter)); loadKit();
}
void Practice::nextGroove(int by) { set(DGroove, float((roundToInt(value(DGroove)) + by + NumGrooves) % NumGrooves)); }
void Practice::loadKit()
{
    const int k = roundToInt(value(DKit)); const double rate = sr; if (rate <= 0 || (k == kitSeen && rate == kitRate)) return; if (rate != kitRate) kits.clear(); std::shared_ptr<const DrumKit> now2; for (auto& x : kits) if (x->number == k) now2 = x;
    if (! now2 && (now2 = DrumKit::load(k, rate))) kits.push_back(now2); drums.kit = now2.get(); kitSeen = k; kitRate = rate;
}
void Practice::recall() { if (! none && current == File() && ! list.empty()) open(File(list.front().path)); }
void Practice::play() { if (waiting) return; recall(); if (current == File()) return; if (now == State::Failed) request(); wanted = true; }
void Practice::pause() { waiting = wanted = false; }
void Practice::toggle() { if (playing()) pause(); else play(); }
void Practice::restart() { seek(value(TLoop) > 0.5f ? a : 0); play(); }
void Practice::seek(double s) { s = jlimit(0.0, jmax(0.0, length()), s); jump = s; where = s; resume = s; }
void Practice::setLoop(double from, double to)
{
    const double len = length(); if (len < MinLoop) return; from = jlimit(0.0, len, from); to = jlimit(0.0, len, to); if (to < from) std::swap(from, to); if (to - from < MinLoop) { to = jmin(len, from + MinLoop); from = to - MinLoop; } a = from; b = to >= len - 0.001 ? 0 : to; pushLoop();
}
void Practice::pushLoop() { const auto* t = shownTrack.get(); if (! t) return; ++loopTurn; loopA2 = roundToInt(a * t->sr); loopB2 = b > 0 ? jmin(t->len, roundToInt(b * t->sr)) : t->len; ++loopTurn; }   // ungerade: wird gerade geaendert

// ---- Audio-Thread
double Practice::cueAt(int n) const
{
    if (! prepared || ! wanted || cur == nullptr) return -1; const double at = where; if (! rolling || jump >= 0) return at; double x = at + 0.5 * n / sr * value(TSpeed) * 0.01;      // beim Einzaehlen steht der Track noch
    if (loop.on && at < loop.b / sr) x = jmin(x, loop.b / sr - 1.0e-6); return x;      // am Ende der Schleife geht es vorn weiter, nicht dahinter
}
void Practice::latch()      // liest beide Schalter zusammen, damit Track und Drums nie einen Block auseinanderliegen
{
    const int t = both; if (t & 1) return; const bool d = beatOn, w = wanted, top = fromTop; if (both != t) return; beatNow = d; wantNow = w; if (top) { fromTop = false; drumWas = metroWas = wantedWas = rolling = false; countRunning = false; }
}
// Laeuft ein Loop, fuehrt er: Stelle und Tempo kommen aus ihm, auch wenn er ohne Metronom aufgenommen wurde.
void Practice::tempoFromLoop(const LoopClock& c, int n, double bpm, Metronome::Set& s, Metronome::Host& h)
{
    const auto& m = s.meter; const double barSecs = 60 / bpm * Metronome::unitBeats(m) * m.beats; if (! loopWas || c.len != loopLen) { loopTurns = 0; loopAt = 0; } if (c.len != loopLen) { loopLen = c.len; loopFixed = 0; loopCount = barsOf(c.len / sr, drumsLead ? loopBar() / sr : barSecs); }
    const int bars = loopFixed > 0 ? loopFixed.load() : loopCount, speed = c.half ? 2 : 1; const double total = double(c.len) * speed, beatsAll = double(bars) * speed * m.beats;       // halbes Tempo: der Loop dauert doppelt so viele Takte
    double at = (c.reverse ? c.len - 1 - c.pos : c.pos) * double(speed) - n; bool before = false; if (at < 0) { at += total; before = true; } if (at < loopAt - total / 2) ++loopTurns; loopAt = at; const double beat = at / total * beatsAll;
    h.on = true; h.meter = m; h.beatInBar = std::fmod(beat, double(m.beats)); if (before && ! loopWas) loopTurns = -1; h.bar = loopTurns * bars * speed + int(beat / m.beats); h.barKnown = true; s.bpm = beatsAll * Metronome::unitBeats(m) * 60 * sr / total; loopShown = bars; loopBpm = s.bpm;
}
void Practice::process(float* l, float* r, int n, double bpm, bool follow, AudioPlayHead* head, const LoopClock& lc)
{
    latch(); ticking = false; const bool with = value(DStart) > 0.5f, beating = beatNow && (! with || lc.live);
    if (! prepared) return; if (swap.exchange(false)) { cur = nextTrack; if (cur && cur->sr != sr) cur = nullptr; usedTrack = cur; blend = 0; rolling = wantedWas = countRunning = false; gate.setCurrentAndTargetValue(0); if (cur) deck[act].start(0, false); }
    if (! beating && ! drumWas && ! drums.ringing() && ! metro && ! metroWas && ! rolling && ! wantedWas && ! (wantNow && cur) && ! click.ringing() && gate.getCurrentValue() <= 0) { if (cur) if (const double j = jump.exchange(-1); j >= 0) { deck[act].start(jlimit(0.0, double(cur->len - 1), j * sr), false); blend = 0; } drumsLead = loopWas = false; loopShown = 0; return; }      // unbenutzt: der Ausgang bleibt Bit fuer Bit, wie er ist
    if (const int t0 = loopTurn; (t0 & 1) == 0) { const int x = loopA2, y = loopB2; if (loopTurn == t0) { loop.a = x; loop.b = y; } } loop.on = value(TLoop) > 0.5f && cur && loop.length() > 8;

    Metronome::Set s; s.meter = meters[jlimit(0, 5, roundToInt(value(MMeter)))]; s.perQuarter = 1 + roundToInt(value(MDivide)); s.sound = roundToInt(value(MSound)); s.gain = Decibels::decibelsToGain(value(MLevel)); s.bpm = bpm; s.train = value(MTrain) > 0.5f; s.step = value(MStep); s.bars = roundToInt(value(MBars)); s.target = value(MTarget);
    Metronome::Host h; if (follow && head) if (const auto pos = head->getPosition()) if (pos->getIsPlaying()) if (const auto ppq = pos->getPpqPosition())
    {
        h.on = true; h.meter = s.meter; if (const auto ts = pos->getTimeSignature()) if (ts->numerator > 0 && ts->numerator <= Metronome::MaxBeats && ts->denominator > 0) h.meter = { ts->numerator, ts->denominator };
        const double unit = Metronome::unitBeats(h.meter), bar = unit * h.meter.beats; double in = *ppq; if (const auto st = pos->getPpqPositionOfLastBarStart()) in -= *st; in = std::fmod(in, bar); if (in < 0) in += bar; h.beatInBar = in / unit; h.bar = int(std::floor((*ppq - in) / bar + 0.5)); h.barKnown = true;
    }
    const bool led = beating && lc.live && ! h.on && lc.len > 0; if (led) tempoFromLoop(lc, n, bpm, s, h); else loopShown = 0; loopWas = led; bpm = s.bpm; s.hold = beating && lc.recording && ! h.on;
    drums.on = beating; drums.set = { roundToInt(value(DGroove)), roundToInt(value(DCymbal)), roundToInt(value(DFill)) == 0 ? 0 : 2 << roundToInt(value(DFill)), Decibels::decibelsToGain(value(DLevel)) }; drums.played = h.on ? h.meter : s.meter;
    const double perSample = bpm / 60 / sr / Metronome::unitBeats(h.meter); const auto soft = [](float x) { const float q = std::abs(x); return q <= 0.89f ? x : std::copysign(0.89f + 0.11f * std::tanh((q - 0.89f) / 0.11f), x); };   // dieselbe Kurve wie am Ausgang der Gitarre
    for (int i = 0; i < n; i += Chunk)
    {
        const int k = jmin(Chunk, n - i); for (auto& c : mix) std::fill(c, c + k, 0.0f); part(mix[0], mix[1], k, s, h); clock += k; h.beatInBar += k * perSample;
        for (int j = 0; j < k; ++j) { if (mix[0][j] != 0) l[i + j] = soft(l[i + j] + mix[0][j]); if (mix[1][j] != 0) r[i + j] = soft(r[i + j] + mix[1][j]); }
    }
    drumsLead = beating && ! led && ! countRunning; ticking = metroWas || drumWas || countRunning; unitNow = (h.on ? h.meter : s.meter).unit;
}
void Practice::part(float* l, float* r, int n, Metronome::Set& s, const Metronome::Host& h)
{
    const bool m = metro, w = wantNow && cur != nullptr; const int countBars = roundToInt(value(CountIn));
    if (w && ! wantedWas) { level.setCurrentAndTargetValue(Decibels::decibelsToGain(value(TLevel))); if (countBars > 0) { countRunning = true; click.start(h.on ? -countBars - 1 : -countBars); } else rolling = true; }     // in der DAW erst auf den naechsten Taktanfang warten
    if (! w) countRunning = rolling = false; if (((m && ! metroWas && ! drumWas) || (drums.on && ! drumWas && ! m)) && ! countRunning) click.start(0); wantedWas = w; metroWas = m; drumWas = drums.on; s.click = m || countRunning; drums.clock = clock; drums.counted = h.on && h.barKnown && ! countRunning; drums.total = double(h.bar) * h.meter.beats + h.beatInBar; drums.align(click.totalBeats()); s.quietBelow = m || ! countRunning ? -99 : -countBars; int from = rolling ? 0 : n; click.clock = clock;
    if (m || countRunning || drums.on) click.process(l, r, n, s, h, [&](int at, int bar) { if (countRunning && bar >= 0) { countRunning = false; rolling = true; s.click = m; from = at; if (probeStart) probeStart(clock + at); } return m || countRunning || drums.on; });
    else if (click.ringing()) click.ring(l, r, n);
    drums.render(l, r, n);
    if (rolling ? from < n : gate.getCurrentValue() > 0) render(l, r, rolling ? from : 0, rolling ? n - from : n);
}
void Practice::render(float* l, float* r, int from, int n)
{
    if (! cur) return; const double speed = value(TSpeed) * 0.01, ratio = std::exp2(double(value(TShift)) / 12); const bool stretch = std::abs(speed - 1) > 1.0e-4 || std::abs(ratio - 1) > 1.0e-6; gate.setTargetValue(rolling ? 1.0f : 0.0f); level.setTargetValue(Decibels::decibelsToGain(value(TLevel)));
    if (const double j = jump.exchange(-1); j >= 0) pendingJump = jlimit(0.0, double(cur->len - 1), j * sr);
    for (int i = from; i < from + n; ++i)
    {
        if (blend == 0)
        {
            double to = pendingJump; const double at = deck[act].position(); if (to < 0 && loop.on && at >= loop.b) to = loop.a; if (to < 0 && deck[act].stretching() != stretch) to = at;
            if (to >= 0) { pendingJump = -1; const bool heard = gate.getCurrentValue() > 0; oldLoop = lastLoop; if (heard) { act = 1 - act; blend = blendLen; } deck[act].start(to, stretch); }
        }
        float x = 0, y = 0; deck[act].next(*cur, loop, speed, ratio, x, y);
        if (blend > 0) { float u, v; deck[1 - act].next(*cur, oldLoop, speed, ratio, u, v); const float g = float(blend) / float(blendLen); x += (u - x) * g; y += (v - y) * g; --blend; }
        const float g = gate.getNextValue() * level.getNextValue(); l[i] += x * g; r[i] += y * g;
        if (deck[act].position() >= cur->len && ! loop.on && pendingJump < 0) { wanted = wantNow = false; wantedWas = rolling = false; deck[act].start(0, stretch); gate.setCurrentAndTargetValue(0); blend = 0; break; }
        if (! rolling && ! gate.isSmoothing()) break;
    }
    lastLoop = loop; if (jump < 0) where = (pendingJump >= 0 ? pendingJump : deck[act].position()) / sr;      // ein Sprung kann auf das Ende einer Blende warten: dann gilt schon sein Ziel
}
