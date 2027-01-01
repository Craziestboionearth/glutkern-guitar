// Bewegte Regler: ein LFO oder das eigene Spiel verschiebt einen Regler um seine Stellung herum.
// Die Stellung selbst bleibt unberuehrt. MIDI, Host, Szenen und Morph bestimmen sie wie immer, die Bewegung kommt erst danach und nur im Audio-Thread dazu.
#pragma once
#include "Blocks.h"

namespace gk
{
constexpr int NumMoves = 8;
struct Move
{
    enum Source { Lfo, Pick, Level, NumSources };            // Pick: wie fest der letzte Anschlag war. Level: wie laut die Gitarre gerade ist
    enum Shape { Sine, Triangle, SawUp, SawDown, Square, Random, NumShapes };
    enum Way { Around, Up, Down, Louder = 0, Softer = 1 };   // LFO: um den Regler herum, nur darueber, nur darunter. Spiel: lauter oder leiser gibt mehr
    int val = -1, source = Lfo, shape = Sine, beat = 0, way = 0, scenes = 0xff; bool on = true;      // val: gk::Val, -1 = frei. scenes: Bit je Szene
    float rate = 1, depth = 0.3f, sens = 5, lag = 80;        // Hz, Anteil am ganzen Reglerweg, 0..10, ms
    bool used() const { return val >= 0; }
    bool operator== (const Move&) const = default;
    void tidy()
    {
        const auto safe = [](float x, float lo, float hi, float d) { return std::isfinite(x) ? juce::jlimit(lo, hi, x) : d; };
        source = juce::jlimit(0, NumSources - 1, source); shape = juce::jlimit(0, NumShapes - 1, shape); beat = juce::jlimit(0, 9, beat); way = juce::jlimit(0, source == Lfo ? 2 : 1, way); scenes &= 0xff;
        rate = safe(rate, 0.02f, 12, 1); depth = safe(depth, 0, 1, 0.3f); sens = safe(sens, 0, 10, 5); lag = safe(lag, 5, 2000, 80);
    }
};
inline const char* moveSources() { return "LFO|Anschlag|Lautstärke"; }
inline const char* moveShapes() { return "Sinus|Dreieck|Sägezahn hoch|Sägezahn runter|Rechteck|Zufall"; }
inline const char* moveBeats() { return "Frei|4 Takte|2 Takte|1/1|1/2|1/4|1/4T|1/8|1/8T|1/16"; }
inline float beatsOf(int b) { static const float t[] { 0, 16, 8, 4, 2, 1, 2.0f / 3, 0.5f, 1.0f / 3, 0.25f }; return t[juce::jlimit(0, 9, b)]; }      // Viertel je Umlauf

// Wege der Mischung laufen in echten Werten, alles andere von 0 bis 1
inline juce::Range<float> mixRange(int m) { static const float r[][2] { { 0, 3 }, { 80, 4000 }, { -40, 12 }, { -100, 100 }, { -40, 12 }, { -100, 100 }, { 0, 1 }, { 0, 30 }, { -12, 12 } }; return { r[m][0], r[m][1] }; }
constexpr int MixFrom = NumSlots * (1 + NumKnobs), MixCount = 9, MixFreq = 1;
inline float toWay(int val, float v) { if (val < MixFrom) return v; const auto r = mixRange(val - MixFrom); return val - MixFrom == MixFreq ? std::log(std::max(v, r.getStart()) / r.getStart()) / std::log(r.getEnd() / r.getStart()) : (v - r.getStart()) / r.getLength(); }
inline float fromWay(int val, float w) { if (val < MixFrom) return w; const auto r = mixRange(val - MixFrom); return val - MixFrom == MixFreq ? r.getStart() * std::pow(r.getEnd() / r.getStart(), w) : r.getStart() + w * r.getLength(); }

// Nur stufenlose Regler. Umschalter bleiben stehen, und der Tone-Match rechnet bei jeder Aenderung seinen EQ neu, dort geht nur der Pegel.
inline bool canMove(int val, int type)
{
    if (val < 0 || val >= MixFrom + MixCount) return false; if (val >= MixFrom) return val - MixFrom != 0 && val - MixFrom != 6;
    const int k = val % (1 + NumKnobs) - 1; if (type < 0 || k < 0 || k >= (int) info(type).k.size()) return false; return ! info(type).k[(size_t) k].choices && (type != TMatch || k == trimKnob(TMatch));
}

// Hoert der Gitarre vor der Kette zu. Der Anschlag wird wie bei Talkbox und Freeze erkannt, seine Staerke ist die Spitze der ersten 30 ms.
struct Playing
{
    double sr = 48000; float fast = 0, bed = 0, hfast = 0, hbed = 0, hx = 0, peak = 0, pick = 0; int since = 1 << 28; bool armed = true;
    void prepare(double s) { *this = Playing(); sr = s; }
    void listen(const float* d, int n)
    {
        const float fs = float(sr), kh = std::min(1.0f, 6.2832f * 1800 / fs), kf = 1 - 1 / (fs * 0.012f), kb = 1 / (fs * 0.045f), kg = 1 - 1 / (fs * 0.006f), kp = 1 - 1 / (fs * 5); const int hold = int(sr * 0.03), gap = int(sr * 0.088);
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i], ax = std::abs(x); hx += (x - hx) * kh; const float ah = std::abs(x - hx); fast = std::max(ax, fast * kf); bed += (fast - bed) * kb; hfast = std::max(ah, hfast * kg); hbed += (hfast - hbed) * kb; peak = std::max(fast, peak * kp); since = std::min(since + 1, 1 << 28);
            if (fast < bed * 1.2f && hfast < hbed * 1.5f) armed = true;
            if (armed && fast > std::max(0.0016f, peak * 0.05f) && since > gap && (fast > bed * 1.75f || (hfast > hbed * 3.0f && hfast > 0.04f * peak && fast > bed * 1.12f))) { armed = false; since = 0; pick = fast; }
            if (since < hold) pick = std::max(pick, ax);
        }
    }
    // 0 leise, 1 laut. Empfindlichkeit 5: von -26 bis -8 dB Spitze, je Stufe 3 dB leiser. In einer echten Aufnahme lagen neun von zehn Anschlaegen zwischen -17 und -5 dB
    static float scale(float amp, float sens) { return juce::jlimit(0.0f, 1.0f, (20 * std::log10(amp + 1e-6f) + 26 + 3 * (sens - 5)) / 18); }
};

