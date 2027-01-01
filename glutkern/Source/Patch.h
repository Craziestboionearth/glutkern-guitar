// Ein Sound als Daten: Kette, Reglerwerte je Szene, Mischung. Laedt eigene, aeltere und BIAS-X-Presets.
#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include "Blocks.h"
#include "Angleich.h"
#include "Boost.h"
#include "Stimmung.h"
#include "Bewegung.h"

namespace gk
{
constexpr int NumScenes = 8, PerSlot = 1 + NumKnobs;
enum Val { MixBase = NumSlots * PerSlot, SplitMode = MixBase, SplitFreq, MixA, PanA, MixB, PanB, InvB, DelayB, SceneLvl, NumVals };
inline int onOf(int s) { return s * PerSlot; }
inline int knobOf(int s, int k) { return s * PerSlot + 1 + k; }
static_assert(MixFrom == MixBase && MixBase + MixCount == NumVals);
enum LaneId { Pre, LaneA, LaneB, Post, NumLanes };

struct Chain
{
    struct Slot { int type = -1; juce::String file, file2; } slot[NumSlots]; std::vector<int> lane[NumLanes]; bool split = false;
    int freeSlot() const { for (int i = 0; i < NumSlots; ++i) if (slot[i].type < 0) return i; return -1; }
    int laneOf(int s) const { for (int l = 0; l < NumLanes; ++l) for (int x : lane[l]) if (x == s) return l; return -1; }
    int indexOf(int s) const { const int l = laneOf(s); if (l < 0) return -1; for (size_t i = 0; i < lane[l].size(); ++i) if (lane[l][i] == s) return (int) i; return -1; }
    void remove(int s) { for (auto& l : lane) l.erase(std::remove(l.begin(), l.end(), s), l.end()); }
    void insert(int s, int l, int at) { at = juce::jlimit(0, (int) lane[l].size(), at); lane[l].insert(lane[l].begin() + at, s); }
};

struct Patch
{
    Chain chain; float v[NumScenes][NumVals] {}; bool valid[NumScenes] {}; float trim[NumScenes] {}; bool haveTrims = false, even = false;      // even: mit dem heutigen Bezugssignal gemessen (siehe Pegel.h)
    juce::String sceneName[NumScenes], name; int scene = 0; double bpm = 0; int skipped = 0; bool boostOwn = false; float boost[NumBoost] {};      // eigener Solo-Boost dieses Presets, sonst gilt der allgemeine
    Tune tune;                // virtuelles Tuning, siehe Stimmung.h
    Move move[NumMoves];      // bewegte Regler gelten fuer das ganze Preset, jede kann einzelne Szenen auslassen

    static void mixDefaults(float* x) { x[SplitMode] = 0; x[SplitFreq] = 500; x[MixA] = 0; x[PanA] = -40; x[MixB] = 0; x[PanB] = 40; x[InvB] = 0; x[DelayB] = 0; x[SceneLvl] = 0; }
    Patch() { for (auto& x : v) mixDefaults(x); valid[0] = true; }
    static void slotDefaults(float* x, int s, int type) { const auto& k = info(type).k; for (int i = 0; i < NumKnobs; ++i) x[knobOf(s, i)] = i < (int) k.size() ? k[(size_t) i].norm(k[(size_t) i].def) : 0; x[onOf(s)] = startsOff(type) ? 0.0f : 1.0f; }     // Freeze und Killswitch fangen erst auf Tritt
    // Bewegungen haengen am Platz: verschieben laesst sie stehen, ein anderer Baustein am selben Platz wirft sie ab.
    void dropMoves(int s) { for (auto& m : move) if (m.val >= onOf(s) && m.val < onOf(s) + PerSlot) m = {}; }
    void tidyMoves() { for (auto& m : move) if (m.used()) { if (canMove(m.val, m.val < MixBase ? chain.slot[m.val / PerSlot].type : -1)) m.tidy(); else m = {}; } }
    int last = -1;   // zuletzt hinzugefuegter Platz
    int add(int lane, int type, bool on, std::initializer_list<float> real = {}, const juce::String& file = {})
    {
        const int s = chain.freeSlot(); if (s < 0) { ++skipped; return -1; } chain.slot[s] = { type, file }; chain.lane[lane].push_back(s); last = s;
        for (auto& x : v) { slotDefaults(x, s, type); x[onOf(s)] = on; int i = 0; for (float r : real) { x[knobOf(s, i)] = info(type).k[(size_t) i].norm(r); ++i; } } return s;
    }
    static Patch standard()
    {
        Patch p; p.add(Pre, TGate, true); p.add(Pre, TDrive, false); p.add(Pre, TNam, true); p.add(Pre, TCab, false); p.add(Pre, TEq, true); p.add(Pre, TDelay, false); p.add(Pre, TReverb, false); return p;
    }

    // Format 5 brachte neue Stimmen und weitere Bereiche: gespeicherte Stellungen (0..1) so umrechnen, dass alles bleibt, wie es war.
    void rescale()
    {
        struct Old { int type, knob; Spec was; }; static const std::vector<Old> olds { { TTube, 6, { "", 0, 6, 2, "", 0, "0|1|2|3|4|5|6" } }, { TCab, 0, { "", 0, 5, 2, "", 0, "0|1|2|3|4|5" } }, { TDrive, 3, { "", 0, 2, 0, "", 0, "0|1|2" } }, { TChorus, 4, { "", 0, 1, 0, "", 0, "0|1" } }, { TDelay, 1, { "", 0, 6, 0, "", 0, "0|1|2|3|4|5|6" } }, { TDelay, 5, { "", 0, 3, 0, "", 0, "0|1|2|3" } }, { TDelay, 0, { "", 20, 1500, 380, "ms", 400 } }, { TComp, 4, { "", -12, 18, 0, "dB" } }, { TBoost, 0, { "", 0, 24, 6, "dB" } } };
        for (int s = 0; s < NumSlots; ++s) { const int ty = chain.slot[s].type; if (ty < 0) continue; for (auto& o : olds) if (o.type == ty) for (auto& x : v) { auto& y = x[knobOf(s, o.knob)]; y = info(ty).k[(size_t) o.knob].norm(o.was.value(y)); }
            const auto fresh = [&](int k, float real) { for (auto& x : v) x[knobOf(s, k)] = info(ty).k[(size_t) k].norm(real); }; if (ty == TDist) fresh(5, 0); if (ty == TFuzz) fresh(4, 0); if (ty == TComp) { fresh(5, 0); fresh(6, -24); fresh(7, 4); } if (ty == TBoost) fresh(3, 0); if (ty == TWah) for (auto& x : v) x[knobOf(s, 6)] = 0; if (trimKnob(ty) >= 0) fresh(trimKnob(ty), 0); }
    }

    // Format 6: das Wah bekam mehr Klaenge und Betriebsarten
    void rescaleWah() { for (int s = 0; s < NumSlots; ++s) if (chain.slot[s].type == TWah) for (auto& x : v) { auto& m = x[knobOf(s, 2)]; m = info(TWah).k[2].norm(float(juce::roundToInt(m * 2))); auto& k = x[knobOf(s, 6)]; k = info(TWah).k[6].norm(k > 0.5f ? 1.0f : 0.0f); } else if (chain.slot[s].type == TPhaser) for (auto& x : v) { auto& m = x[knobOf(s, 4)]; m = info(TPhaser).k[4].norm(float(juce::roundToInt(m * 2))); } }

