#include "PluginProcessor.h"
#include "Verlauf.h"
#include "FinderKarte.h"
using namespace juce;
using namespace gk;

SoundFinder::SoundFinder(GlutkernProcessor& pr) : p(pr) {}
SoundFinder::~SoundFinder() { ++job; pool_.removeAllJobs(true, 20000); }

bool SoundFinder::pool(int type, int v)
{
    const auto l = info(type).k[type == TTube ? 6 : 0].list(); if (! isPositiveAndBelow(v, l.size())) return false; static const StringArray out { "Bass", "Akustik", "ARE Acoustic", "Flat Acoustic", "Acoustic Sim", "GK-800", "Mk Mini II", "SV Blue", "8x10 Bass", "Flat", "ARE", "Neutral" }; return ! out.contains(l[v]);
}
int SoundFinder::slotOf(int type) const { for (auto& l : base.chain.lane) for (int s : l) if (base.chain.slot[s].type == type && base.v[scene][onOf(s)] > 0.5f && (type != TCab || base.chain.slot[s].file.isEmpty())) return s; return -1; }

// ---- Was sich verschieben laesst. Klangfarbe: der EQ, wenn einer an ist, sonst die Regler des Amps.
void SoundFinder::axes()
{
    axis.clear(); const auto* v = base.v[scene]; std::vector<int> on[NumTypes], all[NumTypes]; for (auto& l : base.chain.lane) for (int s : l) { const int t = base.chain.slot[s].type; all[t].push_back(s); if (v[onOf(s)] > 0.5f) on[t].push_back(s); }
    const auto knobs = [&](int type, int k, float step) { std::vector<std::pair<int, float>> r; for (int s : on[type]) r.push_back({ knobOf(s, k), step }); return r; };
    auto gain = knobs(TTube, 0, 2.2f); for (auto& x : knobs(TNam, 0, 7)) gain.push_back(x); if (gain.empty()) for (int t : { (int) TDrive, (int) TDist, (int) TFuzz }) if (gain.empty() && ! on[t].empty()) gain.push_back({ knobOf(on[t][0], 0), 2.5f }); if (! gain.empty()) axis.push_back({ "Zerre", FreeGain, gain });
    std::vector<std::pair<int, float>> tone[3]; if (! on[TEq].empty()) { const int s = on[TEq].back(); tone[0] = { { knobOf(s, 1), 5.0f } }; tone[1] = { { knobOf(s, 2), 5.0f } }; tone[2] = { { knobOf(s, 4), 5.0f } }; } else for (int i = 0; i < 3; ++i) { tone[i] = knobs(TNam, 1 + i, 5); for (auto& x : knobs(TTube, 1 + i, 2.6f)) tone[i].push_back(x); }
    const char* names[] { "Bass", "Mitten", "Höhen" }; for (int i = 0; i < 3; ++i) if (! tone[i].empty()) axis.push_back({ names[i], FreeTone, tone[i] });
    const auto room = [&](const char* n, int type, int k, float step) { if (all[type].empty()) return; const int s = on[type].empty() ? all[type][0] : on[type][0]; axis.push_back({ n, FreeRoom, { { knobOf(s, k), step } }, s }); }; room("Hall", TReverb, 3, 13); room("Echo", TDelay, 4, 11);
    std::erase_if(axis, [this](auto& x) { return (x.free & free) == 0; });
    suche::Point lo, hi; limits(lo, hi); for (size_t i = axis.size(); i-- > 0;) if (hi[i] - lo[i] < 0.5f) axis.erase(axis.begin() + (long) i);
}
static const Spec& specOf(const Patch& p, int v) { return info(p.chain.slot[v / PerSlot].type).k[size_t(v % PerSlot - 1)]; }
static float standing(const Patch& p, int scene, const SoundFinder::Axis& x, int v) { return x.block >= 0 && p.v[scene][onOf(x.block)] < 0.5f ? 0.0f : specOf(p, v).value(p.v[scene][v]); }
void SoundFinder::limits(suche::Point& lo, suche::Point& hi) const      // so weit, wie wenigstens einer der Regler noch Weg hat
{
    lo = hi = {}; for (size_t i = 0; i < jmin(axis.size(), size_t(suche::Most)); ++i) for (auto [v, step] : axis[i].knob) { const auto& k = specOf(base, v); const float x = standing(base, scene, axis[i], v); lo[i] = jmin(lo[i], jmax(-2.2f, (k.lo - x) / step)); hi[i] = jmax(hi[i], jmin(2.2f, (k.hi - x) / step)); }
}
void SoundFinder::place(const Option& o, Patch& q) const
{
    q = base; auto* v = q.v[scene]; if (const int s = slotOf(TTube); s >= 0 && o.amp >= 0) v[knobOf(s, 6)] = info(TTube).k[6].norm(float(o.amp)); if (const int s = slotOf(TCab); s >= 0 && o.box >= 0) v[knobOf(s, 0)] = info(TCab).k[0].norm(float(o.box));
    for (size_t i = 0; i < axis.size(); ++i) if (std::abs(o.x[i]) > 0.01f) for (auto [k, step] : axis[i].knob) { const auto& c = specOf(base, k); const float r = jlimit(c.lo, c.hi, standing(base, scene, axis[i], k) + step * o.x[i]); v[k] = c.norm(r); if (axis[i].block >= 0) v[onOf(axis[i].block)] = r > 2.5f ? 1.0f : 0.0f; }
}

