// Harmonizer: hoert auf den gespielten Ton, kennt die Tonart und setzt bis zu zwei Stimmen auf die passende Leiterstufe, etwa echte Terzen
// fuer zweistimmige Leads. Bei Akkorden oder unklarem Ton bleibt der letzte Abstand stehen. Wird aus Blocks.h eingebunden.
#pragma once
#include "Transpose.h"

namespace gk
{
// Tonhoehe eines einzelnen Tons, laufend: Aehnlichkeit des Signals mit sich selbst auf etwa 12 kHz, Fenster so kurz wie der Ton es erlaubt
struct PitchEar
{
    static constexpr int Size = 1024, MaxLag = 340, MinWin = 64, Hop = 32; double fs = 12000; int D = 4, dc = 0, hc = 0, w = 0; float ring[Size] {}, s[MaxLag + 2] {}; Biquad lp[2]; float note = -1, last = -1; int agree = 0;
    void prepare(double sr) { D = std::max(1, int(std::lround(sr / 12000))); fs = sr / D; lp[0].set(Biquad::HighCut, sr, 2600, 0.54); lp[1].set(Biquad::HighCut, sr, 2600, 1.31); reset(); }
    void reset() { std::fill(ring, ring + Size, 0.0f); for (auto& b : lp) b.reset(); dc = hc = w = agree = 0; note = last = -1; }
    // true: note (MIDI-Nummer mit Nachkommastellen) ist frisch gemessen
    bool push(float x)
    {
        x = lp[1].tick(lp[0].tick(x)); if (++dc < D) return false; dc = 0; ring[w] = x; w = (w + 1) & (Size - 1); if (++hc < Hop) return false; hc = 0; const float n = measure();
        if (n < 0) { agree = 0; return false; } agree = last >= 0 && std::abs(n - last) < 0.6f ? agree + 1 : 0; last = n; if (agree < 1) return false; note = n; return true;
    }
    float measure()
    {
        float x[2 * MaxLag + 4]; const int N = 2 * MaxLag + 2; for (int i = 0; i < N; ++i) x[i] = ring[(w - 1 - i) & (Size - 1)];      // x[0] ist das neueste
        const int lo = std::max(6, int(fs / 1400)); float top = 0, sum[2 * MaxLag + 4]; sum[0] = 0; for (int i = 0; i < N; ++i) sum[i + 1] = sum[i] + x[i] * x[i]; if (sum[MinWin] < 4.0e-7f * MinWin) return -1;
        for (int t = lo - 1; t <= MaxLag; ++t) { const int W = std::max((int) MinWin, t); const float* y = x + t; float q[8] {}; int i = 0; for (; i + 8 <= W; i += 8) for (int j = 0; j < 8; ++j) q[j] += x[i + j] * y[i + j]; float r = 0; for (; i < W; ++i) r += x[i] * y[i]; for (float a : q) r += a; s[t] = 2 * r / (sum[W] + sum[t + W] - sum[t] + 1e-12f); }
        const auto peak = [&](int t) { return s[t] >= s[t - 1] && s[t] > s[t + 1]; }; for (int t = lo; t < MaxLag; ++t) if (peak(t)) top = std::max(top, s[t]); if (top < 0.88f) return -1;
        for (int t = lo; t < MaxLag; ++t) if (peak(t) && s[t] > 0.94f * top)
        {
            const auto fine = [&](int q) { const float a = s[q - 1], b = s[q], c = s[q + 1], d = a - 2 * b + c; return double(q) + (d < -1e-9f ? 0.5 * (a - c) / d : 0.0); }; double per = fine(t);
            for (int k = 2; k * per < 110; ++k) { int q = int(std::lround(k * per)); if (q + 2 >= MaxLag) break; if (s[q + 1] > s[q]) ++q; else if (s[q - 1] > s[q]) --q; if (! peak(q) || s[q] < 0.9f) break; per = fine(q) / k; }      // hohe Toene ueber mehrere Perioden genauer bestimmen
            return float(69 + 12 * std::log2(fs / per / 440.0));
        }
        return -1;
    }
};

struct Harmony
{
    static constexpr int NumScales = 8, NumSteps = 13, Off = 6;
    static const int* scale(int k) { static const int t[NumScales][7] { { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 6, 7, 9, 11 }, { 0, 2, 4, 5, 7, 9, 10 }, { 0, 1, 4, 5, 7, 8, 10 } }; return t[juce::jlimit(0, NumScales - 1, k)]; }
    static int steps(int i) { static const int t[NumSteps] { -7, -6, -5, -4, -3, -2, 0, 2, 3, 4, 5, 6, 7 }; return t[juce::jlimit(0, NumSteps - 1, i)]; }
    // Halbtoene, um die der Halbton pc (0 = Grundton) versetzt wird. Leiterfremde Toene nehmen den Abstand des Nachbarn, mit dem die zweite Stimme in der Leiter bleibt.
    static int shift(int pc, int kind, int st)
    {
        const int* s = scale(kind); const auto from = [&](int d) { int q = d + st, o = 0; while (q < 0) { q += 7; o -= 12; } while (q > 6) { q -= 7; o += 12; } return s[q] + o - s[d]; }; pc = ((pc % 12) + 12) % 12;
        int lower = 0; for (int d = 0; d < 7; ++d) { if (s[d] == pc) return from(d); if (s[d] < pc) lower = d; } const int a = from(lower), b = from((lower + 1) % 7), t = (pc + a + 24) % 12; for (int d = 0; d < 7; ++d) if (s[d] == t) return a; return b;
    }
    // Dazwischen (Bending, Slide) wandert der Abstand mit; rund um jeden Halbton steht er fest, damit Vibrato und leichte Verstimmung nichts verschieben.
    static float bend(float note, int root, int kind, int st)
    {
        const float x = note - float(root), f = std::floor(x), u = juce::jlimit(0.0f, 1.0f, (x - f - 0.36f) / 0.28f); const int a = shift(int(f), kind, st), b = shift(int(f) + 1, kind, st); return float(a) + float(b - a) * u * u * (3 - 2 * u);
    }
    double sr = 48000; PitchEar ear; Transposer voice[2]; float at[2] {}; bool live[2] {}; Glide gain[3]; std::atomic<int> heard { -1 }, sung[2] { { -1 }, { -1 } }; int quiet = 0;
    void prepare(double s) { sr = s; ear.prepare(s); for (auto& v : voice) { v.coarse = 0.04f; v.prepare(s); } reset(); }
    void reset() { ear.reset(); for (int k = 0; k < 2; ++k) { voice[k].reset(); live[k] = false; } heard = sung[0] = sung[1] = -1; quiet = 1 << 20; }
    // p: Grundton, Tonleiter, Stimme 1, Pegel 1, Stimme 2, Pegel 2, Original
    void process(float* l, int n, const float* p, const float* di)
    {
        const int root = int(p[0]), kind = int(p[1]), st[] { steps(int(p[2])), steps(int(p[4])) }; const float g[] { p[3] * 0.01f, p[5] * 0.01f }, k = 1 - std::exp(-1 / float(sr * 0.004)); float want[2]; const float ref = ear.note < 0 ? float(root) : ear.note;
        const auto aim = [&](float note) { for (int v = 0; v < 2; ++v) want[v] = st[v] == 0 ? 0.07f : bend(note, root, kind, st[v]); }; aim(ref);
        for (int v = 0; v < 2; ++v) { const bool on = g[v] > 0; if (on && ! live[v]) { voice[v].reset(); at[v] = want[v]; } live[v] = on || gain[1 + v].v > 1e-4f; }
        for (int i = 0; i < n; ++i)
        {
            const float x = l[i]; if (ear.push(di ? di[i] : x)) { aim(ear.note); quiet = 0; } else ++quiet;
            float y = x * gain[0].to(p[6] * 0.01f, 0.002f); for (int v = 0; v < 2; ++v) { const float a = gain[1 + v].to(g[v], 0.002f); if (! live[v]) continue; at[v] += (want[v] - at[v]) * k; if (std::abs(want[v] - at[v]) < 0.002f) at[v] = want[v]; y += a * voice[v].tick(x, at[v]); } l[i] = y;
        }
        quiet = std::min(quiet, 1 << 28); const bool now = ear.note >= 0 && quiet < sr * 0.25; const int nt = now ? int(std::lround(ear.note)) : -1; heard = nt; for (int v = 0; v < 2; ++v) sung[v] = now && g[v] > 0 ? nt + (st[v] == 0 ? 0 : shift(nt - root, kind, st[v])) : -1;
    }
};
} // namespace gk
