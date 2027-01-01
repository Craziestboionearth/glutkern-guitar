#include "TonSitzung.h"
#include "PluginProcessor.h"
using namespace juce;
using namespace gk;

ToneMatch::ToneMatch(GlutkernProcessor& pr) : p(pr), buffer(16384) {}
ToneMatch::~ToneMatch() { ++loadId; ++measureId; pool.removeAllJobs(true, 20000); }

static float pick(const Track& t, int channel, int side, int i)     // was von der Aufnahme zaehlt; side: 0 links, 1 rechts
{
    switch (channel) { case ToneMatch::Mid: return 0.5f * (t.raw(0, i) + t.raw(1, i)); case ToneMatch::Side: return 0.5f * (t.raw(0, i) - t.raw(1, i)); case ToneMatch::OnlyLeft: return t.raw(0, i); case ToneMatch::OnlyRight: return t.raw(1, i); default: return t.raw(side, i); }
}

// ---- Audio-Thread
void ToneMatch::mix(float* l, float* r, int n)
{
    auto* t = deck.load(); const float want = t != nullptr && play ? 0.5f : 0.0f;
    if (t != nullptr && (want > 0 || gain > 0))
    {
        const int s = jlimit(0, jmax(0, t->len - 1), ra.load()), e = jlimit(s + 1, jmax(s + 1, t->len), rb.load()), c = rc, fade = jmax(1, int(t->sr * 0.006)); const float step = float(1 / (t->sr * 0.02));
        for (int i = 0; i < n; ++i)
        {
            if (head < s || head >= e) head = s; gain = want > gain ? jmin(want, gain + step) : jmax(want, gain - step); const float g = gain * jmin(1.0f, float(jmin(head - s, e - 1 - head)) / float(fade));
            l[i] += g * pick(*t, c, 0, head); r[i] += g * pick(*t, c, 1, head); ++head;
        }
        where = head / t->sr;
    }
    else gain = 0;
    ++beat;
}

// ---- Aufnahme
void ToneMatch::drop() { play = false; deck = nullptr; if (song) old.push_back({ song, beat.load() }); song.reset(); }
void ToneMatch::load(const File& f)
{
    const double sr = p.getSampleRate() > 0 ? p.getSampleRate() : 48000; keepRegion = f == source && song != nullptr; drop(); ++measureId; running = 0; dueAt = 0; targetOk = empty = false; source = f; rate = sr; now = State::Loading; problem.clear(); const int id = ++loadId;
    pool.addJob([this, f, sr, id] { Loaded q; q.id = id; q.t = Practice::read(f, sr, q.problem, [&] { return id != loadId; }); const ScopedLock l(lock); if (id == loadId) loaded = std::move(q); });
}
void ToneMatch::setRegion(double x, double y)
{
    const double len = length(), least = jmin(MinRegion, len); x = jlimit(0.0, jmax(0.0, len - least), x); y = jlimit(x + least, jmax(x + least, len), y); if (x == a && y == b) return; a = x; b = y; ra = int(a * rate); rb = int(b * rate); targetOk = empty = false; dueAt = Time::getMillisecondCounterHiRes() + 200;
}
void ToneMatch::setChannel(int c) { c = jlimit(0, NumChannels - 1, c); if (c == chan) return; chan = c; rc = c; if (song) { targetOk = empty = false; dueAt = Time::getMillisecondCounterHiRes(); } }
void ToneMatch::preview(bool on) { play = on && song != nullptr; }

bool ToneMatch::analyse(const Track& t, double from, double to, int channel, Tone& out, const std::function<bool()>& stop)
{
    ToneMeter m; m.prepare(t.sr); const int size = m.length(), s = jlimit(0, t.len, int(from * t.sr)), e = jlimit(s, t.len, int(to * t.sr)), room = e - s - size; if (room < 0) return false;
    const int count = jlimit(1, 1500, room / (size / 2) + 1); std::vector<float> l((size_t) size), r((size_t) size); const bool two = channel == Both;     // lange Stellen werden gleichmaessig abgetastet
    for (int k = 0; k < count; ++k) { if (stop()) return false; const int at = s + (count > 1 ? int(double(room) * k / (count - 1)) : 0); for (int i = 0; i < size; ++i) { l[(size_t) i] = pick(t, channel, 0, at + i); if (two) r[(size_t) i] = pick(t, channel, 1, at + i); } m.frame(l.data(), two ? r.data() : nullptr); }
    return m.result(out);
}