// ---- Ablauf
int SoundFinder::possible(bool fromZero) const
{
    if (fromZero) return FreeAll; SoundFinder f(p); f.base = p.ownPatch(); f.scene = f.base.scene; f.axes(); int r = 0; for (auto& x : f.axis) r |= x.free; return r | (f.slotOf(TTube) >= 0 || f.slotOf(TCab) >= 0 ? FreeAmp : 0);
}
static Patch blank(double bpm)      // Ausgangspunkt fuer "Von Grund auf": Amp, Box, EQ, dahinter Delay und Hall in Bereitschaft
{
    Patch q; q.bpm = bpm; const auto voice = [](int t, int k, const char* n) { return float(jmax(0, info(t).k[(size_t) k].list().indexOf(n))); };
    q.add(Pre, TGate, true, { -65, 120 }); q.add(Pre, TTube, true, { 5, 5, 5, 5, 5, 5, voice(TTube, 6, "British 800"), 0 }); q.add(Pre, TCab, true, { voice(TCab, 0, "British 800"), 5, 70, 12000, 0 }); q.add(Pre, TEq, true); q.add(Pre, TDelay, false); q.add(Pre, TReverb, false); return q;
}
const std::vector<int>& SoundFinder::voices(Stage s) const { return s == Amp ? amps : boxes; }
std::vector<suche::Point> SoundFinder::spots(Stage s) const
{
    std::vector<suche::Point> r; for (int v : voices(s)) { const auto* q = s == Amp ? suche::ampSpot[jmin(v, int(std::size(suche::ampSpot)) - 1)] : suche::boxSpot[jmin(v, int(std::size(suche::boxSpot)) - 1)]; r.push_back({ q[0], q[1], q[2] }); } return r;
}
bool SoundFinder::stageUsed(Stage s) const { return s == Fine ? ! axis.empty() : s == Amp ? (free & FreeAmp) && slotOf(TTube) >= 0 : s == Box ? (free & FreeAmp) && slotOf(TCab) >= 0 : false; }
bool SoundFinder::stale() const { return active() && ! history::same(p.ownPatch(), own); }