// Gehoert dem Audio-Thread. now[] liest die Oberflaeche.
struct Mover
{
    struct State { int val = -1, source = -1; double ph = 0; float out = 0, held = 0, weight = 0; juce::uint32 seed = 1; bool fresh = true; } st[NumMoves]; Playing play; double sr = 48000; std::atomic<float> now[NumMoves];      // now: Stellung 0..1 oder -1
    Mover() { for (auto& x : now) x = -1; }
    void prepare(double s) { sr = s; play.prepare(s); for (auto& x : st) x = State(); for (auto& x : now) x = -1; }
    static float wave(int shape, float p, float held) { switch (shape) { case Move::Triangle: return p < 0.25f ? 4 * p : p < 0.75f ? 2 - 4 * p : 4 * p - 4; case Move::SawUp: return 2 * p - 1; case Move::SawDown: return 1 - 2 * p; case Move::Square: return p < 0.5f ? 1.0f : -1.0f; case Move::Random: return held; default: return std::sin(6.2831853f * p); } }
    static float dice(State& s) { s.seed = s.seed * 1664525u + 1013904223u; return float(s.seed >> 8) / 8388608.0f - 1; }

    // v: Stellungen nach Szenen und Morph. share(scenes): wie weit die Bewegung in der klingenden Szene gilt, 0..1
    template <typename Share> void run(const Move* m, float* v, int n, double bpm, Share&& share)
    {
        float off[NumMoves] {}; const auto ease = [&](float ms) { return 1 - std::exp(-float(n) / float(sr * ms * 0.001)); };
        for (int i = 0; i < NumMoves; ++i)
        {
            const auto& q = m[i]; auto& s = st[i]; if (! q.used()) { s.val = -1; now[i] = -1; continue; }
            if (s.val != q.val || s.source != q.source) { const auto seed = s.seed + 7919u * juce::uint32(i + 1); s = State(); s.val = q.val; s.source = q.source; s.seed = seed; s.held = dice(s); }
            float x;
            if (q.source == Move::Lfo)
            {
                const float b = beatsOf(q.beat); s.ph += n / sr * (b > 0 ? juce::jlimit(30.0, 300.0, bpm) / 60 / b : q.rate); if (s.ph >= 1) { s.ph -= std::floor(s.ph); s.held = dice(s); }
                const float y = wave(q.shape, float(s.ph), s.held); s.out = s.fresh ? y : s.out + (y - s.out) * ease(q.shape < Move::SawUp ? 1.0f : 5.0f); x = q.way == Move::Around ? 0.5f * s.out : q.way == Move::Up ? 0.5f + 0.5f * s.out : -0.5f - 0.5f * s.out;
            }
            else
            {
                const bool level = q.source == Move::Level; const float y = Playing::scale(level ? play.fast : play.pick, q.sens); s.out = s.fresh ? y : s.out + (y - s.out) * ease(level && y > s.out ? std::min(20.0f, q.lag) : q.lag); x = q.way == Move::Softer ? 1 - s.out : s.out;
            }
            const float w = q.on ? share(q.scenes) : 0.0f; s.weight = s.fresh ? w : s.weight + (w - s.weight) * ease(15); if (std::abs(s.weight - w) < 1e-3f) s.weight = w; s.fresh = false; off[i] = x * q.depth * s.weight;
        }
        for (int i = 0; i < NumMoves; ++i)
        {
            if (! m[i].used()) continue; int first = 0; while (m[first].val != m[i].val) ++first; if (first < i) { now[i] = now[first].load(); continue; }      // mehrere Bewegungen am selben Regler zaehlen zusammen
            float sum = 0, any = 0; for (int k = i; k < NumMoves; ++k) if (m[k].val == m[i].val) { sum += off[k]; any = std::max(any, st[k].weight); } if (any <= 0) { now[i] = -1; continue; } const float w = juce::jlimit(0.0f, 1.0f, toWay(m[i].val, v[m[i].val]) + sum); v[m[i].val] = fromWay(m[i].val, w); now[i] = w;
        }
    }
};

