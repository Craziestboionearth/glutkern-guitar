// Fuehrt die Kette aus. Beim Presetwechsel klingen Hall und Delay des alten Sounds weiter.
#pragma once
#include <map>
#include <mutex>
#include "TiefsaiteNetz.h"
#include "Patch.h"
#include "Looper.h"
#include "Gitarre.h"
#include "Brummen.h"
#include "Boost.h"

namespace gk
{
// Zweiter Ausgang fuer einen echten Gitarrenverstaerker: derselbe Sound ohne Boxensimulation. Bis zur ersten Box laeuft die Kette nur einmal.
// Was dahinter kommt (Hall, Delay ...), gibt es dafuer ein zweites Mal, mit denselben Reglern. Ohne eingeschalteten zweiten Ausgang entsteht davon nichts.
inline bool needsTwin(const Chain& c, int slot)
{
    if (info(c.slot[slot].type).cat == CatAmp || c.slot[slot].type == TCab) return false; const int lane = c.laneOf(slot); if (lane < 0) return false;
    const auto box = [&](int l, int end) { for (int i = 0; i < end; ++i) if (c.slot[c.lane[l][(size_t) i]].type == TCab) return true; return false; }; const auto all = [&](int l) { return box(l, (int) c.lane[l].size()); };
    return box(lane, c.indexOf(slot)) || (c.split && ((lane != Pre && all(Pre)) || (lane == Post && (all(LaneA) || all(LaneB)))));
}

struct Graph
{
    struct Dry { float* p = nullptr; float* q = nullptr; bool st = false, on = false; };      // on: es gab schon eine Box, ab hier getrennt
    std::shared_ptr<Block> twin[NumSlots]; bool dry = false; std::vector<float> a2[2], b2[2]; Line pad2[2]; Biquad x2[2][2];
    void addDry(int max, const std::function<std::shared_ptr<Block>(int)>& get) { dry = true; for (int s = 0; s < NumSlots; ++s) twin[s] = get(s); for (int k = 0; k < 2; ++k) { a2[k].assign((size_t) max, 0); b2[k].assign((size_t) max, 0); pad2[k].size(int(sr * 0.035) + std::max(padN[0], padN[1]) + 8); } }
    // Folgt noch ein eingeschalteter Amp, ist die Box keine Lautsprecherbox am Ende, sondern Teil des Sounds.
    bool ampAfter(int l, int i) const { const auto any = [&](int k, int from) { for (int j = from; j < count[k]; ++j) if (info(block[lane[k][j]]->type).cat == CatAmp && v[onOf(lane[k][j])] > 0.5f) return true; return false; }; return any(l, i + 1) || (split && ((l == Pre && (any(LaneA, 0) || any(LaneB, 0))) || (l != Post && any(Post, 0)))); }
    static void fork(Dry& d, const float* p, const float* q, bool st, int n) { std::copy(p, p + n, d.p); if (st) std::copy(q, q + n, d.q); d.st = st; d.on = true; }

    std::shared_ptr<Block> block[NumSlots]; int lane[NumLanes][NumSlots] {}, count[NumLanes] {}; bool split = false; int latency = 0, mixSerial = 0; float v[NumVals] {}; float trimDb = 0; bool newborn = false;
    juce::SmoothedValue<float> in, out, trim, g[4], sendA, sendB; Line pad[2]; int padN[2] {}; Glide dB; std::vector<float> a[2], b[2]; Biquad x[2][2]; int quiet = 0; double sr = 48000, age = 0; int closed = 0;
    double bpm = 120; int wait = 0; bool leaving = false;      // Nachklang nach einem Presetwechsel: Tempo von damals, geduldete Stille zwischen zwei Echos, wird schon ausgeblendet
    BoostSet boost; Boost lift[2], lift2[2]; bool begun = false; struct Spot { int lane = Pre, at = 0; } spot[2];      // lift[0] sitzt vor dem Amp, lift[1] danach; spot: vor dem wievielten Baustein welches Wegs