    // Die Talkbox bekam mehr Steuerungen und Woerter. Gespeichert ist die Stellung zwischen 0 und 1, deshalb steht die Anzahl der Stufen dabei. Ohne Angabe: 5 und 13.
    void rescaleTalk(const juce::ValueTree& b)
    {
        const int s = b["nr"]; if (! juce::isPositiveAndBelow(s, NumSlots) || chain.slot[s].type != TTalk) return; const auto a = juce::StringArray::fromTokens(b.getProperty("stufen", "5 13").toString(), " ", "");
        const int ks[] { 1, 6 }; for (int i = 0; i < 2; ++i) { const auto& q = info(TTalk).k[(size_t) ks[i]]; const int was = a[i].getIntValue(); if (was > 1 && was != q.count()) for (auto& x : v) { auto& y = x[knobOf(s, ks[i])]; y = q.norm(float(juce::roundToInt(y * float(was - 1)))); } }
    }

    juce::ValueTree toTree() const
    {
        juce::ValueTree t("Glutkern"); t.setProperty("format", 6, nullptr); t.setProperty("name", name, nullptr); t.setProperty("bpm", bpm, nullptr); t.setProperty("scene", scene, nullptr); if (! haveTrims) t.setProperty("messen", 1, nullptr); else if (even) t.setProperty("pegel", 1, nullptr);
        juce::ValueTree k("Kette"); k.setProperty("split", chain.split, nullptr); juce::StringArray ls; for (auto& l : chain.lane) { juce::StringArray a; for (int s : l) a.add(juce::String(s)); ls.add(a.joinIntoString(",")); } k.setProperty("wege", ls.joinIntoString("|"), nullptr);
        for (int s = 0; s < NumSlots; ++s) if (chain.slot[s].type >= 0) { juce::ValueTree b("Block"); b.setProperty("nr", s, nullptr); b.setProperty("typ", info(chain.slot[s].type).id, nullptr); if (chain.slot[s].file.isNotEmpty()) b.setProperty("datei", chain.slot[s].file, nullptr); if (chain.slot[s].file2.isNotEmpty()) b.setProperty("datei2", chain.slot[s].file2, nullptr); if (chain.slot[s].type == TTalk) b.setProperty("stufen", juce::String(info(TTalk).k[1].count()) + " " + juce::String(info(TTalk).k[6].count()), nullptr); k.appendChild(b, nullptr); }
        t.appendChild(k, nullptr);
        for (int c = 0; c < NumScenes; ++c) if (valid[c])
        {
            juce::ValueTree x("Szene"); x.setProperty("nr", c, nullptr); x.setProperty("name", sceneName[c], nullptr); x.setProperty("trim", trim[c], nullptr); juce::StringArray m; for (int i = MixBase; i < NumVals; ++i) m.add(juce::String(v[c][i], 4)); x.setProperty("mix", m.joinIntoString(" "), nullptr);
            for (int s = 0; s < NumSlots; ++s) if (chain.slot[s].type >= 0) { juce::StringArray a; for (int i = 0; i < PerSlot; ++i) a.add(juce::String(v[c][onOf(s) + i], 6)); x.setProperty("b" + juce::String(s), a.joinIntoString(" "), nullptr); } t.appendChild(x, nullptr);
        }
        if (boostOwn) { juce::ValueTree b("Boost"); juce::StringArray a; for (float x : boost) a.add(juce::String(x, 3)); b.setProperty("werte", a.joinIntoString(" "), nullptr); t.appendChild(b, nullptr); }
        if (! (tune == Tune())) t.appendChild(tune.toTree(), nullptr);
        for (auto& m : move) if (m.used())
        {
            juce::ValueTree b("Bewegung"); if (m.val < MixBase) { b.setProperty("nr", m.val / PerSlot, nullptr); b.setProperty("regler", m.val % PerSlot, nullptr); } else b.setProperty("mix", m.val - MixBase, nullptr);
            b.setProperty("quelle", m.source, nullptr); b.setProperty("form", m.shape, nullptr); b.setProperty("takt", m.beat, nullptr); b.setProperty("weg", m.way, nullptr); b.setProperty("szenen", m.scenes, nullptr); b.setProperty("an", m.on, nullptr); b.setProperty("rate", m.rate, nullptr); b.setProperty("tiefe", m.depth, nullptr); b.setProperty("empf", m.sens, nullptr); b.setProperty("traege", m.lag, nullptr); t.appendChild(b, nullptr);
        }
        return t;
    }
    static Patch fromTree(const juce::ValueTree& t)
    {
        if (int(t["format"]) < 3) return fromLegacy(t);
        Patch p; p.name = t["name"].toString(); p.bpm = t["bpm"]; p.scene = juce::jlimit(0, NumScenes - 1, int(t["scene"])); p.valid[0] = false; const auto k = t.getChildWithName("Kette"); p.chain.split = k["split"];
        for (const auto b : k) { const int s = b["nr"], ty = typeFromId(b["typ"]); if (juce::isPositiveAndBelow(s, NumSlots) && ty >= 0) { p.chain.slot[s] = { ty, b["datei"].toString(), ty == TNam ? b["datei2"].toString() : juce::String() }; for (auto& x : p.v) slotDefaults(x, s, ty); } }
        auto ls = juce::StringArray::fromTokens(k["wege"].toString(), "|", ""); bool seen[NumSlots] {}; for (int l = 0; l < NumLanes && l < ls.size(); ++l) for (auto& a : juce::StringArray::fromTokens(ls[l], ",", "")) { const int s = a.getIntValue(); if (a.isNotEmpty() && juce::isPositiveAndBelow(s, NumSlots) && ! seen[s] && p.chain.slot[s].type >= 0) { seen[s] = true; p.chain.lane[l].push_back(s); } }
        for (int s = 0; s < NumSlots; ++s) if (! seen[s]) p.chain.slot[s] = {};
        for (const auto x : t) if (x.hasType("Szene")) { const int c = x["nr"]; if (! juce::isPositiveAndBelow(c, NumScenes)) continue; p.valid[c] = true; p.sceneName[c] = x["name"].toString(); p.trim[c] = x["trim"]; p.haveTrims = true; auto m = juce::StringArray::fromTokens(x["mix"].toString(), " ", ""); for (int i = 0; i < m.size() && MixBase + i < NumVals; ++i) p.v[c][MixBase + i] = m[i].getFloatValue(); for (int s = 0; s < NumSlots; ++s) { auto a = juce::StringArray::fromTokens(x["b" + juce::String(s)].toString(), " ", ""); for (int i = 0; i < a.size() && i < PerSlot; ++i) p.v[c][onOf(s) + i] = juce::jlimit(0.0f, 1.0f, a[i].getFloatValue()); } }
        int mv = 0; for (const auto x : t) if (x.hasType("Bewegung") && mv < NumMoves)
        {
            Move m; const auto num = [&](const char* k, float d) { return x.hasProperty(k) ? float(x[k]) : d; }; m.val = x.hasProperty("mix") ? MixBase + juce::jlimit(0, MixCount - 1, int(x["mix"])) : onOf(juce::jlimit(0, NumSlots - 1, int(x["nr"]))) + juce::jlimit(0, NumKnobs, int(x["regler"]));
            m.source = x["quelle"]; m.shape = x["form"]; m.beat = x["takt"]; m.way = x["weg"]; m.scenes = x.getProperty("szenen", 0xff); m.on = x.getProperty("an", true); m.rate = num("rate", m.rate); m.depth = num("tiefe", m.depth); m.sens = num("empf", m.sens); m.lag = num("traege", m.lag); p.move[mv++] = m;
        }
        p.tidyMoves(); p.tune = Tune::fromTree(t.getChildWithName("Tuning"));
        // Bis Format 3 war die Skala der Gate-Schwelle verzerrt: jedes Gate stand faktisch auf -20 dB. Uebernommene Werte lassen sich zurueckrechnen.
        if (int(t["format"]) < 4) { p.haveTrims = false; for (const auto x : t) if (x.hasType("Szene")) { const int c = x["nr"]; if (juce::isPositiveAndBelow(c, NumScenes)) for (int s = 0; s < NumSlots; ++s) if (p.chain.slot[s].type == TGate) { const float raw = juce::StringArray::fromTokens(x["b" + juce::String(s)].toString(), " ", "")[1].getFloatValue(); const auto& k = info(TGate).k[0]; p.v[c][knobOf(s, 0)] = raw > 1.0001f ? juce::jlimit(0.0f, 1.0f, std::pow(raw, std::log(90.0f / 70.0f) / std::log(0.5f))) : k.norm(k.def); } } }
        if (int(t["format"]) < 5) p.rescale(); if (int(t["format"]) < 6) p.rescaleWah(); for (const auto b : k) p.rescaleTalk(b);
        if (const auto b = t.getChildWithName("Boost"); b.isValid()) { const auto a = juce::StringArray::fromTokens(b["werte"].toString(), " ", ""); const BoostSet def; p.boostOwn = true; for (int i = 0; i < NumBoost; ++i) p.boost[i] = i < a.size() ? a[i].getFloatValue() : def.v[i]; }
        if (int(t["messen"]) == 1) p.haveTrims = false; p.even = p.haveTrims && int(t["pegel"]) == 1;      // vor dem Ende der Lautheitsmessung gesichert
        if (! p.valid[p.scene]) { p.valid[p.scene] = true; p.haveTrims = false; } return p;
    }

