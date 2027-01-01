// Schlagzeug: echte Einzelschlaege (Daten/Schlagzeug) und Grooves als Text. Laeuft auf der Uhr des Metronoms, dadurch immer im selben Takt.
// Im Audio-Thread ohne Speicher und Sperren.
#pragma once
#include "Metronom.h"
#include <memory>

namespace gk
{
enum Drum { DKick, DSnare, DStick, DHat, DHalf, DOpen, DPedal, DRide, DBell, DCrash, DTom1, DTom2, NumDrums };

// Ein Schlagzeug-Set: je Instrument bis zu drei Lautstaerken, je Lautstaerke mehrere Aufnahmen im Wechsel
struct DrumKit
{
    struct Hit { std::vector<float> ch[2]; }; std::vector<Hit> hit[NumDrums][3]; double sr = 0; int number = 0;
    static constexpr int Num = 3; static std::shared_ptr<const DrumKit> load(int kit, double sampleRate);     // Nachrichten-Thread; gleiche Sets teilen sich alle Instanzen
};

struct Groove
{
    // Zeichen je Schritt: 3 betont, 2 normal, 1 leise, sonst Pause. Kuerzere Zeilen wiederholen sich.
    const char* name; Metronome::Meter meter; int steps; float swing; const char *kick, *snare, *hat, *other; Drum second;     // steps: je Zaehlzeit. hat: Hi-Hat oder was das Becken gerade ersetzt. second: Instrument der Zeile other
    int level(const char* line, int step) const { if (! line || ! *line) return 0; const char c = line[step % len(line)]; return c >= '1' && c <= '3' ? c - '0' : 0; }
    static int len(const char* s) { int n = 0; while (s[n]) ++n; return n; }
    int length() const { int n = meter.beats * steps; for (auto* s : { kick, snare, hat, other }) if (s) n = std::max(n, len(s)); return n; }
};
inline const Groove grooves[] {
    //  Name               Takt     S   Swing  Kick                                Snare                               Becken                              Zweites Instrument
    { "Rock gerade",       { 4, 4 }, 4, 0,     "3.......3.2.....3.....2.3.2.....", "....3.......3...",                 "3.2.3.2.3.2.3.2.",                 "", DOpen },
    { "Hard Rock",         { 4, 4 }, 4, 0,     "3.......3.......",                 "....3.......3...",                 "3.2.3.2.3.2.3.2.",                 "", DOpen },
    { "Rock treibend",     { 4, 4 }, 4, 0,     "3.....2.3.2.....3..2..2.3.2...2.", "....3.......3...",                 "3.2.3.2.3.2.3.2.",                 "..............................2.", DOpen },
    { "Rock Halftime",     { 4, 4 }, 4, 0,     "3.....2.......2.3..2......2.....", "........3.......",                 "3.2.3.2.3.2.3.2.",                 "", DOpen },
    { "Punk",              { 4, 4 }, 4, 0,     "3.....3.3.......3.....3.3.3.....", "....3.......3...",                 "3.2.3.2.3.2.3.2.",                 "", DOpen },
    { "Metal Doublebass",  { 4, 4 }, 4, 0,     "3222322232223222",                 "....3.......3...",                 "3...3...3...3...",                 "", DOpen },
    { "Metal Galopp",      { 4, 4 }, 4, 0,     "3.223.223.223.22",                 "....3.......3...",                 "3...3...3...3...",                 "", DOpen },
    { "Thrash",            { 4, 4 }, 4, 0,     "3...3...3...3...",                 "..3...3...3...3.",                 "3.3.3.3.3.3.3.3.",                 "", DOpen },
    { "Nu Metal",          { 4, 4 }, 4, 0.10f, "3..2..2...3.....3..2..2...3..2..", "....3..1.1..3..1",                 "3.2.3.2.3.2.3.2.",                 "", DOpen },
    { "Hip-Hop",           { 4, 4 }, 4, 0.18f, "3......2..3.....3.2....2..3.....", "....3.......3...",                 "3.2.3.2.3.2.3.21",                 "", DOpen },
    { "Funk",              { 4, 4 }, 4, 0.05f, "3..2......3..2..3..2......32....", "....3..1.1..3..1",                 "3121312131213121",                 "..............................2.", DOpen },
    { "Disco",             { 4, 4 }, 4, 0,     "3...3...3...3...",                 "....3.......3...",                 "3.......3.......",                 "..2...2...2...2.", DOpen },
    { "Reggae",            { 4, 4 }, 4, 0.12f, "........3.......",                 "",                                 "2.1.3.1.2.1.3.1.",                 "........3.......", DStick },
    { "Country",           { 4, 4 }, 4, 0.06f, "3.......3.......",                 "1121113111211131",                 "",                                 "....2.......2...", DPedal },
    { "Ballade",           { 4, 4 }, 4, 0,     "3.....2.3.......3.....2.3.2.....", "",                                 "2.1.2.1.2.1.2.1.",                 "....3.......3...", DStick },
    { "Blues-Shuffle",     { 4, 4 }, 3, 0,     "3.....3.2...",                    "...3.....3..",                     "3.23.23.23.2",                     "", DOpen },
    { "Slow Blues 12/8",   { 4, 4 }, 3, 0,     "3....23.....3....23.2...",         "...3.....3..",                     "322322322322",                     "", DOpen },
    { "Halftime-Shuffle",  { 4, 4 }, 3, 0,     "3....2..2...3.......2..2",         ".1..1.31..1.",                     "3.23.23.23.2",                     "", DOpen },
    { "Swing",             { 4, 4 }, 3, 0,     "1..1..1..1..",                     "",                                 "2..3.22..3.2",                     "...2.....2..", DPedal },
    { "Walzer 3/4",        { 3, 4 }, 4, 0,     "3...........3.....2.....",         "....2...3...",                     "3.2.3.2.3.2.",                     "", DOpen },
    { "Ballade 6/8",       { 6, 8 }, 2, 0,     "3...........3.......2.2.",         "......3.....",                     "3.2.2.3.2.2.",                     "", DOpen },
    { "Rock 5/4",          { 5, 4 }, 4, 0,     "3.....2.....3.......",             "........3.......3...",             "3.2.3.2.3.2.3.2.3.2.",             "", DOpen },
    { "Rock 7/8",          { 7, 8 }, 2, 0,     "3.......3.....",                   "....3.....3...",                   "3.2.3.2.3.2.2.",                   "", DOpen },
};
constexpr int NumGrooves = (int) std::size(grooves);
// Fuer eine fremde Taktart (aus der DAW) den naechsten passenden Groove nehmen; 2/4 spielt jeden 4/4-Groove ueber zwei Takte
inline int fitting(int g, const Metronome::Meter& m) { const auto fits = [&](int i) { return grooves[i].meter.unit == m.unit && grooves[i].meter.beats % m.beats == 0; }; if (fits(g)) return g; for (int i = 0; i < NumGrooves; ++i) if (fits(i)) return i; return g; }

struct Drums : Metronome::Follower
{
    enum Cymbal { ByGroove, HalfOpen, OnRide };
    struct Set { int groove = 0, cymbal = 0, fillEvery = 0; float gain = 0.5f; }; Set set;      // setzt der Audio-Thread vor jedem Stueck
    std::atomic<const DrumKit*> kit { nullptr }; std::atomic<int> step { -1 }, playing { 0 }; std::atomic<bool> fillWanted { false }, filling { false }; bool on = false; int shift = 0; bool counted = false; double total = 0;       // step: Anzeige, Stelle im Groove. shift: Versatz der Taktnummer, wenn ein Loop oder die DAW zaehlt (counted, total: deren Zaehlzeiten am Blockanfang)
    std::function<void(int drum, int level, juce::int64 at)> probe; juce::int64 clock = 0;       // nur fuer Tests