// Die Bewegungen des klingenden Sounds: der Nachrichten-Thread schreibt, der Audio-Thread liest, keiner wartet.
struct MoveTable
{
    void set(int i, const Move& m) { auto& c = cell[i]; const int k[] { m.val, m.source, m.shape, m.beat, m.way, m.scenes, int(m.on) }; for (int j = 0; j < 7; ++j) c.k[j].store(k[j], std::memory_order_relaxed); const float f[] { m.rate, m.depth, m.sens, m.lag }; for (int j = 0; j < 4; ++j) c.f[j].store(f[j], std::memory_order_relaxed); int n = 0; for (auto& x : cell) n += x.k[0].load(std::memory_order_relaxed) >= 0; count = n; }
    Move get(int i) const { const auto& c = cell[i]; const auto k = [&](int j) { return c.k[j].load(std::memory_order_relaxed); }; const auto f = [&](int j) { return c.f[j].load(std::memory_order_relaxed); }; Move m; m.val = k(0); m.source = k(1); m.shape = k(2); m.beat = k(3); m.way = k(4); m.scenes = k(5); m.on = k(6) != 0; m.rate = f(0); m.depth = f(1); m.sens = f(2); m.lag = f(3); return m; }
    struct Cell { std::atomic<int> k[7]; std::atomic<float> f[4]; } cell[NumMoves]; std::atomic<int> count { 0 };
    MoveTable() { for (int i = 0; i < NumMoves; ++i) set(i, Move()); }
};
} // namespace gk