    // Presets und Projekte aus Glutkern 0.1 und 0.2 (feste Reihenfolge)
    static Patch fromLegacy(const juce::ValueTree& t)
    {
        Patch p; const auto file = [&](const char* k) { return t[k].toString(); }; const bool two = file("model2").isNotEmpty();
        const int g = -1; juce::ignoreUnused(g); const int dr = p.add(Pre, TDrive, false); const int a = p.add(two ? LaneA : Pre, TNam, true, {}, file("model")), ca = p.add(two ? LaneA : Pre, TCab, false, {}, file("cab"));
        int b = -1, cb = -1; if (two) { p.chain.split = true; b = p.add(LaneB, TNam, true, {}, file("model2")); cb = p.add(LaneB, TCab, false, {}, file("cab2")); }
        const int L = two ? Post : Pre, gt = p.add(L, TGate, true), e = p.add(L, TEq, true), d = p.add(L, TDelay, false), h = p.add(L, TReverb, false);
        const auto fill = [&](int c, const std::function<float(const char*, float)>& q)
        {
            auto* x = p.v[c]; const auto put = [&](int s, int k, float r) { if (s >= 0) x[knobOf(s, k)] = info(p.chain.slot[s].type).k[(size_t) k].norm(r); }; const auto on = [&](int s, float f) { if (s >= 0) x[onOf(s)] = f > 0.5f; };
            on(gt, q("gate_on", 1)); put(gt, 0, q("gate_thr", -62)); put(gt, 1, q("gate_rel", 90)); on(dr, q("drv_on", 0)); put(dr, 0, q("drv_amt", 3)); put(dr, 1, q("drv_tone", 6)); put(dr, 2, q("drv_lvl", 0));
            on(a, q("amp_on", 1)); put(a, 0, q("amp_gain", 0)); put(a, 4, q("amp_lvl", 0)); on(ca, q("cab_on", 0)); put(ca, 4, q("cab_lvl", 0)); put(ca, 2, 20); put(ca, 3, 20000); on(e, q("eq_on", 1)); put(e, 0, q("eq_lo", 60)); put(e, 1, q("eq_bass", 0)); put(e, 2, q("eq_mid", 0)); put(e, 3, q("eq_midf", 750)); put(e, 4, q("eq_treb", 0)); put(e, 5, q("eq_hi", 14000));
            on(d, q("dly_on", 0)); put(d, 0, q("dly_time", 380)); put(d, 2, q("dly_fb", 35)); put(d, 4, q("dly_mix", 25)); on(h, q("hall_on", 0)); put(h, 0, q("hall_size", 1.8f)); put(h, 1, q("hall_damp", 45)); put(h, 2, 0); put(h, 3, q("hall_mix", 20));
            if (two) { const bool A = q("amp_on", 1) > 0.5f, B = q("amp2_on", 0) > 0.5f; x[SplitMode] = A && B ? 0.0f : B ? 3.0f : 2.0f; on(a, 1); if (! A && ! B) on(a, 0); on(b, 1); put(b, 0, q("amp2_gain", 0)); put(b, 4, q("amp2_lvl", 0)); on(cb, q("cab2_on", 0)); put(cb, 4, q("cab2_lvl", 0)); put(cb, 2, 20); put(cb, 3, 20000); const float w = q("amp_width", 60); x[PanA] = -w; x[PanB] = w; x[InvB] = q("amp2_inv", 0); }
            x[SceneLvl] = q("scene_lvl", 0);
        };
        const auto par = [&](const char* id, float def) { const auto c = t.getChildWithProperty("id", id); return c.isValid() ? float(c["value"]) : def; };
        for (int c = 0; c < NumScenes; ++c) fill(c, par); p.scene = juce::jlimit(0, 3, int(par("scene", 0))); p.valid[0] = false; p.valid[p.scene] = true;
        for (const auto x : t.getChildWithName("Szenen")) { const int c = x["nr"]; if (juce::isPositiveAndBelow(c, 4)) { p.valid[c] = true; fill(c, [&](const char* id, float def) { return x.hasProperty(id) ? float(x[id]) : par(id, def); }); } }
        return p;
    }