    void prepare(double rate) { sr = rate; for (auto& v : voice) v = {}; gain.reset(sr, 0.02); gain.setCurrentAndTargetValue(set.gain); live = false; kit = nullptr; step = -1; }
    bool ringing() const { for (auto& v : voice) if (v.h) return true; return false; }

    // ---- vom Metronom gerufen
    void reset() override { live = false; tail = fill = filling = false; first = true; nowG = -1; shift = 0; }
    void scale(double to) override { if (live && spb > 0) zero *= to / spb; spb = to; }
    void nudge(double by) override { zero += by; }
    void place(int beat_, int bar_, double z, double len, bool beatFollows) override { if (beatFollows) { live = false; align(double(bar_) * played.beats + beat_ - z / len); return; } align(double(bar_) * played.beats + beat_ - z / len); begin(beat_, bar_, z, len); const auto& g = grooves[nowG]; while (next < g.steps && zero + at(next) < -0.5) ++next; }
    void align(double mine) { if (counted) shift = juce::roundToInt((total - mine) / played.beats); }
    void beat(double z, int beat_, int bar_, double len) override { flush(1 << 30, true); begin(beat_, bar_, z, len); }
    void upTo(int n) override { flush(n, false); zero -= n; }

    void render(float* l, float* r, int n)
    {
        gain.setTargetValue(set.gain); if (! ringing()) { gain.skip(n); return; } for (int i = 0; i < n; ++i) g_[i] = gain.getNextValue();       // n ist hoechstens Chunk
        for (auto& v : voice) if (v.h)
        {
            const auto &a = v.h->ch[0], &b = v.h->ch[1]; const int len = (int) a.size(); int i = v.wait; v.wait = 0;
            for (; i < n; ++i) { if (v.at >= len || v.fade <= 0) { v.h = nullptr; break; } const float g = v.gain * v.fade * g_[i]; l[i] += a[(size_t) v.at] * g; r[i] += b[(size_t) v.at] * g; ++v.at; if (v.stop > 0) { if (--v.stop == 0) v.choke = true; } else if (v.choke) v.fade -= float(1 / (0.025 * sr)); }
        }
    }
    static constexpr int Chunk = 256;

private:
    struct Voice { const DrumKit::Hit* h = nullptr; int at = 0, wait = 0, drum = 0, stop = 0; float gain = 1, fade = 1; bool choke = false; juce::int64 born = 0; } voice[32];
    double sr = 48000, zero = 0, spb = 0; int nowG = -1, beatNo = 0, barNo = 0, next = 0, lastFill = -1; bool live = false, first = true, tail = false, fill = false; juce::SmoothedValue<float> gain; float g_[Chunk] {}; int turn[NumDrums][3] {}; juce::Random rn { 7 }; juce::int64 count = 0;
    Metronome::Meter meter; int fillNo = 0, fillFrom = 0;