    Graph(const Chain& c, const float* vals, double s, int max, const std::function<std::shared_ptr<Block>(int)>& get) : sr(s)
    {
        std::copy(vals, vals + NumVals, v); split = c.split;
        int lat[NumLanes] {}; for (int l = 0; l < NumLanes; ++l) for (int i : c.lane[l]) if ((block[i] = get(i))) { lane[l][count[l]++] = i; lat[l] += block[i]->latency; }
        const int ab = split ? juce::jmax(lat[LaneA], lat[LaneB]) : 0; latency = lat[Pre] + ab + (split ? lat[Post] : 0); padN[0] = split ? ab - lat[LaneA] : 0; padN[1] = split ? ab - lat[LaneB] : 0;
        for (int k = 0; k < 2; ++k) { a[k].assign((size_t) max, 0); b[k].assign((size_t) max, 0); pad[k].size(int(sr * 0.035) + ab + 8); }
        for (auto* q : { &in, &out }) { q->reset(sr, 0.008); q->setCurrentAndTargetValue(1); } trim.reset(sr, 0.02); for (auto& q : g) q.reset(sr, 0.012); sendA.reset(sr, 0.012); sendB.reset(sr, 0.012);
        for (auto* q : { &sendA, &sendB }) q->setCurrentAndTargetValue(1); for (auto& q : lift) q.prepare(sr); for (auto& q : lift2) q.prepare(sr); findSpots();
    }
    // Davor: direkt vor dem ersten Amp. Danach: hinter dem letzten Amp und seiner Box, also noch vor Delay und Hall. Ohne Amp gilt fuer beides der Platz vor dem ersten Raum-Effekt.
    void findSpots()
    {
        const auto cat = [&](int l, int i) { return info(block[lane[l][i]]->type).cat; }; bool front = false, back = false;
        for (int l : { (int) Pre, (int) LaneA, (int) LaneB, (int) Post }) for (int i = 0; i < count[l]; ++i)
        {
            const bool side = l == LaneA || l == LaneB; if (cat(l, i) == CatAmp && ! front) { front = true; spot[0] = side ? Spot { Pre, count[Pre] } : Spot { l, i }; }      // Amps in den Wegen: davor heisst vor der Aufteilung
            if (cat(l, i) == CatAmp || (cat(l, i) == CatCab && front)) { back = true; spot[1] = side ? Spot { Post, 0 } : Spot { l, i + 1 }; }
        }
        if (front && back) return; Spot s { split ? (int) Post : (int) Pre, split ? count[Post] : count[Pre] };
        for (int l : { (int) Post, (int) Pre }) for (int i = count[l]; --i >= 0;) if (cat(l, i) == CatSpace) s = { l, i }; spot[0] = spot[1] = s;
    }
    void lifts(int l, int at, float* p, float* q, int n, bool st) { for (int k = 0; k < 2; ++k) if (spot[k].lane == l && spot[k].at == at) lift[k].run(p, st ? q : nullptr, n, boost.on && boost.before() == (k == 0), boost); }
    bool shares(const Graph& o) const { for (auto& x1 : block) for (auto& y : o.block) if (x1 && x1 == y) return true; return false; }
    const float* knobs(int s, float* more) const
    {
        const float* k = v + knobOf(s, 0); if (const int m = block[s]->type == TDelay ? 4 : block[s]->type == TReverb ? 3 : -1; m >= 0) if (const float w = std::max(lift[0].amount(), lift[1].amount()); w > 0) { std::copy(k, k + NumKnobs, more); const auto& a = info(block[s]->type).k[(size_t) m]; more[m] = a.norm(std::min(a.hi, a.value(k[m]) * db(boost.v[BoostHall] * w))); k = more; }      // Solo-Hall
        return k;
    }
    // Im alten Sound braucht es nach 70 ms nur noch, was ab dem ersten Hall oder Delay kommt. Alles davor geht weich aus und kostet dann nichts mehr. silent: bis hierher klingt nichts nach.
    // d: Weg ohne Box, dieselbe Blende. Liefert den ersten Baustein, der normal weiterlaeuft.
    template <typename One> int hush(int l, float* p, float* q, int n, bool& st, const Ctx& c, bool& silent, Dry* d, One&& one)
    {
        if (! c.after || ! silent) return 0;
        const auto rings = [&](int i) { auto& x1 = block[lane[l][i]]; return x1->tail() && x1->running; }; int first = 0; while (first < count[l] && ! rings(first)) ++first; const double from = 0.07 + latency / sr, len = 0.03; const bool off = age >= from + len;
        for (int i = 0; i < first; ++i)
        {
            const int s = lane[l][i]; if (! off) { one(i); continue; } block[s]->awake = false; if (twin[s]) twin[s]->awake = false;
            if (d && block[s]->type == TCab && ! ampAfter(l, i)) d->on = true;      // die Abzweigung gilt auch dann, wenn die Box nicht mehr gerechnet wird
        }
        const bool two = d && d->on;
        if (off) { std::fill(p, p + n, 0.0f); st = false; if (two) { std::fill(d->p, d->p + n, 0.0f); d->st = false; } }
        else if (age + n / sr > from) for (int k = 0; k < n; ++k) { const float t = float(juce::jlimit(0.0, 1.0, (age + k / sr - from) / len)), g1 = 1 - t * t * (3 - 2 * t); p[k] *= g1; if (st) q[k] *= g1; if (two) { d->p[k] *= g1; if (d->st) d->q[k] *= g1; } }
        silent = first == count[l]; return first;
    }
    void runLane(int l, float* p, float* q, int n, bool& st, const Ctx& c, bool& silent)
    {
        const auto one = [&](int i) { const int s = lane[l][i]; lifts(l, i, p, q, n, st); float more[NumKnobs]; const float* k = knobs(s, more); block[s]->run(p, q, n, st, v[onOf(s)] > 0.5f, k, c); };
        for (int i = hush(l, p, q, n, st, c, silent, nullptr, one); i < count[l]; ++i) one(i);
        lifts(l, count[l], p, q, n, st);
    }
    // Wie runLane, nur dass sich ab der Box der Weg ohne Box abspaltet. Der Solo-Boost sitzt in beiden an derselben Stelle.
    void liftsBoth(int l, int at, float* p, float* q, int n, bool st, Dry& d) { lifts(l, at, p, q, n, st); for (int k = 0; k < 2; ++k) if (spot[k].lane == l && spot[k].at == at) { if (d.on) lift2[k].run(d.p, d.st ? d.q : nullptr, n, boost.on && boost.before() == (k == 0), boost); else lift2[k] = lift[k]; } }
    void runBoth(int l, float* p, float* q, int n, bool& st, const Ctx& c, Dry& d, bool& silent)
    {
        const auto one = [&](int i)
        {
            const int s = lane[l][i]; const bool on = v[onOf(s)] > 0.5f; liftsBoth(l, i, p, q, n, st, d); float more[NumKnobs]; const float* k = knobs(s, more);
            if (block[s]->type == TCab && ! ampAfter(l, i)) { if (! d.on) fork(d, p, q, st, n); } else if (d.on && twin[s]) twin[s]->run(d.p, d.q, n, d.st, on, k, c);
            block[s]->run(p, q, n, st, on, k, c);
        };
        for (int i = hush(l, p, q, n, st, c, silent, &d, one); i < count[l]; ++i) one(i);
        liftsBoth(l, count[l], p, q, n, st, d);
    }