// ---- eigener Klang
std::shared_ptr<MatchBlock> ToneMatch::blockOf(int s) const { if (! isPositiveAndBelow(s, NumSlots) || p.chain().slot[s].type != TMatch) return {}; return std::dynamic_pointer_cast<MatchBlock>(p.blockAt(s)); }
String ToneMatch::place() const { return p.presetFile.getFullPathName() + "|" + p.presetName; }
bool ToneMatch::listen(int s)
{
    cancel(); auto q = blockOf(s); if (! q) return false; if (p.valueNow(onOf(s)) < 0.5f) p.setValue(onOf(s), 1);
    slot = s; home = place(); secs = 0; still = 0; liveOk = false; meter.prepare(q->sr); q->got = q->put.load(); q->listen = true; tapped = q; return true;
}
void ToneMatch::cancel() { if (tapped) tapped->listen = false; tapped.reset(); slot = -1; }
void ToneMatch::finish()
{
    const int s = slot; Tone t; const bool ok = s >= 0 && enough() && meter.result(t); cancel(); if (! ok) return; own = t; ownSlot = s; if (haveTarget() || stored(s).valid) apply(s);
}
const ToneProfile& ToneMatch::stored(int s) const
{
    static const ToneProfile none; if (! isPositiveAndBelow(s, NumSlots) || p.chain().slot[s].type != TMatch) return none; const auto f = p.blockFile(s); if (f == File()) return none;
    if (const auto t = f.getLastModificationTime(); f != cachedFile || t != cachedTime) { cachedFile = f; cachedTime = t; cached = ToneProfile::load(f); } return cached;
}
ToneMatch::View ToneMatch::view(int s) const
{
    View v; const auto& q = stored(s); if (targetOk) { v.target = true; v.t = target; } else if (q.valid && ! song) { v.target = true; v.t = q.target; }
    if (slot == s && slot >= 0) { v.own = liveOk; v.o = liveOwn; } else if (ownFor(s)) { v.own = true; v.o = own; } else if (q.valid) { v.own = true; v.o = q.own; } return v;
}
bool ToneMatch::canApply(int s) const { if (slot >= 0) return false; const auto v = view(s); if (! v.target || ! v.own) return false; const auto& q = stored(s); const auto same = [](const Tone& x, const Tone& y) { for (size_t i = 0; i < x.size(); ++i) if (std::abs(x[i] - y[i]) > 0.02f) return false; return true; }; return ! q.valid || ! same(q.target, v.t) || ! same(q.own, v.o); }
File ToneMatch::apply(int s)
{
    if (! canApply(s)) return {}; const auto v = view(s); ToneProfile q; q.target = v.t; q.own = v.o; q.valid = true; q.source = targetOk ? source.getFileNameWithoutExtension() : stored(s).source;
    // Jede Messung bekommt eine eigene Datei: andere Presets koennten das alte Profil noch benutzen, und Rueckgaengig holt es zurueck.
    auto name = File::createLegalFileName(q.source.trim()); if (name.isEmpty()) name = T("Klangprofil"); library::tones().createDirectory(); const auto f = library::tones().getChildFile(name + ToneProfile::extension).getNonexistentSibling(); if (! q.save(f)) { problem = T("Klangprofil lässt sich nicht sichern"); return {}; }
    ownSlot = -1; p.setFile(s, f); return f;
}
int ToneMatch::misplaced(int s) const
{
    const auto& c = p.chain(); const int l = c.laneOf(s); if (l < 0) return -1; bool after = false; const auto shapes = [&](int x) { const int k = info(c.slot[x].type).cat; return (k == CatAmp || k == CatCab || k == CatDrive) && p.valueNow(onOf(x)) > 0.5f; };
    for (int x : c.lane[l]) { if (after && shapes(x)) return x; after = after || x == s; } if (l == Post) return -1;
    for (int k = l == Pre ? (int) LaneA : (int) Post; k < NumLanes; ++k) for (int x : c.lane[k]) if (shapes(x)) return x; return -1;
}

void ToneMatch::tick()
{
    ++ticks; std::erase_if(old, [this](auto& o) { return beat.load() - o.at >= 2; });
    if (Loaded q; [&] { const ScopedLock l(lock); if (loaded.id == 0) return false; q = std::exchange(loaded, {}); return true; }()) if (q.id == loadId)
    {
        if (! q.t) { now = State::Failed; problem = q.problem; }
        else { song = q.t; now = State::Ready; const double x = keepRegion ? a : 0, y = keepRegion ? b : song->seconds(); a = b = -1; head = 0; setRegion(x, y); dueAt = 1; deck = song.get(); }
    }
    if (now == State::Ready && p.getSampleRate() > 0 && p.getSampleRate() != rate) load(source);     // Geraet laeuft jetzt mit anderer Abtastrate
    if (dueAt > 0 && Time::getMillisecondCounterHiRes() >= dueAt && song)
    {
        dueAt = 0; const int id = ++measureId; running = id; pool.addJob([this, id, t = song, x = a, y = b, c = chan] { Measured m; m.id = id; m.ok = analyse(*t, x, y, c, m.t, [&] { return id != measureId; }); const ScopedLock l(lock); if (id == measureId) measured = m; });
    }
    if (Measured m; [&] { const ScopedLock l(lock); if (measured.id == 0) return false; m = std::exchange(measured, {}); return true; }()) if (m.id == measureId && dueAt == 0) { running = 0; targetOk = m.ok; empty = ! m.ok; target = m.t; }

    if (ownSlot >= 0 && (p.chain().slot[ownSlot].type != TMatch || (slot < 0 && home != place()))) ownSlot = -1;
    if (slot < 0) return; if (p.chain().slot[slot].type != TMatch || home != place()) { cancel(); return; }
    if (auto q = blockOf(slot); q && q != tapped) { tapped->listen = false; if (q->sr != meter.rate()) meter.prepare(q->sr); q->got = q->put.load(); q->listen = true; tapped = q; }     // Kette wurde umgebaut: am neuen Baustein weiterhoeren
    for (int n; (n = tapped->drain(buffer.data(), (int) buffer.size())) > 0;) meter.push(buffer.data(), n);
    if (ticks % 12 == 0) { const double s = meter.played(); still = s > secs + 1e-6 ? 0 : still + 12; secs = s; liveOk = meter.result(liveOwn); if (secs >= Wanted) finish(); }
}