    double at(int s) const { const auto& g = grooves[nowG]; double f = double(s) / g.steps; if (g.steps == 4 && (s & 1)) f += 0.25 * g.swing; return f * spb; }
    void begin(int b, int bar_, double z, double len)
    {
        live = true; zero = z; spb = len; beatNo = b; barNo = bar_; next = 0; meter = played; const int want = fitting(juce::jlimit(0, NumGrooves - 1, set.groove), meter); if (nowG < 0 || b == 0) nowG = want;    // ein neuer Groove beginnt mit dem naechsten Takt
        if (! on || bar_ < 0) { fill = filling = false; return; }
        const int fb = fillBeats(); const int no = bar_ + shift + 1; const bool due = set.fillEvery > 0 && no > 0 && no % set.fillEvery == 0;
        if (b == 0) fill = false; if (b <= meter.beats - fb && ! fill && (due || fillWanted.load())) { fill = true; fillWanted = false; fillFrom = meter.beats - fb; fillNo = rn.nextInt(3); }
        filling = fill && b >= fillFrom; if (filling) tail = true;
    }
    int fillBeats() const { return meter.unit == 8 ? std::min(3, meter.beats) : std::min(2, meter.beats); }
    void flush(int n, bool all)
    {
        if (! live) return; const auto& g = grooves[nowG];
        for (; next < g.steps; ++next) { const double p = zero + at(next); const int i = std::max(0, int(std::ceil(p - 1.0e-6))); if (! all && i >= n) return; if (on && barNo >= 0) hits(next, std::min(i, Chunk - 1)); }
        if (all) live = false;
    }
    void hits(int s, int i)
    {
        const auto& g = grooves[nowG]; const int total = g.length(), k = (((barNo + shift) * meter.beats + beatNo) * g.steps + s) % total, pos = k < 0 ? k + total : k; step = pos; ++playing;
        if (fill && beatNo >= fillFrom) { fills(s, i); return; }
        const bool one = beatNo == 0 && s == 0, crash = one && (tail || (first && set.fillEvery > 0)); if (one) { tail = false; first = false; }
        if (const int v = g.level(g.kick, pos)) play(DKick, v, i); else if (crash) play(DKick, 3, i);
        if (const int v = g.level(g.snare, pos)) play(DSnare, v, i);
        const int other = g.level(g.other, pos); if (const int v = g.level(g.hat, pos); v && ! crash && ! (other && g.second == DOpen)) { if (set.cymbal == OnRide || (set.cymbal == ByGroove && isSwing())) play(DRide, v, i); else if (set.cymbal == HalfOpen) play(DHalf, v, i); else play(DHat, v, i); }
        if (other && ! (g.second == DOpen && set.cymbal != ByGroove)) play(g.second, other, i); else if (other) play(set.cymbal == OnRide ? DBell : DHalf, 3, i); if (crash) play(DCrash, 3, i);
    }
    bool isSwing() const { return grooves[nowG].second == DPedal && grooves[nowG].steps == 3; }
    // Fills: s Snare, t Tom hoch, f Standtom, k Kick, x Snare und Kick
    void fills(int s, int i)
    {
        static const char* const sixteenth[] { "s.sst.ff", "ssssttff", "s.t.sskf" }; static const char* const eighth[] { "s.s.t.f.", "s...ssf.", "x.x.x.f." }; static const char* const triplet[] { "s.stff", "sssttf", "s.tk.f" }; static const char* const six[] { "s.t.f.", "ssttff", "s.ssf." };
        const auto& g = grooves[nowG]; const char* p = meter.unit == 8 ? six[fillNo] : g.steps == 3 ? triplet[fillNo] : spb / sr < 0.36 ? eighth[fillNo] : sixteenth[fillNo]; const int j = (beatNo - fillFrom) * g.steps + s; if (j < 0 || j >= Groove::len(p)) return; const int v = j % g.steps == 0 ? 3 : 2;
        switch (p[j]) { case 's': play(DSnare, v, i); break; case 't': play(DTom1, v, i); break; case 'f': play(DTom2, v, i); break; case 'k': play(DKick, v, i); break; case 'x': play(DSnare, 3, i); play(DKick, 3, i); break; default: break; }
    }
    void play(int d, int level, int i)
    {
        if (probe) probe(d, level, clock + i); const auto* k = kit.load(); if (! k) return; const auto& all = k->hit[d]; const int layers = all[0].empty() ? 0 : all[1].empty() ? 1 : all[2].empty() ? 2 : 3; if (layers == 0) return;
        const int lv = layers == 3 ? level - 1 : layers == 2 && level == 3 ? 1 : 0; const float soften = layers == 3 || level == 3 ? 1.0f : layers == 2 ? (level == 1 ? 0.7f : 1.0f) : (level == 1 ? 0.5f : 0.8f);
        const auto& takes = all[lv]; const int q = turn[d][lv] = (turn[d][lv] + 1 + (takes.size() > 2 ? rn.nextInt((int) takes.size() - 1) : 0)) % (int) takes.size();    // nie zweimal dieselbe Aufnahme hintereinander
        if (d == DHat || d == DPedal || d == DHalf || d == DOpen) for (auto& v : voice) if (v.h && ! v.choke && (v.drum == DOpen || v.drum == DHalf)) v.stop = std::max(1, i - v.wait);     // Hi-Hat schliesst
        Voice* best = &voice[0]; for (auto& v : voice) { if (! v.h) { best = &v; break; } if (v.born < best->born) best = &v; }
        *best = {}; best->h = &takes[(size_t) q]; best->drum = d; best->wait = i; best->gain = soften * (0.94f + 0.12f * rn.nextFloat()); best->born = ++count;
    }
public:
    Metronome::Meter played;        // Taktart, die gerade laeuft
};

// Wo der Loop gerade steht, am Ende des Blocks. Fuehrt das Schlagzeug, solange er laeuft.
struct LoopClock { bool live = false, recording = false; int len = 0, pos = 0; bool half = false, reverse = false; };
// Wie viele Takte ein Loop hat: genau passend zum Songtempo, sonst die musikalisch wahrscheinlichste Zahl
inline int barsOf(double seconds, double barSeconds)
{
    if (seconds <= 0 || barSeconds <= 0) return 1; const int exact = std::max(1, juce::roundToInt(seconds / barSeconds)); if (std::abs(seconds - exact * barSeconds) < 0.06) return exact;
    int best = 1; double low = 1.0e9; for (int b = 1; b <= 128; ++b) { int x = b; while (x % 2 == 0) x /= 2; const double c = std::abs(std::log2(seconds / b / barSeconds)) + (x == 1 ? 0.0 : x == 3 ? 0.3 : 0.5); if (c < low - 1.0e-9) { low = c; best = b; } } return best;
}
} // namespace gk