bool SoundFinder::start(bool fromZero, int what)
{
    reset(); own = p.ownPatch(); own.name = p.presetName; scratch = fromZero; free = what; base = fromZero ? blank(p.tempo()) : own; base.name = p.presetName; if (fromZero) base.v[base.scene][SceneLvl] = own.v[own.scene][SceneLvl]; scene = base.scene; axes(); amps.clear(); boxes.clear();
    const auto fill = [&](std::vector<int>& to, int type, int k) { const int s = slotOf(type); if (s < 0) return; const int now = roundToInt(info(type).k[(size_t) k].value(base.v[scene][knobOf(s, k)])); to.push_back(now); for (int i = 0; i < info(type).k[(size_t) k].count(); ++i) if (i != now && pool(type, i)) to.push_back(i); }; fill(amps, TTube, 6); fill(boxes, TCab, 0);
    if (! stageUsed(Amp) && ! stageUsed(Box) && ! stageUsed(Fine)) return false; ++session; at = {}; at.best.amp = amps.empty() ? -1 : amps[0]; at.best.box = boxes.empty() ? -1 : boxes[0]; wish = A; enter(Amp); return true;
}
void SoundFinder::enter(Stage s)
{
    while (s < Done && ! stageUsed(s)) s = Stage(s + 1); at.stage = s; at.round = 0; at.tried.clear(); if (s == Done) { at.a = at.b = at.best; prepare(); return; }
    suche::Point lo, hi; if (s == Fine) { limits(lo, hi); at.guess.begin((int) axis.size(), lo, hi); } else { lo.fill(-3); hi.fill(3); at.guess.begin(3, lo, hi); at.tried.push_back(0); } next();
}
void SoundFinder::next()
{
    at.a = at.b = at.best;
    if (at.stage == Fine) { at.best.x = at.guess.mean; if (at.round >= MostFine || (at.round >= LeastFine && at.guess.open < 0.42f)) { enter(Done); return; } at.guess.pair(at.a.x, at.b.x); }
    else
    {
        const auto& v = voices(at.stage); const int now = int(std::find(v.begin(), v.end(), at.stage == Amp ? at.best.amp : at.best.box) - v.begin()), q = at.round >= (at.stage == Amp ? MostAmp : MostBox) ? -1 : at.guess.rival(spots(at.stage), now, at.tried, 0.25f); if (q < 0) { enter(Stage(at.stage + 1)); return; }
        at.tried.push_back(q); auto& o = at.round % 2 ? at.a : at.b; (at.stage == Amp ? o.amp : o.box) = v[(size_t) q];      // der Favorit liegt abwechselnd links und rechts
    }
    prepare();
}
void SoundFinder::answer(int what)
{
    if (! ready() || at.stage >= Done) return; past.push_back(at); at.round++; const auto place3 = [this](const Option& o) { const auto& v = voices(at.stage); return spots(at.stage)[size_t(std::find(v.begin(), v.end(), at.stage == Amp ? o.amp : o.box) - v.begin())]; };
    if (at.stage == Fine) at.guess.add(at.a.x, at.b.x, what); else { at.guess.add(place3(at.a), place3(at.b), what); if (what != suche::Same) at.best = what == suche::First ? at.a : at.b; }
    if (hearing() != None) wish = A; next();
}
void SoundFinder::take() { if (const auto s = hearing(); s == A || s == B) answer(s == A ? suche::First : suche::Second); }
void SoundFinder::back() { if (past.empty()) return; if (hearing() != None) wish = A; at = past.back(); past.pop_back(); prepare(); }
void SoundFinder::finish() { if (! active() || at.stage == Done) return; past.push_back(at); if (hearing() != None) wish = A; enter(Done); }
void SoundFinder::more()      // vom Ergebnis aus weiter: noch einmal feiner, rund um das Gefundene
{
    if (at.stage != Done || axis.empty()) return; past.push_back(at); if (hearing() != None) wish = A; const auto from = at.best.x; suche::Point lo, hi; limits(lo, hi); at.stage = Fine; at.round = 0; at.guess.begin((int) axis.size(), lo, hi);
    for (size_t i = 0; i < axis.size(); ++i) for (float d : { -0.9f, 0.9f }) { auto x = from; x[i] = jlimit(lo[i], hi[i], x[i] + d); if (x != from) at.guess.votes.push_back({ from, x, suche::First }); } at.guess.think(); next();
}
int SoundFinder::mostLeft() const
{
    int n = 0; if (at.stage <= Amp && stageUsed(Amp)) n += MostAmp - (at.stage == Amp ? at.round : 0); if (at.stage <= Box && stageUsed(Box)) n += MostBox - (at.stage == Box ? at.round : 0); if (at.stage <= Fine && stageUsed(Fine)) n += MostFine - (at.stage == Fine ? at.round : 0); return n;
}

