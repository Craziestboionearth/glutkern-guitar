#include "Griffbrett.h"
#include "PluginProcessor.h"
using namespace juce;

namespace griffbrett
{
static const int natural[] { 0, 2, 4, 5, 7, 9, 11 };
static int mod(int a, int b) { return ((a % b) + b) % b; }

const std::vector<Kind>& scales()
{
    static const std::vector<Kind> s {
        { "Moll-Pentatonik", "1 b3 4 5 b7" }, { "Dur-Pentatonik", "1 2 3 5 6" }, { "Blues, Moll", "1 b3 4 b5 5 b7" }, { "Blues, Dur", "1 2 b3 3 5 6" },
        { "Dur", "1 2 3 4 5 6 7" }, { "Moll", "1 2 b3 4 5 b6 b7" }, { "Harmonisch Moll", "1 2 b3 4 5 b6 7" }, { "Melodisch Moll", "1 2 b3 4 5 6 7" },
        { "Dorisch", "1 2 b3 4 5 6 b7" }, { "Phrygisch", "1 b2 b3 4 5 b6 b7" }, { "Lydisch", "1 2 3 #4 5 6 7" }, { "Mixolydisch", "1 2 3 4 5 6 b7" }, { "Lokrisch", "1 b2 b3 4 b5 b6 b7" },
        { "Phrygisch Dur", "1 b2 3 4 5 b6 b7" }, { "Ungarisch Moll", "1 2 b3 #4 5 b6 7" }, { "Ganzton", "1 2 3 #4 #5 b7" }, { "Vermindert", "1 2 b3 4 b5 b6 6 7" } };
    return s;
}
const std::vector<Kind>& chords()
{
    static const std::vector<Kind> c {
        { "", "1 3 5" }, { "m", "1 b3 5" }, { "5", "1 5" }, { "7", "1 3 5 b7" }, { "maj7", "1 3 5 7" }, { "m7", "1 b3 5 b7" }, { "sus2", "1 2 5" }, { "sus4", "1 4 5" }, { "dim", "1 b3 b5" }, { "aug", "1 3 #5" },
        { "m7b5", "1 b3 b5 b7" }, { "dim7", "1 b3 b5 bb7" }, { "6", "1 3 5 6" }, { "m6", "1 b3 5 6" }, { "add9", "1 3 5 9" }, { "9", "1 3 5 b7 9" }, { "maj9", "1 3 5 7 9" }, { "m9", "1 b3 5 b7 9" }, { "7#9", "1 3 5 b7 #9" }, { "7sus4", "1 4 5 b7" } };
    return c;
}
String chordLabel(int c) { static const char* n[] { "Dur", "Moll", "Powerchord" }; return c < 3 ? T(n[c]) : String(chords()[(size_t) c].name); }
std::vector<Tone> tonesOf(const char* list)
{
    std::vector<Tone> r; for (auto& t : StringArray::fromTokens(list, " ", "")) { int acc = 0, i = 0; for (; t[i] == 'b' || t[i] == '#'; ++i) acc += t[i] == '#' ? 1 : -1; const int step = t.substring(i).getIntValue() - 1; r.push_back({ natural[step % 7] + 12 * (step / 7) + acc, step, acc }); } return r;
}
String degree(const Tone& t) { return String::repeatedString(t.acc < 0 ? "b" : "#", std::abs(t.acc)) + String(t.step + 1); }

String Spelling::name(const Tone& t) const
{
    static const char* N[] { "C", "D", "E", "F", "G", "A", "H" }; const int l = (letter + t.step) % 7, pc = mod(natural[letter] + acc + t.semi, 12); int a = mod(pc - natural[l] + 6, 12) - 6;
    if (l == 6 && a == -1) return "Bb";      // auch im Deutschen eindeutig, wo B sonst leicht H meint
    if (std::abs(a) < 2) return T(N[l]) + (a < 0 ? "b" : a > 0 ? "#" : "");
    static const int plain[] { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 }; const int q = plain[pc]; return T(N[q]) + (natural[q] == pc ? "" : "#");      // Doppelkreuz und Doppel-b liest beim Spielen niemand
}
Spelling spell(int root, const std::vector<Tone>& ts)
{
    Spelling best; int least = 1000; for (int l = 0; l < 7; ++l) for (int a : { 0, 1, -1 }) if (mod(natural[l] + a - root, 12) == 0)
    {
        int cost = 0; for (auto& t : ts) { const int d = std::abs(mod(natural[l] + a + t.semi - natural[(l + t.step) % 7] + 6, 12) - 6); cost += d < 2 ? 2 * d : 20; } cost += a < 0 ? 1 : 0; if (cost < least) { least = cost; best = { l, a }; }
    }
    return best;
}
std::vector<Triad> triads(int root, int scale)
{
    const char* parent = scale == 0 || scale == 2 ? scales()[5].tones : scale == 1 || scale == 3 ? scales()[4].tones : scales()[(size_t) scale].tones; const auto ts = tonesOf(parent); std::vector<Triad> r; if (ts.size() != 7) return r; const auto sp = spell(root, ts);
    for (size_t i = 0; i < 7; ++i)
    {
        const int a = ts[i].semi, b = mod(ts[(i + 2) % 7].semi - a, 12), c = mod(ts[(i + 4) % 7].semi - a, 12), q = b == 4 && c == 7 ? 0 : b == 3 && c == 7 ? 1 : b == 3 && c == 6 ? 8 : b == 4 && c == 8 ? 9 : -1;
        if (q >= 0) r.push_back({ mod(root + a, 12), q, sp.name(ts[i]) + chords()[(size_t) q].name });
    }
    return r;
}

// ---- Griffe
std::vector<Shape> shapes(const std::vector<int>& tuning, int frets, int root, int chord)
{
    struct Found { Shape s; float score; int bass; }; const auto ts = tonesOf(chords()[(size_t) chord].tones); const int n = (int) tuning.size(); std::array<int, 12> bit; bit.fill(0); int need = 0;
    for (size_t i = 0; i < ts.size(); ++i) { bit[(size_t) mod(root + ts[i].semi, 12)] = 1 << i; if (! (ts.size() > 3 && ts[i].semi == 7)) need |= 1 << i; }      // bei Vierklaengen darf die Quinte fehlen
    const int least = ts.size() == 2 ? 2 : jmax(3, (int) ts.size() - 1), most = ts.size() == 2 ? 3 : 6; std::vector<Found> all;
    for (int base = 0; base <= frets - 3; ++base)      // base 0: Griffe mit Leersaiten. Sonst liegt der Zeigefinger in Bund base
    {
        std::vector<Found> here;
        for (int bass = 0; bass + least <= n; ++bass)
        {
            Found best { {}, -1000, bass }; std::vector<int> f((size_t) n, -1);
            const std::function<void(int, int)> go = [&](int s, int have)
            {
                if (s - bass >= least && (have & need) == need)
                {
                    int lo = 99, hi = 0, open = 0, held = 0; for (int i = bass; i < s; ++i) if (f[(size_t) i] == 0) ++open; else { ++held; lo = jmin(lo, f[(size_t) i]); hi = jmax(hi, f[(size_t) i]); }
                    if (held == 0) lo = 0; if (base == 0 ? open > 0 && hi - lo <= 3 : lo == base)
                    {
                        // Liegen alle Saiten zwischen erster und letzter Stelle des tiefsten Bundes auf oder darueber, reicht dafuer ein Finger (Barre)
                        int first = -1, last = -1, same = 0; for (int i = bass; i < s; ++i) if (f[(size_t) i] == lo && lo > 0) { if (first < 0) first = i; last = i; ++same; } bool bar = same > 1; for (int i = first; bar && i <= last; ++i) bar = f[(size_t) i] > 0; const int fingers = held - (bar ? same - 1 : 0);
                        int jump = 0; for (int i = bass + 1; i < s; ++i) if (f[(size_t) i] > 0 && f[size_t(i - 1)] > 0) jump = jmax(jump, std::abs(f[(size_t) i] - f[size_t(i - 1)]));
                        int thirds = 0; for (int i = bass; i < s; ++i) thirds += bit[(size_t) mod(tuning[(size_t) i] + f[(size_t) i], 12)] == 2; const bool fifth = ts.size() < 4 || (have & 4) != 0;
                        const float score = 2.0f * float(s - bass) - 0.9f * float(fingers) - 0.5f * float(hi - lo) - (jump > 2 ? 1.0f : 0.0f) - 0.6f * float(jmax(0, thirds - 1)) + (fifth ? 0.8f : 0.0f) + (s == n ? 0.3f : 0.0f);
                        if (fingers <= 4 && score > best.score) { best.score = score; best.s = { f, lo, hi }; }
                    }
                }
                if (s >= n || s - bass >= most) return;
                const auto put = [&](int fret) { const int b = bit[(size_t) mod(tuning[(size_t) s] + fret, 12)]; if (b == 0 || (s == bass && b != 1)) return; if (s > bass && tuning[(size_t) s] + fret <= tuning[(size_t) bass] + f[(size_t) bass]) return; f[(size_t) s] = fret; go(s + 1, have | b); f[(size_t) s] = -1; };
                if (base == 0) for (int k = 0; k <= 4; ++k) put(k); else for (int k = base; k <= jmin(frets, base + 3); ++k) put(k);
            };
            go(bass, 0); if (best.score > -1000) here.push_back(std::move(best));
        }
        std::sort(here.begin(), here.end(), [](auto& a, auto& b) { return a.score > b.score; }); if (here.size() > 2) here.resize(2); if (here.size() == 2 && here[1].score < here[0].score - 3) here.pop_back(); std::sort(here.begin(), here.end(), [](auto& a, auto& b) { return a.bass < b.bass; }); for (auto& h : here) all.push_back(std::move(h));
    }
    // Leersaiten-Griffe weglassen, wenn an derselben Stelle ein klar besserer liegt: F als 133211 statt 10321x
    std::vector<Shape> r; for (auto& a : all) { bool worse = false; for (auto& b : all) worse = worse || (a.s.fret != b.s.fret && a.bass == b.bass && std::find(a.s.fret.begin(), a.s.fret.end(), 0) != a.s.fret.end() && std::abs(a.s.low - b.s.low) <= 1 && b.score > a.score + 1.5f); if (! worse) r.push_back(a.s); } return r;
}
std::vector<Place> places(const std::vector<int>& tuning, int frets, int root, int scale, int above, int limit)      // above: um so viel klingt die tiefste Saite hinter dem Bund limit hoeher
{
    std::vector<Place> r; const auto ts = tonesOf(scales()[(size_t) scale].tones); if (tuning.empty()) return r;
    for (int f = 0; f < 12 && f + 3 <= frets; ++f) for (auto& t : ts) if (mod(tuning[0] + f + (f > limit ? above : 0) - root - t.semi, 12) == 0) { r.push_back({ jmax(0, f - 1), f == 0 ? 3 : f + 3 }); break; }      // ein Bund davor und drei danach: so liegt jeder Ton der Leiter unter der Hand
    return r;
}

// ---- Einstellungen
void State::load()
{
    root = 9; scale = 0; chord = 1; pick = at = -1; chordMode = degrees = left = false; listen = true; own.clear(); ++loads;
    const auto t = StringArray::fromTokens(settings::get("griffbrett"), " ", ""); if (t.size() < 8) return; const auto num = [&](int i, int lo, int hi, int d) { const int v = t[i].getIntValue(); return v < lo || v > hi ? d : v; };
    root = num(0, 0, 11, 9); scale = num(1, 0, (int) scales().size() - 1, 0); chord = num(2, 0, (int) chords().size() - 1, 1); chordMode = num(3, 0, 1, 0); at = num(4, -1, 99, -1); degrees = num(5, 0, 1, 0); listen = num(6, 0, 1, 1); left = num(7, 0, 1, 0);
    for (int i = 8; i < t.size(); ++i) own.push_back(jlimit(20, 80, t[i].getIntValue())); if (own.size() < 6 || own.size() > (size_t) gitarre::MaxStrings) own.clear();
}
void State::changed() { String s; for (int v : { root, scale, chord, int(chordMode), at, int(degrees), int(listen), int(left) }) s << v << " "; for (int v : own) s << v << " "; settings::set("griffbrett", s.trim()); }
std::vector<int> State::tuning() const { if (! own.empty()) return own; if (auto* g = p.guitars.active()) return g->tuning; return gitarre::tunings()[0].notes; }
int State::frets() const { auto* g = p.guitars.active(); return g ? g->frets : 22; }
int State::shift() const { return p.transpose(); }
bool State::tuned() const { if (p.tune().mode == 0 || p.tuneResting()) return false; const auto t = tuning(); bool e = t.size() == 6; for (int i = 0; e && i < 6; ++i) e = t[(size_t) i] == GlutkernProcessor::playedNote(i); return e; }
int State::extra(int str, int fret) const { if (! tuned()) return 0; const auto t = p.tune(); return t.all() + (str == 0 && (chordMode || fret <= t.limit) ? t.low() : 0); }
std::vector<int> State::sounding() const { auto t = tuning(); for (size_t i = 0; i < t.size(); ++i) t[i] += shift() + extra((int) i, 0); return t; }
int State::count() const { const auto t = sounding(); return chordMode ? (int) shapes(t, frets(), root, chord).size() : (int) places(t, frets(), root, scale, tuned() ? -p.tune().low() : 0, p.tune().limit).size(); }
void State::step(int by) { const int n = count() + 1; at = mod(jmin(at, n - 2) + 1 + by, n) - 1; changed(); }
}