    // Ab jetzt nur noch nachklingen: kein neuer Ton hinein, was in Hall und Delay steckt, kommt noch heraus. Ein leises Echo darf bis zu 4 s auf sich warten lassen.
    void ringOut() { in.setTargetValue(0); age = 0; quiet = 0; wait = int(sr * 0.5); for (auto& x1 : block) if (x1 && (x1->type == TDelay || x1->type == TCloud) && x1->running) wait += int(sr * 4.2); }
    void leave(double secs) { leaving = true; const float now = out.getCurrentValue(); out.reset(sr, secs); out.setCurrentAndTargetValue(now); out.setTargetValue(0); }
    bool heavy() const { for (auto& x1 : block) if (x1 && x1->awake && x1->heavy()) return true; return false; }
    bool gone() const { return quiet > wait || (leaving && ! out.isSmoothing()); }

    void process(float* l, float* r, int n, Ctx c, float* l2 = nullptr, float* r2 = nullptr)      // l2, r2: Ausgang ohne Box
    {
        if (! begun) { begun = true; if (boost.on) lift[boost.before() ? 0 : 1].pos = lift2[boost.before() ? 0 : 1].pos = 1; }      // neu gebaute Kette: ein laufender Boost ist sofort ganz da
        if (in.isSmoothing()) for (int i = 0; i < n; ++i) l[i] *= in.getNextValue(); else if (in.getTargetValue() != 1.0f) juce::FloatVectorOperations::multiply(l, in.getTargetValue(), n);
        // Ein geschlossenes Gate im Hauptweg macht alles davor ueberfluessig: Eingang still, die Bloecke schlafen ein.
        bool shut = false; for (int t : { (int) Pre, (int) Post }) for (int i = 0; i < count[t]; ++i) { const int s = lane[t][i]; if (block[s]->type == TGate && v[onOf(s)] > 0.5f && v[knobOf(s, 2)] < 0.5f && static_cast<GateBlock*>(block[s].get())->g.closed() && c.di && Block::peakOf(c.di, n) < db(info(TGate).k[0].value(v[knobOf(s, 0)]))) shut = true; }   // neuer Anschlag: noch im selben Block aufwachen
        closed = shut && c.sleep ? std::min(closed + n, 1 << 28) : 0; if (closed > sr * 0.3) std::fill(l, l + n, 0.0f);
        const bool two = dry && l2 != nullptr; Dry d; d.p = l2; d.q = r2; const auto lanes = [&](int t, float* p, float* q, bool& s, Dry& e, bool& still) { if (two) runBoth(t, p, q, n, s, c, e, still); else runLane(t, p, q, n, s, c, still); };
        bool st = false, silent = true; lanes(Pre, l, r, st, d, silent);
        if (split)
        {
            const int mode = int(v[SplitMode] + 0.5f); float* A[] { a[0].data(), a[1].data() }; float* B[] { b[0].data(), b[1].data() }; float* S[] { l, st ? r : l };
            for (int k = 0; k < 2; ++k) { std::copy(S[k], S[k] + n, A[k]); std::copy(S[k], S[k] + n, B[k]); }
            if (mode == 1) for (int k = 0; k < 2; ++k) { x[0][k].set(Biquad::HighCut, sr, v[SplitFreq], 0.5); x[1][k].set(Biquad::LowCut, sr, v[SplitFreq], 0.5); x[0][k].run(A[k], n); x[1][k].run(B[k], n); juce::FloatVectorOperations::negate(B[k], B[k], n); }
            Dry da, db2; da.p = a2[0].data(); da.q = a2[1].data(); db2.p = b2[0].data(); db2.q = b2[1].data();
            if (d.on)
            {
                fork(da, d.p, d.q, d.st, n); fork(db2, d.p, d.q, d.st, n);
                if (mode == 1) for (int k = 0; k < (d.st ? 2 : 1); ++k) { float* p = k ? da.q : da.p; float* q = k ? db2.q : db2.p; x2[0][k].set(Biquad::HighCut, sr, v[SplitFreq], 0.5); x2[1][k].set(Biquad::LowCut, sr, v[SplitFreq], 0.5); x2[0][k].run(p, n); x2[1][k].run(q, n); juce::FloatVectorOperations::negate(q, q, n); }
            }
            bool sa = st, sb = st; sendA.setTargetValue(mode == 3 ? 0.0f : 1.0f); sendB.setTargetValue(mode == 2 ? 0.0f : 1.0f);
            const auto live = [](juce::SmoothedValue<float>& s) { return s.isSmoothing() || s.getTargetValue() > 0; }; const bool ra = live(sendA), rb = live(sendB);
            bool silA = silent, silB = silent; if (ra) lanes(LaneA, A[0], A[1], sa, da, silA); if (rb) lanes(LaneB, B[0], B[1], sb, db2, silB); silent = silA && silB;
            const bool apart = two && (d.on || da.on || db2.on); if (apart) { if (! da.on) fork(da, A[0], A[1], sa, n); if (! db2.on) fork(db2, B[0], B[1], sb, n); }
            const float ga = db(v[MixA]), gb = db(v[MixB]) * (v[InvB] > 0.5f ? -1.0f : 1.0f), pa = v[PanA] * 0.01f, pb = v[PanB] * 0.01f, both = mode == 0 ? 0.72f : 1.0f; const bool solo = mode >= 2;   // Einzelweg steht immer in der Mitte
            const float t[] { ga * both * (solo ? 1 : std::min(1.0f, 1 - pa)), ga * both * (solo ? 1 : std::min(1.0f, 1 + pa)), gb * both * (solo ? 1 : std::min(1.0f, 1 - pb)), gb * both * (solo ? 1 : std::min(1.0f, 1 + pb)) }; for (int k = 0; k < 4; ++k) g[k].setTargetValue(t[k]);
            const float extra = v[DelayB] * 0.001f * float(sr); const bool useA = padN[0] > 0, useB = padN[1] > 0 || extra > 0.5f;
            for (int i = 0; i < n; ++i)
            {
                const float wa = sendA.getNextValue(), wb = sendB.getNextValue(), late = useB ? dB.to(extra, 0.001f) : 0.0f; float al = ra ? A[0][i] : 0, ar = ra ? (sa ? A[1][i] : al) : 0, bl = rb ? B[0][i] : 0, br = rb ? (sb ? B[1][i] : bl) : 0;
                if (useA) { pad[0].push(0.5f * (al + ar)); al = ar = pad[0].at(float(padN[0])); } if (useB) { pad[1].push(0.5f * (bl + br)); bl = br = pad[1].at(float(padN[1]) + late); }
                const float g0 = g[0].getNextValue(), g1 = g[1].getNextValue(), g2 = g[2].getNextValue(), g3 = g[3].getNextValue(); l[i] = al * wa * g0 + bl * wb * g2; r[i] = ar * wa * g1 + br * wb * g3;
                if (! apart) continue;
                al = ra ? da.p[i] : 0; ar = ra ? (da.st ? da.q[i] : al) : 0; bl = rb ? db2.p[i] : 0; br = rb ? (db2.st ? db2.q[i] : bl) : 0;
                if (useA) { pad2[0].push(0.5f * (al + ar)); al = ar = pad2[0].at(float(padN[0])); } if (useB) { pad2[1].push(0.5f * (bl + br)); bl = br = pad2[1].at(float(padN[1]) + late); }
                l2[i] = al * wa * g0 + bl * wb * g2; r2[i] = ar * wa * g1 + br * wb * g3;
            }
            st = true; if (apart) d.st = d.on = true; lanes(Post, l, r, st, d, silent);
        }
        if (! st) std::copy(l, l + n, r);
        if (two) { if (! d.on) fork(d, l, r, true, n); else if (! d.st) std::copy(l2, l2 + n, r2); }
        trim.setTargetValue(db(trimDb)); const bool plain = ! trim.isSmoothing() && ! out.isSmoothing(); const float k0 = trim.getTargetValue() * out.getTargetValue(); float pk = 0;
        for (int i = 0; i < n; ++i) { const float k = plain ? k0 : trim.getNextValue() * out.getNextValue(); l[i] *= k; r[i] *= k; pk = std::max(pk, std::max(std::abs(l[i]), std::abs(r[i]))); if (two) { l2[i] *= k; r2[i] *= k; pk = std::max(pk, std::max(std::abs(l2[i]), std::abs(r2[i]))); } }
        quiet = pk < 2.0e-5f ? std::min(quiet + n, 1 << 28) : 0; age += n / sr;
    }
};

struct Engine
{
    const MouthCam* mouth = nullptr;      // Mund vor der Kamera, nur in der App
    double beat = 0, beatStep = 0;      // Stelle im Takt fuer den naechsten Block, siehe Ctx
    double sr = 48000; int block = 512; static constexpr int Tails = 4; std::unique_ptr<Graph> cur, spill[Tails], next; std::atomic<Graph*> pending { nullptr }, retired[6] {}; Tuner tuner; Looper looper; gitarre::Equaliser guitar; std::vector<float> di, sl, sr2, tl, tr, tl2, tr2, genv, voice; bool hurry = false; Gate gate; Transposer shift; std::atomic<float> semis { 0 }; LowString low; std::atomic<int> lowDrop { 0 }, lowLimit { 4 }; std::atomic<bool> lowChords { true }; float lastDrop = 0; std::atomic<bool> tuneMute { true }; Hum hum; Denoise denoise; bool denoiseOn = true; juce::SmoothedValue<float> gateMix; bool gateOn = false; float gateThr = -60, gateRel = 120;
    juce::SmoothedValue<float> inGain, outGain, mute; std::atomic<float> inPeak { 0 }, outPeak { 0 }; // Zweiter Ausgang: eigene Puffer, eigener Looper fuer den Klang ohne Box. twinLoop laeuft Schritt fuer Schritt mit looper mit; geht das nicht (Loop geladen oder schon vor dem Einschalten aufgenommen), kommt der vorhandene Loop.
    std::vector<float> l2, r2, sl2, sr3; Looper twinLoop; bool twinOk = false; std::atomic<bool> dryOn { false }; juce::SmoothedValue<float> outGain2; std::atomic<float> outPeak2 { 0 };
    void enableDry(bool on) { if (on) twinLoop.prepare(sr); dryOn = on; }
    std::atomic<bool> asleep { false }, maySleep { false }, muted { false }, tuning { false };
    ~Engine() { delete pending.exchange(nullptr); clean(); }
    void clean() { for (auto& x : retired) delete x.exchange(nullptr); }        // nie im Audio-Thread
    void offer(std::unique_ptr<Graph> g) { delete pending.exchange(g.release()); }
    void prepare(double s, int b) { sr = s; block = b; tuner.sr = s; guitar.prepare(s); looper.prepare(s); for (auto* v : { &di, &sl, &sr2, &tl, &tr, &tl2, &tr2, &genv, &voice, &l2, &r2, &sl2, &sr3 }) v->assign((size_t) b, 0); twinOk = false; if (dryOn) twinLoop.prepare(s); gate.prepare(s); shift.prepare(s); hum.prepare(s); low.prepare(s, lowStringWeights().data()); denoise.prepare(s); gateMix.reset(s, 0.02); gateMix.setCurrentAndTargetValue(0); for (auto* q : { &inGain, &outGain, &mute, &outGain2 }) { q->reset(s, 0.02); q->setCurrentAndTargetValue(1); } for (auto& g : spill) g.reset(); hurry = false; next.reset(); clean(); }
    bool retire(std::unique_ptr<Graph>& g) { if (! g) return true; for (auto& x : retired) { Graph* e = nullptr; if (x.load() == nullptr && x.compare_exchange_strong(e, g.get())) { g.release(); return true; } } return false; }