// ---- Beide Seiten gleich laut machen: gemessen wird wie beim Auto-Pegel, abseits vom Audio
void SoundFinder::prepare()
{
    auto q = std::make_unique<Batch>(); q->id = wanted = ++job; q->base = base; place(at.a, q->a); place(at.b, q->b); const bool same = at.a == at.b; uint32 mask = 1u << scene; for (int s = 0; s < NumScenes; ++s) if (base.valid[s]) mask |= 1u << s; q->own = own; q->session = session;
    pool_.addJob([this, b = std::shared_ptr<Batch>(std::move(q)), same, mask, sc = scene]
    {
        const auto stop = [&] { return b->id != job; }; if (stop()) return;
        if (known.session != b->session)      // einmal je Suche: der Ausgangspunkt in allen Szenen und der eigene Sound
        {
            Known k; k.session = b->session; if (! p.measureFor(b->base, mask, stop) || ! p.measureFor(b->own, 1u << b->own.scene, stop)) return; std::copy(b->base.trim, b->base.trim + NumScenes, k.trim); k.ref = b->own.trim[b->own.scene]; known = k;
        }
        std::copy(known.trim, known.trim + NumScenes, b->base.trim); b->base.haveTrims = b->base.even = true; b->ref = known.ref;
        for (auto* x : { &b->a, &b->b }) { std::copy(b->base.trim, b->base.trim + NumScenes, x->trim); x->haveTrims = x->even = true; if (x == &b->b && same) x->trim[sc] = b->a.trim[sc]; else if (! p.measureFor(*x, 1u << sc, stop)) return; }
        const ScopedLock l(lock); made = std::make_unique<Batch>(*b);
    });
}
void SoundFinder::tick()
{
    if (! active()) return; if (side != None && ! p.finding()) side = None;      // ein anderes Preset oder Rueckgaengig hat den eigenen Sound zurueckgeholt
    std::unique_ptr<Batch> b; { const ScopedLock l(lock); b = std::move(made); } if (b && b->id == wanted) { base = b->base; sound[A] = b->a; sound[B] = b->b; loaded = b->id; ref = b->ref; side = None; }
    if (ready() && wish != None) hear(std::exchange(wish, None));
}
void SoundFinder::hear(Side s)
{
    if (! active()) return; if (s == None) { pause(); return; } if (! ready()) { wish = s; return; } if (s == Own) { if (scratch) { pause(); return; } p.hearFound(base, ref); } else p.hearFound(sound[s], ref); side = s;
}
SoundFinder::Side SoundFinder::hearing() const { return p.finding() ? side : None; }
void SoundFinder::pause() { wish = side = None; if (p.finding()) p.stopHearing(); }
void SoundFinder::flip() { hear(hearing() == A ? (at.stage == Done ? Own : B) : A); }
void SoundFinder::reset() { pause(); ++job; wanted = loaded = 0; { const ScopedLock l(lock); made.reset(); } at = {}; past.clear(); }
StringArray SoundFinder::changes() const { return at.stage == Done && ready() ? history::differences(scratch ? base : own, sound[A]) : StringArray(); }
void SoundFinder::adopt() { if (at.stage != Done || ! ready()) return; hear(A); p.keepFound(); side = None; reset(); }
