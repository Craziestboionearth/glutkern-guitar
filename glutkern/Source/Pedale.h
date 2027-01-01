// Glitch, Slicer, Killswitch, Filterfolge, Auto-Swell, Bitcrusher, Tonband und Wolke. Nur Klang, keine Oberflaeche, kein Speicher im Audio-Thread.
// Alles im Takt haengt an BeatClock: laufen Metronom, Schlagzeug oder die DAW, liegt das Raster genau auf deren Schlaegen, sonst zaehlt es ab dem Einschalten.
// Wird aus Blocks.h eingebunden (braucht Line, Osc, Glide, Shaper, Biquad und Ctx).
#pragma once
#include <array>
#include <cstdint>
#include <functional>

namespace gk
{
struct BeatClock
{
    double pos = 0, step = 0; long long cell = 0; bool fresh = true;      // in Vierteln
    void reset() { pos = 0; fresh = true; }
    void begin(const Ctx& c, double sr) { if (c.beatStep > 0) { pos = c.beat; step = c.beatStep; } else step = juce::jlimit(30.0, 300.0, c.bpm) / 60 / sr; }
    // Je Sample einmal. true: hier beginnt ein neues Feld des Rasters. Rundungsfehler an der Blockgrenze loesen kein zweites Mal aus.
    bool tick(double grid)
    {
        const double x = pos / grid + 1e-6; const auto k = (long long) std::floor(x); pos += step;
        if (fresh) { fresh = false; cell = k; return true; } if (k == cell || (k == cell - 1 && x - double(k) > 0.98)) return false; cell = k; return true;
    }
    double within(double grid) const { const double x = (pos - step) / grid; return x - std::floor(x); }
};
struct Dice { uint32_t s = 7; float next() { s = s * 1664525u + 1013904223u; return float(s >> 8) / 16777216.0f; } int upTo(int n) { return std::min(n - 1, int(next() * float(n))); } };
// Die letzten Sekunden in Stereo, gelesen an beliebiger Stelle. Vor "from" ist Stille, so muss beim Einschalten nichts geloescht werden.
struct Tape
{
    std::vector<float> b[2]; long long w = 0, from = 0; int mask = 0;
    void size(int n) { const int s = juce::nextPowerOfTwo(n); for (auto& x : b) x.assign((size_t) s, 0); mask = s - 1; w = from = 0; }
    void push(float l, float r) { const auto i = size_t(w & mask); b[0][i] = l; b[1][i] = r; ++w; }
    float raw(int c, long long i) const { i = std::min(i, w - 1); return i < from || i < w - mask ? 0.0f : b[c][size_t(i & mask)]; }
    static float curve(float a, float y0, float y1, float d, float f) { const float c1 = 0.5f * (y1 - a), c2 = a - 2.5f * y0 + 2 * y1 - 0.5f * d, c3 = 0.5f * (d - a) + 1.5f * (y0 - y1); return ((c3 * f + c2) * f + c1) * f + y0; }
    float at(int c, double p) const { const auto i = (long long) std::floor(p); const float f = float(p - double(i)); return f < 1e-6f ? raw(c, i) : curve(raw(c, i - 1), raw(c, i), raw(c, i + 1), raw(c, i + 2), f); }
};

struct Glitch
{
    enum Art { Mix, Stutter, Back, Chop, Half, Stop }; static constexpr int Kinds = 5;
    static double grid(int i) { static const double g[] { 1, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125 }; return g[juce::jlimit(0, 5, i)]; }
    static double length(int i) { static const double g[] { 0.5, 1, 2, 4, 0 }; return g[juce::jlimit(0, 4, i)]; }      // 0: so lange das Pedal an ist
    struct Head { double at = 0, step = 1, bend = 0; int grab = -1; bool live = true; };
    double sr = 48000; Tape tape; BeatClock clock; Dice dice; Head now, old; std::vector<float> held[2][2]; int heldLen[2] {}, turn = 0, left = 0, kind = Stutter, art = -1; bool first = true, active = false; long long anchor = 0; float x = 1, kx = 0.005f; Glide wet; std::atomic<int> shown { -1 };