    template <typename Fill> void process(float* l, float* r, int n, float inDb, float outDb, float loopDb, double bpm, Fill&& fill, bool mic = false, float* o1 = nullptr, float* o2 = nullptr, float out2Db = 0)     // o1, o2: zweiter Ausgang ohne Box. mic: rechts liegt der zweite Eingang an, etwa die Stimme fuer die Talkbox
    {
        if (mic) for (int i = 0; i < n; ++i) voice[(size_t) i] = std::isfinite(r[i]) ? r[i] : 0.0f;
        for (int i = 0; i < n; ++i) if (! std::isfinite(l[i])) l[i] = 0;
        guitar.process(l, n);      // Ausgleich zur Bezugsgitarre, vor allem anderen
        inGain.setTargetValue(db(inDb)); for (int i = 0; i < n; ++i) l[i] *= inGain.getNextValue(); inPeak = std::max(inPeak.load(), Block::peakOf(l, n)); tuner.push(l, n); hum.process(l, n, denoiseOn); denoise.process(l, n, denoiseOn); { const float s = semis; const int drop = lowDrop; if (drop != 0 || low.active)      // virtuelles Tuning: die tiefe Saite geht einen eigenen Weg
            { low.limit = lowLimit; low.chords = lowChords; if (drop != 0) lastDrop = float(drop); for (int i = 0; i < n; ++i) { float part = 0; const float rest = low.tick(l[i], lastDrop + s, part, drop != 0); l[i] = (s != 0 || shift.active ? shift.tick(rest, s) : rest) + part; } }
            else if (s != 0 || shift.active) for (int i = 0; i < n; ++i) l[i] = shift.tick(l[i], s); } std::copy(l, l + n, di.begin());
        // Globales Gate: sitzt vor der Kette, damit Hall und Delay ausklingen. Tuner und Stomp-Gates hoeren weiter die rohe Gitarre.
        gateMix.setTargetValue(gateOn ? 1.0f : 0.0f);
        if (gateOn || gateMix.isSmoothing()) { gate.compute(di.data(), genv.data(), n, gateThr, gateRel); for (int i = 0; i < n; ++i) l[i] *= 1 + (genv[(size_t) i] - 1) * gateMix.getNextValue(); }
        else gate.prepare(sr);
        // Uebernahme: ab hier gehoert der neue Graph dem Audio-Thread, niemand sonst kann ihn mehr loeschen.
        if (pending.load() != nullptr && (! next || retire(next))) next.reset(pending.exchange(nullptr));
        const auto start = [&] { cur = std::move(next); cur->newborn = true; cur->trim.setCurrentAndTargetValue(db(cur->trimDb)); cur->out.setCurrentAndTargetValue(0); cur->out.setTargetValue(1); cur->bpm = bpm; };
        if (next)
        {
            if (! cur) { cur = std::move(next); cur->bpm = bpm; }
            else if (next->shares(*cur)) { cur->out.setTargetValue(0); if (! cur->out.isSmoothing() && retire(cur)) start(); }
            else
            {
                int free = -1, old = 0, used = 0; for (int k = 0; k < Tails; ++k) { if (! spill[k]) { free = k; continue; } ++used; if (! spill[old] || spill[k]->age > spill[old]->age) old = k; }
                if (free < 0) { if (! hurry) { hurry = true; spill[old]->leave(0.008); } }      // schneller geschaltet, als Platz frei wird
                else { hurry = false; for (auto& g : spill) if (g && g->age > 0.11 && g->heavy() && ! g->leaving) g->leave(0.03);      // Hall vor dem Amp haelt den ganzen Amp wach: davon klingt nur der juengste nach, sonst reicht die Rechenzeit nicht
                    if (used == Tails - 1 && ! spill[old]->leaving) spill[old]->leave(0.4); spill[free] = std::move(cur); spill[free]->ringOut(); start(); }      // der letzte Platz ist weg: der aelteste Nachklang geht sanft
            }
        }
        Ctx c; c.di = di.data(); c.bpm = bpm; c.sleep = maySleep; c.mic = mic ? voice.data() : nullptr; c.cam = mouth; c.beat = beat; c.beatStep = beatStep; bool still = c.sleep;
        const bool two = o1 != nullptr && dryOn; if (two) for (auto* v : { &l2, &r2, &sl2, &sr3 }) std::fill(v->begin(), v->end(), 0.0f); if (! two) twinOk = false;
        std::fill(sl.begin(), sl.end(), 0.0f); std::fill(sr2.begin(), sr2.end(), 0.0f);
        for (auto& g : spill) if (g)
        {
            Ctx t = c; t.di = nullptr; t.after = t.sleep = true; t.bpm = g->bpm; still = false; std::copy(l, l + n, tl.begin()); g->process(tl.data(), tr.data(), n, t, two ? tl2.data() : nullptr, two ? tr2.data() : nullptr);
            const bool both = two && g->dry;      // ohne eigenen Weg ohne Box schreibt der alte Sound dort nichts
            for (int i = 0; i < n; ++i) { const auto k = (size_t) i; sl[k] += tl[k]; sr2[k] += tr[k]; if (both) { sl2[k] += tl2[k]; sr3[k] += tr2[k]; } }
            if (g->age > 12 && ! g->leaving) g->leave(6); if (g->gone()) retire(g);
        }
        if (cur) { fill(*cur); if (std::exchange(cur->newborn, false)) cur->trim.setCurrentAndTargetValue(db(cur->trimDb));      // getauschte Kette: wurde ihr Pegel nach dem Bauen fertig gemessen, gilt er gleich. Die allererste blendet weiter von null ein
            c.bpm = cur->bpm; cur->process(l, r, n, c, two ? l2.data() : nullptr, two ? r2.data() : nullptr); still = still && cur->quiet > sr; } else { std::copy(l, l + n, r); if (two) { std::copy(l, l + n, l2.begin()); std::copy(l, l + n, r2.begin()); } }
        if (! still) for (int i = 0; i < n; ++i) { l[i] += sl[(size_t) i]; r[i] += sr2[(size_t) i]; if (two) { l2[(size_t) i] += sl2[(size_t) i]; r2[(size_t) i] += sr3[(size_t) i]; } }
        asleep = still; if (two) loopBoth(l, r, n, db(loopDb), bpm); else looper.process(l, r, n, db(loopDb), di.data(), bpm);
        outGain.setTargetValue(db(outDb)); mute.setTargetValue(muted || (tuning && tuneMute) ? 0.0f : 1.0f); float po = 0, po2 = 0; outGain2.setTargetValue(db(out2Db));
        const auto soft = [](float x) { const float a = std::abs(x); return a <= 0.89f ? x : std::copysign(0.89f + 0.11f * std::tanh((a - 0.89f) / 0.11f), x); };
        for (int i = 0; i < n; ++i) { const float m = mute.getNextValue(), o = outGain.getNextValue() * m; if (two) { const float o3 = outGain2.getNextValue() * m; o1[i] = soft(l2[(size_t) i] * o3); o2[i] = soft(r2[(size_t) i] * o3); po2 = std::max(po2, std::max(std::abs(o1[i]), std::abs(o2[i]))); } l[i] = soft(l[i] * o); r[i] = soft(r[i] * o); po = std::max(po, std::max(std::abs(l[i]), std::abs(r[i]))); }
        outPeak = std::max(outPeak.load(), po); if (two) outPeak2 = std::max(outPeak2.load(), po2);
    }