    static bool isBias(const juce::var& j) { return j["sigPath"].isArray(); }
    // Einstellungen eines BIAS-X-Presets auf eigene Bausteine uebertragen. ampKind: "clean", "crunch", "high", "bass", "acoustic"; namFile: Profil -> Datei
    static float bend(float q, std::initializer_list<float> t) { const int n = (int) t.size() - 1; const float x = juce::jlimit(0.0f, 1.0f, q) * float(n); const int i = std::min(n - 1, int(x)); const auto* a = t.begin(); return a[i] + (a[i + 1] - a[i]) * (x - float(i)); }
    static float dbOf(float a) { return 20 * std::log10(std::max(a, 1e-4f)); }
    // Zehn schmale Baender auf sieben feste: Reglerwerte so loesen, dass die Gesamtkurve an den sieben Mitten stimmt.
    static void fitGraphic(const std::vector<std::array<float, 3>>& bands, float* out)
    {
        const double sr = 48000; const auto mag = [&](const Biquad& b, double f) { const std::complex<double> z = std::polar(1.0, -6.283185307179586 * f / sr); return 20 * std::log10(std::abs((b.b0 + b.b1 * z + b.b2 * z * z) / (1.0 + b.a1 * z + b.a2 * z * z)) + 1e-9); };
        double want[7] {}; for (int k = 0; k < 7; ++k) { out[k] = 0; for (auto& b : bands) { Biquad q; q.set(Biquad::Peak, sr, b[0], b[1], b[2]); want[k] += mag(q, 100 << k); } }
        for (int it = 0; it < 40; ++it) for (int k = 0; k < 7; ++k) { double have = 0; for (int j = 0; j < 7; ++j) { Biquad q; q.set(Biquad::Peak, sr, 100 << j, 1.1, out[j]); have += mag(q, 100 << k); } out[k] = juce::jlimit(-12.0f, 12.0f, out[k] + 0.6f * float(want[k] - have)); }
    }
    // Baukasten-Fuzz: fuenf Typen (Regler 4), Mix (11), Pegel (12) und danach fuenf feste Baender mit je +-12 dB (6 bis 10). Die Kurve der Baender kommt auf den Grafik-EQ.
    static void fuzzModel(const float* q, int lane, bool on, Patch& p)
    {
        const int typ = juce::roundToInt(q[4] * 10); const auto g = [&](int i) { return (q[i] - 0.5f) * 24; }; if (typ > 4) return;
        const float wet = bend(q[11], { 0.0001f, 0.732f, 1, 1, 1 }), level = bend(std::sqrt(q[12]), { -48, -28, -13.6f, 0, 8.6f });
        const double sr = 48000; Biquad b[5]; b[0].set(Biquad::LowShelf, sr, 600, 0.707, g(6)); b[1].set(Biquad::Peak, sr, 100, 1, g(7)); b[2].set(Biquad::Peak, sr, 400, 1.5, g(8)); b[3].set(Biquad::Peak, sr, 2000, 1.5, g(9)); b[4].set(Biquad::HighShelf, sr, 2000, 0.707, g(10));
        const auto mag = [&](const Biquad& c, double f) { const std::complex<double> z = std::polar(1.0, -6.283185307179586 * f / sr); return 20 * std::log10(std::abs((c.b0 + c.b1 * z + c.b2 * z * z) / (1.0 + c.a1 * z + c.a2 * z * z)) + 1e-9); };
        constexpr int N = 29; double want[N] {}, mean = 0; for (int i = 0; i < N; ++i) { const double f = 70 * std::pow(2.0, i * 0.25); for (auto& c : b) want[i] += mag(c, f); } for (int i = 0; i < N; ++i) mean += want[i] / N;
        float out[7] {}; double off = mean, best = 1e9; float keep[7] {}; double keepOff = mean;
        for (int it = 0; it < 120; ++it)   // Gauss-Seidel auf dem dichten Raster, Rest geht in den Pegel
        {
            double have[N] {}; Biquad c; for (int k = 0; k < 7; ++k) { c.set(Biquad::Peak, sr, 100 << k, 1.1, out[k]); for (int i = 0; i < N; ++i) have[i] += mag(c, 70 * std::pow(2.0, i * 0.25)); }
            double e = 0, m = 0; for (int i = 0; i < N; ++i) { const double d = want[i] - have[i] - off; e += d * d; m += d / N; } if (e < best) { best = e; keepOff = off; std::copy(out, out + 7, keep); } off += 0.5 * m;
            for (int k = 0; k < 7; ++k) { double d = 0, w = 0; for (int i = 0; i < N; ++i) { const double x = i * 0.25 - std::log2((100 << k) / 70.0), h = std::exp(-x * x * 3); d += h * (want[i] - have[i] - off); w += h; } out[k] = juce::jlimit(-12.0f, 12.0f, out[k] + 0.5f * float(d / w)); }
        }
        const bool flat = std::all_of(keep, keep + 7, [](float x) { return std::abs(x) < 0.3f; }); const float total = level + dbOf(wet) + (flat ? float(keepOff) : 0.0f);
        p.add(lane, TFuzz, on, { q[2] * 10, 5, juce::jlimit(-18.0f, 18.0f, total), 0, 0, float(typ + 1), juce::jlimit(0.0f, 100.0f, 50 * (1 - q[11]) / std::max(0.05f, wet)) });
        const int fuzz = p.last; if (! flat) p.add(lane, TGraphic, on, { keep[0], keep[1], keep[2], keep[3], keep[4], keep[5], keep[6], juce::jlimit(-18.0f, 18.0f, float(keepOff) + total - juce::jlimit(-18.0f, 18.0f, total)) }); p.last = fuzz;
    }
    // irFile: Pfad im Preset -> eigene Datei. Die Umrechnungen stammen aus Messungen jedes einzelnen Bausteins.
    static Patch fromBias(const juce::var& j, const std::function<juce::String(const juce::String&)>& ampKind, const std::function<juce::String(const juce::String&)>& namFile, const std::function<juce::String(const juce::String&)>& irFile)
    {
        Patch p; p.name = j["name"].toString().trim(); p.bpm = j["bpm"]; int kind = 2; 
        const auto kindOf = [&](const juce::String& id) { const auto k = ampKind(id); return k == "clean" ? 1 : k == "high" ? 4 : k == "bass" ? 5 : k == "acoustic" ? 6 : 2; };
        std::function<void(const juce::var&, int)> block = [&](const juce::var& b, int lane)
        {
            p.last = -1; const auto id = b["dspId"].toString(); const bool on = b["active"]; float q[40] {}; if (auto* a = b["param"].getArray()) for (auto& x : *a) { const int i = x["id"]; if (juce::isPositiveAndBelow(i, 40)) q[i] = float(x["value"]); }
            const auto pct = [&](int i) { return q[i] * 100; }; const auto ten = [&](int i) { return q[i] * 10; }; const auto eqv = [&](int i) { return (q[i] - 0.5f) * 24; }; const auto lvl = [&](int i) { return (q[i] - 0.5f) * 24; }; const auto ms = [&](int i) { return 30 + q[i] * 970; }; const auto hz = [&](int i, float lo, float hi) { return lo * std::pow(hi / lo, q[i]); };
            const auto lawDb = [&](int voice, int i) { return juce::jlimit(-18.0f, 18.0f, pedalVoices[voice].masterLaw * dbOf(2 * q[i])); };
            // Echozeit: 0..12 waehlt im Songtempo einen Notenwert, sonst 20 bis 1000 ms
            const auto takt = [&](int i, bool sync) { static const float t[] { 13, 6, 12, 11, 5, 10, 3, 2, 4, 8, 1, 9, 7 }; return sync ? t[juce::jlimit(0, 12, juce::roundToInt(q[i] * 12))] : 0.0f; }; const auto zeit = [&](int i) { return 20 + 980 * q[i]; };
            const auto genau = [&](float thr, float ratio, float at, float re, float mixed, float level) { p.add(lane, TComp, on, { 4, at, re, mixed, juce::jlimit(-30.0f, 36.0f, level), 1, juce::jlimit(-70.0f, 0.0f, thr), juce::jlimit(1.0f, 20.0f, ratio) }); };
            const auto is = [&](std::initializer_list<const char*> l) { for (auto* x : l) if (id == x) return true; return false; };
            // Restlicher Pegelunterschied je Regler, aus dem Vergleich mit dem Original (siehe Angleich.h)
            const auto fix = [&](const juce::String& key) { for (auto& e : levelFix) if (key.equalsIgnoreCase(e.id) && p.last >= 0) { const int ty = p.chain.slot[p.last].type; int kn = trimKnob(ty); if (kn < 0) for (int i = 0; i < (int) info(ty).k.size(); ++i) if (juce::String(info(ty).k[(size_t) i].name) == "Pegel") kn = i; if (kn < 0) break; float d = e.base; for (auto& a : e.at) if (a.param >= 0) d += bend(q[a.param], { a.y[0], a.y[1], a.y[2], a.y[3], a.y[4] }); const auto& sp = info(ty).k[(size_t) kn]; for (auto& x : p.v) { auto& y = x[knobOf(p.last, kn)]; y = sp.norm(juce::jlimit(sp.lo, sp.hi, sp.value(y) + d)); } break; } };
            if (id == "Splitter")
            {
                p.chain.split = true; const bool byFreq = q[0] > 0.5f; bool offA = false, offB = false, started = false;
                if (auto* a = b["sigPath"].getArray()) for (auto& part : *a)
                {
                    // Gemeinsame Effekte vor den Wegen kommen in den Hauptweg, spaetere in beide Wege.
                    if (part["type"].toString() == "middleFx") { if (auto* fx = part["Fx"].getArray()) for (auto& f : *fx) { if (started) { block(f, LaneA); block(f, LaneB); } else block(f, Pre); } continue; }
                    if (auto* w = part["sigPaths"].getArray()) for (int k = 0; k < juce::jmin(2, w->size()); ++k)
                    {
                        const auto& path = (*w)[k]; if (path.hasProperty("enabled") && ! bool(path["enabled"])) (k ? offB : offA) = true;
                        if (auto* fx = path["Fx"].getArray()) for (auto& f : *fx) { started = true; block(f, k ? LaneB : LaneA); }
                    }
                }
                for (auto& x : p.v) { x[SplitMode] = offA && ! offB ? 3.0f : offB && ! offA ? 2.0f : byFreq ? 1.0f : 0.0f; x[SplitFreq] = hz(2, 80, 4000); }
                return;
            }
            if (id == "Mixer") { if (auto* c = b["channels"].getArray()) for (int k = 0; k < juce::jmin(2, c->size()); ++k) for (auto& x : p.v) { const float g = float((*c)[k]["gain"]), pan = float((*c)[k]["pan"]); x[k ? MixB : MixA] = juce::jlimit(-40.0f, 12.0f, g < 0.02f ? -40.0f : 40 * std::log10(g / 0.76f)); x[k ? PanB : PanA] = (pan - 0.5f) * 200; } return; }
            if (id == "BiasOneAmp") for (int v = 0; v < NumAmpVoices; ++v) if (b["ampId"].toString().equalsIgnoreCase(ampVoiceIds[v]))
            {
                // Kanalschalter des Vorbilds fuehren zu einem eigenen Klang
                const juce::String roles(ampRoles[v]); juce::String sw; const int own = v; for (int i = 0; i < roles.length(); ++i) if (roles[i] == 'x') sw << (q[i] > 0.55f ? "1" : "0"); const juce::String nm(ampVoices[v].name); const char* to = nm == "Ecstasy 100" ? (sw[0] == '1' ? "Ecstasy Blau" : sw[1] == '1' ? "Ecstasy Rot" : nullptr) : nm == "Tone Star Lead" && sw[0] == '1' ? "Tone Star Boost" : nm == "Jazz Clean" && sw[0] == '1' ? "Jazz Dist" : nm == "Dumbel 50" && sw[0] == '1' ? "Dumbel Lead" : nullptr; if (to) for (int w = 0; w < NumAmpVoices; ++w) if (juce::String(ampVoices[w].name) == to) v = w; const float soft = nm == "Dumbel 50" && sw[2] == '1' ? -4.5f : 0.0f;
                // Jeder Amp hat seine eigene Reglerreihenfolge: g Gain, h zweiter Gain, b m n t p r Klang, v Volume
                float k[6] { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f }, second = soft, res = 0, mid2 = 0; const auto& V = ampVoices[v];
                for (int i = 0; const char c = ampRoles[v][i]; ++i) { const float x = juce::jlimit(0.0f, 1.0f, q[i]); if (c == 'g') k[0] = x; else if (c == 'b') k[1] = x; else if (c == 'm') k[2] = x; else if (c == 't') k[3] = x; else if (c == 'p') k[4] = x; else if (c == 'v') k[5] = x; else if (c == 'h') second += VoiceEngine::swing(x, V.second[0], V.second[1]); else if (c == 'r') res = x - 0.5f; else if (c == 'n') mid2 = x - 0.5f; }
                // Lo-Fi Box: der Hoehenregler wirkt im Vorbild oberhalb der Mitte kaum noch, die Daempfung erst ab einem Viertel
                if (nm == "Lo-Fi Box") { if (k[4] > 0.6f) k[4] = 0.6f + 0.06f * (k[4] - 0.6f); if (k[3] < 0.2f) k[3] = 0.2f - 0.2f * (0.2f - k[3]); }
                if (second != 0) { const float want = VoiceEngine::table(V.gain, k[0], true) + second; float best = 1e9f; for (int i = 0; i <= 200; ++i) { const float e = std::abs(VoiceEngine::table(V.gain, i / 200.0f, true) - want); if (e < best) { best = e; k[0] = i / 200.0f; } } }
                k[1] = juce::jlimit(0.0f, 1.0f, k[1] + 0.5f * res); k[2] = juce::jlimit(0.0f, 1.0f, k[2] + 0.5f * mid2); kind = kindOf(b["ampId"].toString()); p.add(lane, TTube, on, { k[0] * 10, k[1] * 10, k[2] * 10, k[3] * 10, k[4] * 10, k[5] * 10, float(7 + v), 0 }); fix(ampVoiceIds[own]); return;
            }
            if (id == "BiasOneAmp") { const int k = kindOf(b["ampId"].toString()); kind = k; p.add(lane, TTube, on, { ten(0), ten(3), ten(2), ten(1), ten(5), 2 + q[4] * 5, float(k), 0 }); return; }
            if (id == "native.VAModel.NAM") { const auto f = namFile(b["fxConfig"]["profileId"].toString()); if (f.isNotEmpty()) p.add(lane, TNam, on, {}, f); else { p.add(lane, TTube, on, { 6, 5, 5, 5, 5, 4, 4, 0 }); ++p.skipped; } kind = 4; return; }
            if (id == "MetalPackCab")
            {
                // Zwei Mikrofone, je eingebaute Box oder eigener Impuls; das lautere bestimmt den Klang.
                const bool second = q[5] > 0.5f ? true : q[11] > 0.5f ? false : q[10] + (q[19] - 0.5f) > q[1] + 0.02f; const auto ir = [&](int m) { return q[m ? 24 : 20] > 0.5f ? irFile(b["fxConfig"][m ? "mic1IRPath" : "mic0IRPath"].toString()) : juce::String(); }; auto f = ir(second); if (f.isEmpty() && q[second ? 11 : 5] > 0.5f) f = ir(! second);
                const int cid = juce::roundToInt(q[0] * 1000); int box = NumBoxVoices - 1; for (int i = 0; i < NumBoxVoices; ++i) if (boxIds[i] == cid) box = i; p.add(lane, TCab, on, { float(6 + box), 5, 20, 20000, 0 }, f); return;
            }
            if (id.startsWithIgnoreCase("NoiseGate")) p.add(lane, TGate, on, { -80 + q[0] * 45, 20 + q[id == "NoiseGate" ? 2 : 1] * 400, 0 });
            else if (id == "NoiseFilter") p.add(lane, TGate, on, { -75 + q[0] * 35, 120, 0 });
            else if (id == "KeeleyComp") { const float in = 24 * q[3], sl = 0.8f * juce::jlimit(0.0f, 1.0f, (0.75f - q[2]) / 0.4f); genau(-35.4f + 24 * q[0] - in, 1 / (1 - sl), 12, 220, 100, in - 1.6f + bend(q[1], { -80, -30.6f, -13.2f, 1.3f, 15.8f })); }
            else if (id == "RedComp") { const float in = bend(q[1], { 0, 0, 10, 19, 25 }); genau(-28 - in, 20, 60, 400, 100, in + bend(q[0], { -16, -8, 0, 7, 15 }) - 1); }
            else if (id == "AdvComp") { const float in = bend(q[0], { -11, -7, 0, 9, 19 }); genau(-6 - 24 * q[1] - in, 4, 1 + q[3] * 60, 50 + q[4] * 600, pct(6), in + bend(q[5], { -9, -6, 1, 9, 19 }) - 1.5f); }
            else if (id == "ThreeBandComp") genau(-26, 3, 15, 200, 100, 2);
            else if (id == "TS9") p.add(lane, TDrive, on, { ten(0), ten(1), lawDb(0, 2), 3 }); else if (id == "KlonCentaur") p.add(lane, TDrive, on, { ten(0), ten(1), lawDb(1, 2), 4 }); else if (id == "FulltoneOCD") p.add(lane, TDrive, on, { ten(2), ten(1), lawDb(2, 0), 5 }); else if (id == "BKTubeDriver") p.add(lane, TDrive, on, { ten(3), ten(1), lawDb(3, 0), 6 });
            else if (id == "DsOne") p.add(lane, TDist, on, { ten(2), 0, 0, eqv(1), lawDb(4, 0), 1 }); else if (id == "Distortion") p.add(lane, TDist, on, { ten(5), eqv(3), eqv(1), eqv(0), lawDb(5, 4), 2 });
            else if (id == "HarmonixBigMuff") p.add(lane, TFuzz, on, { ten(2), ten(1), lawDb(6, 0), 0, 1 }); else if (id == "Fuzz") p.add(lane, TFuzz, on, { ten(1), 5, lawDb(7, 0), 0, 2 }); else if (id == "FuzzFactory") p.add(lane, TFuzz, on, { ten(1), ten(2), juce::jlimit(-18.0f, 18.0f, bend(q[0], { -60, -39.2f, -24.7f, -13.3f, -2.6f }) + 15.6f), 0, 3, 0, 100 * (1 - q[3]), ten(4) }); else if (id == "FuzzModeler") { if (q[5] > 0.9f) fuzzModel(q, lane, on, p); }
            else if (id == "Booster") p.add(lane, TBoost, on, { 2 + 24 * (q[2] - 0.61f) + bend(q[3], { -26, -1, 1, 6, 13 }), eqv(1), eqv(0), 0 }); else if (id == "SparkBooster") p.add(lane, TBoost, on, { 5 + bend(q[0], { -25, -8, -1, 4, 9 }) + 24 * (q[1] - 0.68f), eqv(4), eqv(3), 0 }); else if (id == "TrebleBooster") p.add(lane, TBoost, on, { 8.5f + 32 * std::log10(std::max(0.05f, q[0] / 0.55f)), 0, 0, 1 });
            else if (id == "EQ6") p.add(lane, TGraphic, on, { eqv(0), eqv(1), eqv(2), eqv(3), eqv(4), eqv(5), 0, juce::jlimit(-18.0f, 18.0f, (q[6] - 0.5f) * 30) });
            else if (id == "EQ10")
            {
                std::vector<std::array<float, 3>> bands; for (int i = 0; i < 10; ++i) { const float g = q[i] > 0.5f ? (q[i] - 0.5f) * 30 : (q[i] - 0.5f) * 24; if (std::abs(g) > 0.3f) bands.push_back({ 31.25f * float(1 << i), q[i] > 0.5f ? 0.9f : 1.6f, g }); } float g[7]; fitGraphic(bands, g); p.add(lane, TGraphic, on, { g[0], g[1], g[2], g[3], g[4], g[5], g[6], eqv(10) });
                const float lo = 20 * std::pow(15.0f, q[11]), hi = 6000 * std::pow(3.4f, q[12]); if (lo > 45 || hi < 15000) p.add(lane, TEq, on, { lo < 45 ? 20 : lo, 0, 0, 750, 0, hi > 15000 ? 20000 : hi, 0 });
            }
            else if (id == "EQ4") p.add(lane, TEq, on, { 20, eqv(0), eqv(1), 750, eqv(2), 20000, 0 });
            else if (id == "CryWah") p.add(lane, TWah, on, { pct(0), 4.5f, 0, 6, 2.5f, 100, 1, 0 });
            else if (id == "WahHD")      // Filterart, Bereich (je in Tausendsteln), Betriebsart: Pedal, LFO oder Auto
            {
                const int art = juce::roundToInt(q[0] * 1000), typ = juce::roundToInt(q[1] * 1000), mode = q[7] < 0.45f ? 0 : q[7] < 0.9f ? 2 : 1; const float reso = 1 + 9 * q[2], tempo = mode == 2 ? bend(q[9], { 0.4f, 0.82f, 1.46f, 2.47f, 4 }) : 2.5f;
                p.add(lane, TWah, on, { pct(8), reso, float(mode), mode == 2 ? 5.5f : ten(10), tempo, pct(11), float(art == 1 ? 8 : art == 2 ? 9 : 2 + juce::jlimit(0, 5, typ)), juce::jlimit(-30.0f, 30.0f, 13 * (q[5] - 0.3f)) });
            }
            else if (id == "AutoWah01") p.add(lane, TWah, on, { pct(2), 5.5f, 2, juce::jmin(10.0f, q[1] * (10.8f - 2 * q[2])), juce::jmax(0.1f, bend(q[0], { 0.1f, 0.66f, 1.55f, 2.9f, 5 })), pct(3), 12, 0 });
            else if (id == "MuTronIII") p.add(lane, TWah, on, { q[3] > 0.55f ? 100.0f : 0.0f, 1 + 9 * q[1], q[4] > 0.45f ? 3.0f : 1.0f, ten(2), 0.25f, 100, float(q[0] < 0.35f ? 10 : 11), 0 });
            else if (id == "ChorusStereo") p.add(lane, TChorus, on, { juce::jmax(0.05f, hz(4, 0.03f, 0.3f)), (1 + 1.9f * q[2]) * 33.3f, juce::jmin(100.0f, 22 * std::pow(4.6f, q[0])), 100, 3 }); else if (id == "SmallClone") p.add(lane, TChorus, on, { hz(0, 0.5f, 4.7f), q[1] > 0.6f ? 62.0f : 34.0f, 95, 100, 2 }); else if (id == "CE1") p.add(lane, TChorus, on, { q[4] > 0.6f ? 0.3f + q[2] * 0.6f : hz(3, 0.8f, 7), 30 + pct(2) * 0.5f, 35 + 50 * q[1], 100, 2 }); else if (id == "StereoChorusRack") p.add(lane, TChorus, on, { hz(0, 0.15f, 5), pct(1), pct(15), 100, 0 });
            else if (id == "Vibrato01") p.add(lane, TChorus, on, { hz(0, 0.5f, 8), pct(1), 100, 0, 1 }); else if (id == "VHSModulator") p.add(lane, TChorus, on, { 0.6f, pct(0), pct(2), 60, 1 });
            else if (id == "Flanger") p.add(lane, TFlanger, on, { hz(0, 0.07f, 6), pct(2), 0, juce::jmin(100.0f, 70 * q[1]) }); else if (id == "EVH117") p.add(lane, TFlanger, on, { hz(2, 0.05f, 4), pct(1), q[3] * 85, 50 }); else if (id == "FlangerPro") p.add(lane, TFlanger, on, { hz(0, 0.05f, 4), pct(1), q[3] * 85, 50 });
            else if (id == "PhaserPro")      // zehn Stufen in zwei Lagen; ganz ohne Rueckfuehrung mischt das Vorbild weniger Effekt bei
            {
                const bool high = q[3] > 0.55f; const float lo = high ? bend(q[1], { 7835, 6961, 6110, 5319, 4555 }) / 9261 : bend(q[1], { 2670, 2048, 1460, 910, 394 }) / 3746;
                p.add(lane, TPhaser, on, { std::exp(bend(q[0], { std::log(0.0655f), std::log(0.3364f), std::log(0.997f), std::log(3.35f), std::log(9.736f) })), 100 * (1 - lo), q[2] < 0.01f ? 0.0f : (high ? 90.0f : 60.0f) * q[2], q[2] < 0.01f ? 20.0f : 50.0f, 0, 0, high ? 2.0f : 1.0f, 50 });
            }
            else if (id == "OrangePhaser") p.add(lane, TPhaser, on, { 0.1f + 4.9f * q[1], 100 * (1 - bend(q[0], { 2703, 1089, 607, 453, 400 }) / 3800), 10, 57, 0, 0, 3, 50 });
            else if (id == "MoogMF103Phaser")      // 0 Weite, 1 Tempobereich, 2 Tempo, 3 Aussteuerung, 4 Ausgang, 5 Lage, 6 Stufen, 7 Resonanz
            {
                const float hi = bend(q[5], { 6185, 5540, 4922, 4320, 3746 }), width = bend(q[0], { 1203, 1895, 2553, 3170, 3756 }) * (1.063f - 0.171f * q[5]), hz = bend(q[2], { 0.01f, 0.3006f, 0.7491f, 1.4391f, 2.4956f }) * (q[1] > 0.45f ? 100 : 1); const bool fast = hz > 7.9f, twelve = q[6] > 0.6f;
                p.add(lane, TPhaser, on, { fast ? hz / 40 : juce::jmax(0.05f, hz), 100 * width / hi, 25.5f + 57.5f * q[7], 26.2f, 0, juce::jlimit(-30.0f, 30.0f, 48 * (q[4] - 0.4f) + bend(q[3], { -2, 1.8f, 5.7f, 9.4f, 12.5f })), (twelve ? 5.0f : 4.0f) + (fast ? 2 : 0), 50 + 50 * std::log2(hi / 4182) });
            }
            else if (id == "UniVibe") p.add(lane, TPhaser, on, { hz(0, 0.5f, 7), pct(2), 10, q[1] > 0.5f ? 50.0f : 100.0f, 3 });
            else if (id == "Tremulator") p.add(lane, TTrem, on, { bend(q[1], { 1.0f, 2.66f, 5.3f, 10.6f, 15 }), 100 * 4.6f * q[0] / (1 + 4.6f * q[0]), 0, 0, 0, -10 + dbOf(1 + 4.6f * q[0]) }); else if (id == "TremoloStereo") p.add(lane, TTrem, on, { hz(2, 1, 12), pct(0), q[1] > 0.6f ? 1.0f : 0.0f, 1, 0 }); else if (id == "RotaryRack") p.add(lane, TRotary, on, { q[0] > 0.5f ? 1.0f : 0.0f, 60, 100 });
            else if (id == "Octaver") p.add(lane, TPitch, on, { -12, 100 * std::pow(q[1], 1.65f), 12, 60 * std::pow(q[2], 1.65f), 100 * std::pow(q[0], 1.65f), 100, 0, 1 }); else if (id == "POG2PolyOctaver")
            {
                // 0 Original, 1..4 Stimmen (-2, -1, +1, +2), 5 Weg des Originals, 6 Resonanz (nicht nachgebildet), 7 Attack (hebt dabei den Pegel an), 8 Filter, 9 Verstimmung
                static const float of[] { 9.0f, 2.5f, 8.4f, 7.1f }; const float up = bend(q[7], { 0, 1.1f, 3, 5.1f, 7.1f, 8.8f, 10.9f, 12.6f, 14, 15.8f, 17.5f }), cut = q[7] < 0.01f ? -10.0f : 0.0f; const auto lv = [&](int i, float o) { return q[i] < 0.004f ? -40.0f : juce::jlimit(-39.0f, 30.0f, dbOf(q[i]) + o); };
                p.add(lane, TPoly, on, { lv(1, of[0] + up + cut), lv(2, of[1] + up + cut), lv(3, of[2] + up + cut), lv(4, of[3] + up + cut), lv(0, q[5] < 0.17f ? 0.0f : up), ten(7), ten(9), bend(q[8], { 912, 1650, 2318, 3050, 3698 }) });
            }
            else if (id == "DigitechWhammy")
            {
                // Regler 4 schaltet um: Whammy (nur die verstimmte Stimme, Pedal von 0 bis zum Intervall) oder Harmonie (Pedal zwischen zwei Intervallen, Regler 2 mischt).
                static const float iv[] { 24, 12, 7, 5, 2, -5, -7, -12, -24, -24 }, ha[][2] { { -12, 12 }, { -7, -5 }, { -5, -3 }, { 7, 11 }, { 7, 9 }, { 5, 7 }, { 4, 5 }, { 3, 4 }, { 2, 4 } }; const int n = int(q[0] * 10 + 1e-4f); const bool harm = q[3] > 0.99f;
                const float to = harm ? ha[juce::jlimit(0, 8, n)][0] + (ha[juce::jlimit(0, 8, n)][1] - ha[juce::jlimit(0, 8, n)][0]) * q[2] : iv[juce::jlimit(0, 9, n)] * q[2], full = to >= 0 ? std::max(1.0f, std::ceil(to - 0.001f)) : std::floor(to + 0.001f), wet = harm ? bend(q[1], { 0, 0.117f, 0.297f, 0.575f, 1 }) : 1.0f;
                p.add(lane, TPitch, on, { full, 100 * wet, 0, 0, 100 * (1 - wet), 100 * to / full });
            }
            else if (id == "MoogRingModulator") p.add(lane, TRing, on, { hz(6, 40, 2500), pct(4), pct(0) * 0.3f });
            else if (id == "Delay") p.add(lane, TDelay, on, { zeit(0), takt(0, q[4] > 0.7f), pct(1), juce::jlimit(0.0f, 10.0f, (q[3] - 0.3f) * 14.3f), pct(2), 1, 0 });
            else if (id == "DelayDM3") p.add(lane, TDelay, on, { zeit(0), takt(0, q[3] > 0.4f), pct(2), 1.5f, juce::jmin(100.0f, 125 * std::pow(q[1], 1.8f)), 4, 0 });
            else if (id == "MemoryMan") p.add(lane, TDelay, on, { zeit(5), takt(5, q[6] > 0.6f), pct(2) * 0.8f, 5, juce::jmin(100.0f, 127 * q[0]), 4, pct(4) * 0.05f });
            else if (id == "PingPongDelay") p.add(lane, TDelay, on, { zeit(1), takt(1, q[4] > 0.6f), pct(2), 9, pct(3) * 0.6f, 0, 0 }); else if (id == "ReverseDelay") p.add(lane, TDelay, on, { zeit(3), takt(3, q[4] > 0.4f), pct(1), 2 + ten(2), juce::jmin(100.0f, 127 * q[0]), 3, 0 });
            else if (id == "Echoplex") p.add(lane, TDelay, on, { zeit(3), takt(3, q[7] > 0.6f), 7 + 50 * q[1], 10 - 3 * q[4], juce::jmin(100.0f, 100 * db(-19 + 36 * (q[0] - 0.44f) + dbOf(2 * q[2]))), 2, 3 }); else if (id == "DelayEchoTape")
            {
                static const float t[] { 13, 13, 6, 6, 12, 12, 11, 5, 5, 10, 10, 3, 2 }; const float lv = -14.2f + 30 * (q[0] - 0.47f) + dbOf(q[12] / 0.73f) + bend(q[5], { -2.5f, -1.5f, 0, 2.5f, 6.5f }) + bend(q[2], { 2.5f, 1.5f, 0.5f, -0.5f, -3 });
                static const int twice[] { 0, 7, 1, 8, 9, 2, 5, 0, 0, 0, 4, 3, 10, 6 };   // doppelter Notenwert, 0 = in ms
                // Tonkopf-Wahl: Abstaende 1, 2 und 4; der Regler zaehlt in Tausendsteln. Jeder Kopf ist ein Echo, nur der hinterste wiederholt.
                static const int heads[] { 1, 2, 4, 5, 3, 6, 7 }; const int set = heads[juce::isPositiveAndBelow(juce::roundToInt(q[3] * 1000), 7) ? juce::roundToInt(q[3] * 1000) : 0], last = set >= 4 ? 4 : set >= 2 ? 2 : 1;
                const float fb = bend(q[11], { 0, 0.47f, 0.65f, 0.8f, 0.92f }); float ms = 69 + 197 * q[13]; int note = q[7] > 0.6f ? (int) t[juce::jlimit(0, 12, (int) std::ceil(q[13] * 12 - 0.001f))] : 0;
                for (int h = 1; h <= last; h *= 2) { if (set & h) p.add(lane, TDelay, on, { ms * float(h), float(note), h == last ? 100 * fb : 0.0f, 6.5f, juce::jmin(100.0f, 100 * db(lv + (h == last && (set & (h / 2)) ? dbOf(1 + fb) : 0.0f))), 2, 5, h == last ? 30 * (q[6] - 0.5f) : 0.0f }); if (note != 0 && twice[note] == 0) ms = float(60000 / juce::jlimit(30.0, 300.0, double(p.bpm))) * (note == 8 ? 1.5f : 4.0f / 3) / float(h); note = twice[note]; }
            }
            else if (is({ "PitchHazeDelay", "DelayHarmonizer", "MegaTapDelay", "TimeModeler", "EchorecDelay" })) { p.add(lane, TDelay, on, { 380, 0, 40, 5, 25, 0, 0 }); ++p.skipped; }
            else if (id == "DigitalReverb") p.add(lane, TReverb, on, { (q[3] > 0.4f && q[3] < 0.65f ? 1.0f : 0.76f) * bend(q[2], { 3.0f, 3.5f, 4.2f, 5.2f, 6.2f }), bend(q[1], { 80, 55, 39, 33, 29 }), 4, pct(0), 1, 40 });
            else if (id == "63Spring") p.add(lane, TReverb, on, { bend(q[0], { 2.8f, 3.2f, 3.8f, 4.8f, 6.0f }), 20 + 10 * q[3] - 10 * (q[4] - 0.5f), 3, 100 * db(-22.9f + bend(q[1], { -6, 2.3f, 6.4f, 8, 8 }) + 5 * (q[2] - 0.45f) + 9 * (q[4] - 0.7f) + 9.9f), 3, 130 + 200 * q[2] });
            else if (id == "AmbientReverb") p.add(lane, TReverb, on, { bend(q[2], { 2.3f, 2.6f, 2.95f, 3.4f, 4.1f }), bend(q[1], { 75, 20, 6, 2, 0 }), 4, juce::jmin(100.0f, pct(0) * 1.35f), 1, 90 });
            else if (id == "DualSpring") p.add(lane, TReverb, on, { 2.8f, 25, 5, pct(0) * 0.7f, 3, 180 }); else if (id == "ReverbProRack") p.add(lane, TReverb, on, { 0.7f + q[6] * 4.4f, (1 - q[7]) * 45, q[2] * 170, pct(14) * 0.4f, 2, 60 });
            else if (id == "OverDrivenResonance") p.add(lane, TReverb, on, { bend(q[0], { 2.8f, 3.6f, 4.3f, 5.4f, 6.2f }), 28, 6, juce::jmin(100.0f, 85 * q[3] * db(24 * (q[4] - 0.3f))), 3, 200 });
            else ++p.skipped;
            fix(id);
        };
        bool after = false; if (auto* a = j["sigPath"].getArray()) for (auto& b : *a) { const auto id = b["dspId"].toString(); block(b, after ? Post : Pre); if (id == "Splitter") after = true; }
        for (auto& x : p.v) if (p.chain.split && x[MixA] <= -39 && x[MixB] <= -39) x[MixA] = 0;
        return p;
    }
};
} // namespace gk