    void prepare(double s) { sr = s; tape.size(int(sr * 12)); for (auto& h : held) for (auto& c : h) c.assign(size_t(sr * 4.1), 0); kx = 1 / float(sr * 0.004); reset(); }
    void reset() { clock.reset(); now = old = {}; x = 1; first = true; left = 0; active = false; wet.set = false; }
    void listen(const float* l, const float* r, int n) { for (int i = 0; i < n; ++i) tape.push(l[i], r ? r[i] : l[i]); shown = -1; }
    void swing(Head h) { old = now; now = h; x = 0; }      // weich auf einen anderen Lesekopf

    void grain(int want, double g, double len, float chance, double rate)
    {
        const double S = g / clock.step; const bool hold = len <= 0; const double T = double(tape.w - 1);
        bool start = false;
        if (left <= 0 || want != art)
        {
            const bool was = active; active = first || want != art || dice.next() < chance; art = want; left = hold ? (1 << 30) : std::max(1, int(std::lround(len / g))); start = true;
            if (want != Mix) kind = want; else { int k = 1 + dice.upTo(Kinds); if (k == kind) k = 1 + k % Kinds; kind = k; }
            if (hold && kind != Stutter && kind != Stop) left = std::max(1, int(std::lround(4 / g)));
            if (! active) { if (was || ! now.live) swing({}); }
        }
        const bool several = left > 1; --left; if (! active) { first = false; return; }
        Head h; h.live = false; h.step = rate;
        switch (kind)
        {
            case Stutter:
                if (start && (first || ! several))      // sofort: das eben Gespielte festhalten
                {
                    turn ^= 1; const int n = std::min((int) held[0][0].size(), int(S * std::max(1.0, rate)) + 1); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) held[turn][c][(size_t) i] = tape.raw(c, tape.w - n + i); heldLen[turn] = n; anchor = -1;
                }
                else if (start) { anchor = tape.w - 1; first = false; if (! now.live) swing({}); return; }      // erst live, dann dasselbe noch einmal
                if (anchor < 0) { h.grab = turn; h.at = 0; } else h.at = double(anchor); break;
            case Back: h.at = T; h.step = -rate; break;
            case Chop: { const int most = juce::jlimit(1, 8, int(tape.mask * 0.9 / S)); h.at = T + 1 - S * std::max(double(1 + dice.upTo(most)), rate); break; }
            case Half: if (! start) return; h.at = T; h.step = 0.5 * rate; break;
            default: if (! start) return; h.at = T; h.step = std::min(1.0, rate); h.bend = -h.step / std::max(1.0, std::min(hold ? 1e12 : S * double(left + 1), 2 / clock.step)); break;
        }
        first = false; swing(h);
    }
    void read(Head& h, float& l, float& r)
    {
        if (h.live) { l = tape.raw(0, tape.w - 1); r = tape.raw(1, tape.w - 1); return; }
        if (h.step == 0) { l = r = 0; return; } const float g = h.bend < 0 ? std::min(1.0f, float(h.step) * 6) : 1.0f;
        if (h.grab >= 0)
        {
            const int n = heldLen[h.grab], i = int(h.at); const float f = float(h.at - i); float o[2]; for (int c = 0; c < 2; ++c) { const auto& b = held[h.grab][c]; const auto y = [&](int k) { return b[size_t(juce::jlimit(0, n - 1, k))]; }; o[c] = i >= n ? 0.0f : Tape::curve(y(i - 1), y(i), y(i + 1), y(i + 2), f); } l = o[0]; r = o[1];
        }
        else { l = tape.at(0, h.at) * g; r = tape.at(1, h.at) * g; }
        h.at += h.step; if (h.bend < 0) h.step = std::max(0.0, h.step + h.bend);
    }
    void process(float* l, float* r, int n, const float* p, const Ctx& c)
    {
        clock.begin(c, sr); const int want = juce::jlimit(0, 5, int(p[0] + 0.5f)); const double g = grid(int(p[1] + 0.5f)), len = length(int(p[2] + 0.5f)), rate = std::exp2(double(p[4]) / 12); const float w = p[5] * 0.01f;
        for (int i = 0; i < n; ++i)
        {
            tape.push(l[i], r ? r[i] : l[i]); if (clock.tick(g)) grain(want, g, len, p[3] * 0.01f, rate);
            float a, b; read(now, a, b); if (x < 1) { float e, f; read(old, e, f); a = e + (a - e) * x; b = f + (b - f) * x; x += kx; }
            const float m = wet.to(w, 0.002f); l[i] += m * (a - l[i]); if (r) r[i] += m * (b - r[i]);
        }
        shown = active ? kind : 0;
    }
};