    bool sameLoop() const { return looper.state == twinLoop.state && looper.lenA == twinLoop.lenA && looper.posA == twinLoop.posA && looper.undos == twinLoop.undos && looper.redos == twinLoop.redos && looper.armed == twinLoop.armed && looper.cued == twinLoop.cued; }
    void loopBoth(float* l, float* r, int n, float lvl, double bpm)
    {
        const bool loaded = looper.incoming.load() != nullptr; int c = looper.cmd.exchange(Looper::None), none = Looper::None; if (c != Looper::None) looper.cmd.compare_exchange_strong(none, c);      // hereinschauen, ohne den Befehl wegzunehmen
        if (! twinOk) twinLoop.cmd = Looper::Clear; else twinLoop.cmd = c; const bool fresh = ! twinOk && c == Looper::None && ! loaded && looper.state == Looper::Empty && ! looper.armed && ! looper.cued;
        twinLoop.snap = looper.snap.load(); twinLoop.fadeSecs = looper.fadeSecs.load(); twinLoop.threshold = looper.threshold.load(); twinLoop.barLen = looper.barLen; twinLoop.toBar = looper.toBar;
        std::copy(l, l + n, sl.begin()); std::copy(r, r + n, sr2.begin()); std::copy(l2.begin(), l2.begin() + n, sl2.begin()); std::copy(r2.begin(), r2.begin() + n, sr3.begin());
        looper.process(l, r, n, lvl, di.data(), bpm); twinLoop.process(l2.data(), r2.data(), n, lvl, di.data(), bpm);
        if (twinOk) twinOk = ! loaded && sameLoop(); else if (fresh) twinOk = sameLoop();
        if (! twinOk) for (int i = 0; i < n; ++i) { const auto k = (size_t) i; l2[k] = sl2[k] + l[i] - sl[k]; r2[k] = sr3[k] + r[i] - sr2[k]; }
    }
};

// Bezugssignal: so kraeftig und so dunkel wie eine echte Gitarre im Mittel vieler Spielweisen. Ist es zu laut, zerrt es Clean-Sounds nicht, macht sie
// aber in der Messung lauter als verzerrte, und beim Spielen kommen sie dann zu leise.
inline std::vector<float> referenceDi(double sr)
{
    static const double notes[6][2] { { 82.4, 123.5 }, { 110, 164.8 }, { 82.4, 123.5 }, { 329.6, 0 }, { 98, 146.8 }, { 493.9, 0 } }; std::vector<float> o((size_t) int(sr * 2.1));
    for (size_t i = 0; i < o.size(); ++i) { const double t = double(i) / sr, k = std::fmod(t, 0.3); double x = 0; for (double q : notes[int(t / 0.3) % 6]) if (q > 0) for (int h = 1; h <= 10; ++h) x += std::sin(6.283185307 * q * h * t + h * h * 0.7) * std::exp(-k * (2.0 + h)) * std::pow(h, -0.8) / (1 + std::pow(q * h / 1200, 4)); o[i] = float(x * 0.048 * std::min(1.0, k * 400)); } return o;
}
// Lautheit in LUFS (K-bewertet) mit festem Gitarrensignal; Gates und Volume-Pedale bleiben aussen vor. inDb: Eingangsregler, er entscheidet mit, wie stark ein Amp zerrt
inline float measureLoudness(Graph& g, double sr, int bl, double bpm, float inDb = 0)
{
    static std::mutex lock; static std::map<int, std::vector<float>> made; const std::vector<float>* di; { const std::lock_guard<std::mutex> hold(lock); auto& d = made[int(sr)]; if (d.empty()) d = referenceDi(sr); di = &d; }
    for (int s = 0; s < NumSlots; ++s) if (g.block[s] && playsQuiet(g.block[s]->type)) g.v[onOf(s)] = 0; g.trimDb = 0;
    std::vector<float> l((size_t) bl), r((size_t) bl); Biquad sh[2], hp[2]; for (int c = 0; c < 2; ++c) { sh[c].set(Biquad::HighShelf, sr, 1500, 0.707, 4); hp[c].set(Biquad::LowCut, sr, 38, 0.5); }
    double sum = 0; int cnt = 0; const float in = db(inDb); Ctx c; c.bpm = bpm; for (int p = 0; p + bl <= int(di->size()); p += bl) { for (int i = 0; i < bl; ++i) l[(size_t) i] = in * (*di)[size_t(p + i)]; g.process(l.data(), r.data(), bl, c); if (p >= sr * 0.3) for (int i = 0; i < bl; ++i) { const float a = hp[0].tick(sh[0].tick(l[(size_t) i])), b = hp[1].tick(sh[1].tick(r[(size_t) i])); sum += a * a + b * b; ++cnt; } }
    return cnt ? float(-0.691 + 10 * std::log10(sum / cnt + 1e-12)) : -120.0f;
}
} // namespace gk