struct Steps
{
    static constexpr int Rhythms = 10, Curves = 6;
    static double grid(int i) { static const double g[] { 1, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125 }; return g[juce::jlimit(0, 5, i)]; }
    static float noise(long long k) { auto x = uint32_t(k * 2654435761u); x ^= x >> 15; x *= 0x85ebca6bu; x ^= x >> 13; x *= 0xc2b2ae35u; x ^= x >> 16; return float(x >> 8) / 16777216.0f; }      // dieselbe Stelle, derselbe Wert
    static bool hit(int rhythm, long long k)
    {
        static const char* t[] { "xxxxxxxxxxxxxxxx", "..x...x...x...x.", "x.xxx.xxx.xxx.xx", "x..x..x.x..x..x.", "x..x..x...x.x...", "x.xx.xx.x.xx.x.x", "xx.xx.xx.xx.xxx.", "x..xx.x..xx.x.xx", "xxxx....xxxx...." };
        return rhythm >= Rhythms - 1 ? noise(k) < 0.6f : t[juce::jlimit(0, Rhythms - 2, rhythm)][k & 15] == 'x';
    }
    static float level(int curve, long long k)
    {
        static const float jump[] { 0, 0.7f, 0.3f, 1, 0.15f, 0.85f, 0.5f, 0.6f }, acid[] { 0, 0, 1, 0.2f, 0, 0.7f, 0.35f, 0, 0.15f, 0, 1, 0.5f, 0, 0.85f, 0, 0.6f }; const int i = int(k & 7), j = int(k & 15);
        switch (curve) { case 0: return float(i) / 7; case 1: return 1 - float(i) / 7; case 2: return float(j < 8 ? j : 16 - j) / 8; case 3: return jump[i]; case 4: return acid[j]; default: return noise(k); }
    }
};
struct Slicer
{
    double sr = 48000; BeatClock clock; bool open = false; int hits = 0; float env = 1, left = 1, right = 1; void reset() { clock.reset(); open = false; hits = 0; env = left = right = 1; }
    void process(float* l, float* r, int n, const float* p, const Ctx& c)
    {
        clock.begin(c, sr); const double g = Steps::grid(int(p[1] + 0.5f)); const float len = p[2] * 0.01f, low = 1 - p[3] * 0.01f, k = 1 - std::exp(-1 / float(sr * p[4] * 0.0004)), pan = p[5] * 0.01f, kp = 1 - std::exp(-1 / float(sr * 0.002));
        for (int i = 0; i < n; ++i)
        {
            if (clock.tick(g)) { open = Steps::hit(int(p[0] + 0.5f), clock.cell); if (open) ++hits; }
            env += ((open && (len > 0.995f || clock.within(g) < len) ? 1.0f : low) - env) * k; const bool side = hits & 1; left += ((side ? 1.0f : 1 - pan) - left) * kp; right += ((side ? 1 - pan : 1.0f) - right) * kp; l[i] *= env * left; r[i] *= env * right;
        }
    }
};
struct Killer      // an heisst stumm, im Takt auch nur fuer einen Teil jedes Felds
{
    double sr = 48000; BeatClock clock; float env = 1; void reset() { clock.reset(); env = 1; }
    void process(float* l, float* r, int n, const float* p, const Ctx& c)
    {
        clock.begin(c, sr); const int t = int(p[0] + 0.5f); const double g = Steps::grid(t - 1); const float len = p[1] * 0.01f, k = 1 - std::exp(-1 / float(sr * p[2] * 0.0004));
        for (int i = 0; i < n; ++i) { bool open = false; if (t > 0) { clock.tick(g); open = clock.within(g) >= 1 - len; } env += ((open ? 1.0f : 0.0f) - env) * k; if (! open && env < 1e-5f) env = 0; l[i] *= env; if (r) r[i] *= env; }
    }
};
struct FilterSteps
{
    struct Pole { float a = 0, b = 0; float tick(float x, float g, float k) { const float h = 1 / (1 + g * (g + k)), v1 = h * (a + g * (x - b)), v2 = b + g * v1; a = 2 * v1 - a; b = 2 * v2 - b; return v2; } };
    double sr = 48000; BeatClock clock; Pole f[2][2]; float goal = 0, now = -1, g = 0.05f; int cnt = 0; Glide wet; void reset() { clock.reset(); for (auto& a : f) for (auto& b : a) b = {}; now = -1; cnt = 0; wet.set = false; }
    void process(float* l, float* r, int n, const float* p, const Ctx& c)
    {
        clock.begin(c, sr); const double grid = Steps::grid(int(p[1] + 0.5f)); const float res = p[4] * 0.1f, k = 1.5f * std::pow(0.045f, res), make = 1 / (1 + 0.9f * res), w = p[6] * 0.01f, glide = 1 - std::exp(-8 / float(sr * (0.003 + 0.35 * grid * 60 / juce::jlimit(30.0, 300.0, c.bpm) * p[5] * 0.01)));
        for (int i = 0; i < n; ++i)
        {
            if (clock.tick(grid)) goal = Steps::level(int(p[0] + 0.5f), clock.cell); if (now < 0) now = goal;
            if ((cnt++ & 7) == 0) { now += (goal - now) * glide; g = std::tan(3.14159265f * std::min(float(sr) * 0.42f, p[2] * std::exp2(p[3] * now)) / float(sr)); }
            const float m = wet.to(w, 0.002f); float* d[] { l, r }; for (int q = 0; q < (r ? 2 : 1); ++q) { const float y = f[q][1].tick(f[q][0].tick(d[q][i], g, k), g, 1.5f) * (1 + res) * make; d[q][i] += m * (y - d[q][i]); }
        }
    }
};
struct Swell
{
    // Anschlaege erkennt es am Zupfgeraeusch oberhalb von 1,5 kHz: auf klingenden Saiten steigt die Lautstaerke selbst kaum an.
    double sr = 48000; float fast = 0, slow = 0, loud = 0, hx = 0, hy = 0, hz = 0, t = 0, gain = 0; int rest = 0; bool falling = false; std::atomic<int> starts { 0 }; std::function<void()> probe; void reset() { fast = slow = loud = hx = hy = hz = t = gain = 0; rest = 0; falling = false; }
    void process(float* l, float* r, int n, const float* p, const float* src)
    {
        const float fs = float(sr), hp = std::exp(-9424.8f / fs), fa = 1 - std::exp(-1 / (fs * 0.0008f)), fr = 1 - std::exp(-1 / (fs * 0.012f)), br = 1 - std::exp(-1 / (fs * 0.030f)), sa = 1 - std::exp(-1 / (fs * 0.025f)), ss = 1 - std::exp(-1 / (fs * 0.020f)), least = db(-42 - 2.4f * p[1]), ratio = 1.3f + 2.72f * std::exp(-0.2f * p[1]), up = 1 / (fs * p[0]), down = 1 / (fs * 0.003f);
        for (int i = 0; i < n; ++i)
        {
            const float x = src ? src[i] : l[i], a = std::abs(x); const float y = hp * (hy + x - hx); hx = x; hz = hp * (hz + y - hy); hy = y; const float q = std::abs(hz); loud += (a - loud) * (a > loud ? fa : br); fast += (q - fast) * (q > fast ? fa : fr); slow += (fast - slow) * (fast > slow ? sa : ss); if (rest > 0) --rest;
            if (rest == 0 && loud > least && fast > least * 0.12f && fast > slow * ratio) { rest = int(fs * 0.09f); slow = fast; falling = true; ++starts; if (probe) probe(); }      // neuer Anschlag: kurz ganz zu, dann von vorn auf
            if (falling) { gain -= down; if (gain <= 0) { gain = 0; t = 0; falling = false; } }
            else if (loud < least * 0.4f) { gain *= 1 - 4 / fs; t = std::sqrt(gain); }      // in Pausen zu, damit auch der naechste Ton bei null beginnt
            else { t = std::min(1.0f, t + up); const float s = t * t * (3 - 2 * t); gain += (s - gain) * 0.01f; }
            l[i] *= gain; if (r) r[i] *= gain;
        }
    }
};
struct Crusher
{
    double sr = 48000; float hold[2] {}, ph = 1, lp[2][2] {}; Glide drive, wet; void reset() { hold[0] = hold[1] = 0; ph = 1; for (auto& a : lp) a[0] = a[1] = 0; drive.set = wet.set = false; }
    void process(float* l, float* r, int n, const float* p)
    {
        const float L = std::exp2(p[0] - 1), hz = std::min(1.0f, float(p[1] / sr)), a = 1 - std::exp(-6.2832f * std::min(20000.0f, 700 * std::exp2(p[3] * 0.48f)) / float(sr)), w = p[4] * 0.01f, in = db(p[2]); float* d[] { l, r };
        for (int i = 0; i < n; ++i)
        {
            const float g = drive.to(in, 0.002f), m = wet.to(w, 0.002f); ph += hz; const bool take = ph >= 1; if (take) ph -= 1;
            for (int c = 0; c < (r ? 2 : 1); ++c) { if (take) hold[c] = std::round(juce::jlimit(-1.0f, 1.0f, d[c][i] * g) * L) / L / g; lp[c][0] += a * (hold[c] - lp[c][0]); lp[c][1] += a * (lp[c][0] - lp[c][1]); d[c][i] += m * ((p[3] > 9.95f ? hold[c] : lp[c][1]) - d[c][i]); }
        }
    }
};
struct Cassette
{
    double sr = 48000; Line d[2]; Osc wow, flut, slow; Shaper sh[2]; Biquad low[2], high[2], dc[2]; Dice dice; float drift = 0, aim = 0, env = 0, hiss[2] {}; int cnt = 0; Glide depth, quick, drive, wet;
    void prepare(double s) { sr = s; for (auto& x : d) x.size(int(sr * 0.03)); reset(); }
    void reset() { for (auto& x : d) x.clear(); for (auto& x : sh) x.reset(); for (auto* q : { low, high, dc }) for (int c = 0; c < 2; ++c) q[c].reset(); drift = aim = env = hiss[0] = hiss[1] = 0; cnt = 0; depth.set = quick.set = drive.set = wet.set = false; }
    void process(float* l, float* r, int n, const float* p)
    {
        const float fs = float(sr), age = p[4] * 0.1f, w = p[5] * 0.01f, a = p[0] * 0.01f, b = p[1] * 0.01f, in = db(-4 + 2.4f * p[2]), noise = p[3] * 0.01f * 0.006f, ke = 1 - std::exp(-1 / (fs * 0.35f)); float* x[] { l, r };
        for (int c = 0; c < (r ? 2 : 1); ++c) { low[c].set(Biquad::HighCut, sr, 15000 * std::exp2(-2.5f * age), 0.6); high[c].set(Biquad::LowShelf, sr, 110 + 130 * age, 0.7, 2 - 9 * age); dc[c].set(Biquad::LowCut, sr, 20, 0.7); }
        for (int i = 0; i < n; ++i)
        {
            if (++cnt > int(fs * 0.31f)) { cnt = 0; aim = dice.next() * 2 - 1; } drift += (aim - drift) * (3 / fs); const float dw = depth.to(a * a, 0.0005f) * fs * 0.0045f, df = quick.to(b * b, 0.0005f) * fs * 0.00030f, g = drive.to(in, 0.002f), m = wet.to(w, 0.002f);
            const float at = 2 + dw * (1 + 0.6f * Osc::sine(wow.step(0.55f, sr)) + 0.4f * drift) + df * (1.5f + Osc::sine(flut.step(7.3f, sr)) + 0.5f * Osc::sine(slow.step(11.9f, sr))), loud = std::max(std::abs(l[i]), r ? std::abs(r[i]) : 0.0f); env += ((loud > 3e-4f ? 1.0f : 0.0f) - env) * (loud > 3e-4f ? std::min(1.0f, ke * 20) : ke);
            for (int c = 0; c < (r ? 2 : 1); ++c)
            {
                d[c].push(x[c][i]); const float q = dice.next() * 2 - 1; hiss[c] += 0.5f * (q - hiss[c]); float y = d[c].at(at); y = sh[c].tick(y * g * 2.2f + 0.05f) / (2.2f * std::pow(g, 0.72f)) + (q - 0.6f * hiss[c]) * noise * env; y = low[c].tick(high[c].tick(dc[c].tick(y))); x[c][i] += m * (y - x[c][i]);
            }
        }
    }
};
struct Cloud
{
    static constexpr int Max = 28; struct Grain { double at = 0, step = 1; float age = 2, inc = 0, l = 0, r = 0; }; double sr = 48000; Tape tape; Grain g[Max]; Dice dice; float until = 0, fb[2] {}, even = 0.5f; Biquad lo[2], hi[2]; Glide wet, echo; std::array<float, 1026> window {};
    void prepare(double s) { sr = s; tape.size(int(sr * 6.5)); for (size_t i = 0; i < window.size(); ++i) window[i] = 0.5f - 0.5f * std::cos(6.2831853f * float(std::min<size_t>(i, 1024)) / 1024); for (int c = 0; c < 2; ++c) { lo[c].set(Biquad::LowCut, sr, 130, 0.7); hi[c].set(Biquad::HighCut, sr, 6500, 0.6); } reset(); }
    void reset() { tape.from = tape.w; for (auto& x : g) x.age = 2; until = 0; fb[0] = fb[1] = 0; for (int c = 0; c < 2; ++c) { lo[c].reset(); hi[c].reset(); } wet.set = echo.set = false; }
    double pitch(int k) { const float d = dice.next(); const double v = std::exp2((dice.next() * 2 - 1) * 5 / 1200.0); switch (k) { case 1: return 2 * v; case 2: return 0.5 * v; case 3: return (d < 0.34f ? 2 : d < 0.55f ? 0.5 : 1) * v; case 4: return (d < 0.5f ? 1.4983 : 1) * v; default: return v; } }
    void spawn(float ms, float spread, int tune, float back)
    {
        Grain* q = nullptr; for (auto& x : g) if (x.age > 1) { q = &x; break; } if (! q) return; const double N = std::max(64.0, sr * ms * 0.001 * (0.75 + 0.5 * dice.next())), s = pitch(tune); const bool rev = dice.next() < back;
        const double lag = 2 + (rev ? 0 : N * std::max(0.0, s - 1)) + sr * spread * double(dice.next()); q->at = double(tape.w) - std::min(lag, double(tape.mask) - N * 2.1 - 8); q->step = rev ? -s : s; q->age = 0; q->inc = float(1 / N); const float pan = dice.next() * 1.5707963f; q->l = std::cos(pan) * 1.41421f; q->r = std::sin(pan) * 1.41421f;
    }
    void process(float* l, float* r, int n, const float* p, juce::SmoothedValue<float>& in)
    {
        const float over = 1.5f + 0.1f * p[1] * p[1] * 1.6f, gap = float(sr) * p[0] * 0.001f / over, w = p[6] * 0.01f, e = p[5] * 0.01f, want = 1 / std::sqrt(0.375f * std::max(1.5f, over)); const int tune = int(p[3] + 0.5f);      // over: so viele Koerner klingen im Mittel zugleich
        for (int i = 0; i < n; ++i)
        {
            const float gi = in.getNextValue(), k = echo.to(e, 0.001f); tape.push(l[i] * gi + fb[0] * k, r[i] * gi + fb[1] * k); if (--until <= 0) { until = gap * (0.6f + 0.8f * dice.next()); spawn(p[0], p[2], tune, p[4] * 0.01f); }
            float a = 0, b = 0; for (auto& q : g) if (q.age <= 1) { const float u = q.age * 1024; const int j = int(u); const float h = window[(size_t) j] + (window[size_t(j + 1)] - window[(size_t) j]) * (u - float(j)); a += tape.at(0, q.at) * h * q.l; b += tape.at(1, q.at) * h * q.r; q.at += q.step; q.age += q.inc; }
            even += (want - even) * 0.0005f; a *= even; b *= even; fb[0] = std::tanh(hi[0].tick(lo[0].tick(0.85f * a + 0.15f * b))); fb[1] = std::tanh(hi[1].tick(lo[1].tick(0.85f * b + 0.15f * a))); const float m = wet.to(w, 0.002f); l[i] += a * m; r[i] += b * m;
        }
    }
};
} // namespace gk
