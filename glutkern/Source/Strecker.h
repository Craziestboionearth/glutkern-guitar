// Backing-Track abspielen: Tempo ohne Tonhoehe, Tonhoehe ohne Tempo, Schleife ohne Knacken. Laeuft im Audio-Thread, belegt dort keinen Speicher.
//
// Verfahren: Phasen-Vocoder. Fuer jedes Stueck Ausgang werden zwei Fenster der Aufnahme verglichen, die genau einen Schritt auseinander liegen;
// ihr Phasenunterschied sagt, wie weit sich jeder Teilton dreht. Teiltoene drehen gemeinsam mit ihrer Spitze, links und rechts gleich, damit
// Klang und Stereobild fest bleiben. Rund um Anschlaege laeuft die Aufnahme in Originalgeschwindigkeit, gedehnt wird dazwischen.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <vector>

namespace gk
{
struct Track
{
    juce::File file; double sr = 48000; int len = 0; std::vector<juce::int16> pcm[2]; std::vector<int> hits;   // hits: Anschlaege in Samples, aufsteigend
    static constexpr int Bars = 1200; std::vector<float> peak;                                                // Spitzen fuer die Wellenform
    double seconds() const { return len / sr; }
    float raw(int c, int i) const { return i < 0 || i >= len ? 0.0f : float(pcm[c][(size_t) i]) * (1.0f / 32768.0f); }
};
struct Loop { bool on = false; int a = 0, b = 0; int length() const { return b - a; } bool operator==(const Loop&) const = default; };

struct SincTable   // Zwischenwerte beim Transponieren
{
    static constexpr int Taps = 24, Phases = 256; std::vector<float> t;
    SincTable() : t(size_t((Phases + 1) * Taps))
    {
        for (int p = 0; p <= Phases; ++p) { double sum = 0; for (int k = 0; k < Taps; ++k) { const double x = k - (Taps / 2 - 1) - double(p) / Phases, y = juce::MathConstants<double>::pi * x, z = x / (Taps / 2), w = std::abs(z) >= 1 ? 0 : 0.42 + 0.5 * std::cos(juce::MathConstants<double>::pi * z) + 0.08 * std::cos(juce::MathConstants<double>::twoPi * z), v = (std::abs(y) < 1e-9 ? 1 : std::sin(y) / y) * w; t[size_t(p * Taps + k)] = float(v); sum += v; } for (int k = 0; k < Taps; ++k) t[size_t(p * Taps + k)] /= float(sum); }
    }
};

// Ein Abspielkopf. Bei jedem Sprung uebernimmt ein zweiter mit kurzer Blende.
class Deck
{
public:
    static const SincTable& sinc() { static const SincTable t; return t; }
    void prepare(double sampleRate)
    {
        sinc();      // hier anlegen, nicht erst im Audio-Thread
        const int order = sampleRate > 70000 ? 13 : 12; N = 1 << order; hop = N / 8; fade = int(sampleRate * 0.010); fft = std::make_unique<juce::dsp::FFT>(order); win.resize((size_t) N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * float(i) / float(N));
        for (int c = 0; c < 2; ++c) { now[c].assign(size_t(2 * N), 0); back[c].assign(size_t(2 * N), 0); old[c].assign(size_t(N + 2), 0); out[c].assign(size_t(4 * N), 0); } norm.assign(size_t(4 * N), 0); mag.assign(size_t(N / 2 + 1), 0); mask = 4 * N - 1;
    }
    void start(double position, bool stretched)
    {
        pos = position; stretch = stretched; wrapped = false; fresh = true; lastHit = -1; done = 0; read = 0; shown = position;
        if (stretch) { for (auto& o : out) std::fill(o.begin(), o.end(), 0.0f); std::fill(norm.begin(), norm.end(), 0.0f); }
    }
    bool stretching() const { return stretch; }
    double position() const { return shown; }        // hoerbare Stelle in Samples der Aufnahme

    void next(const Track& t, const Loop& loop, double speed, double ratio, float& l, float& r)
    {
        if (! stretch) { const int i = int(pos); l = sample(t, loop, 0, i); r = sample(t, loop, 1, i); pos += 1; wrap(loop, pos); shown = pos; return; }
        const double q = speed / ratio; while (read + SincTable::Taps / 2 + 1 >= double(done) - N / 2) frame(t, loop, q, ratio);
        const auto& table = sinc(); const double fl = std::floor(read); const float f = float(read - fl) * SincTable::Phases; const int i = int(juce::int64(fl)) - (SincTable::Taps / 2 - 1), p = int(f); const float g = f - float(p);
        if (p == 0 && g < 1.0e-4f) { l = finished(0, int(juce::int64(fl))); r = finished(1, int(juce::int64(fl))); }
        else { const float* s0 = &table.t[size_t(p * SincTable::Taps)]; const float* s1 = s0 + SincTable::Taps; l = r = 0; for (int k = 0; k < SincTable::Taps; ++k) { const float w = s0[k] + g * (s1[k] - s0[k]); l += w * finished(0, i + k); r += w * finished(1, i + k); } }
        read += ratio; shown = pos - (double(done) - read) * q; if (loop.on && wrapped && loop.length() > 0) while (shown < loop.a) shown += loop.length();
        if (done > (1 << 28)) { const juce::int64 back2 = (done / (4 * N)) * (4 * N) - 4 * N; done -= back2; read -= double(back2); }     // Zaehler bleiben klein
    }

private:
    void wrap(const Loop& loop, double& p) { if (p < loop.a) wrapped = false; if (loop.on && loop.length() > 0 && p >= loop.b) { while (p >= loop.b) p -= loop.length(); wrapped = true; } }
    // Aufnahme so, wie sie mit Schleife klingt: kurz vor B wird das eingeblendet, was vor A steht, der Sprung selbst ist dann nahtlos.
    float sample(const Track& t, const Loop& loop, int c, int i) const
    {
        if (! loop.on || loop.length() <= 0) return t.raw(c, i); const int L = loop.length(); while (i >= loop.b) i -= L; if (wrapped) while (i < loop.a) i += L;
        const int F = std::min(fade, L / 2), d = i - (loop.b - F); if (d < 0 || i < loop.a) return t.raw(c, i); const float w = (float(d) + 0.5f) / float(F); return t.raw(c, i) * (1 - w) + t.raw(c, i - L) * w;
    }
    float finished(int c, int i) const { if (i < 0) return 0; const size_t k = size_t(i & mask); return norm[k] > 0.05f ? out[c][k] / norm[k] : 0.0f; }

    // Verzerrt die Zeit zwischen zwei Anschlaegen so, dass jeder Anschlag genau an seiner Stelle und in Originalgeschwindigkeit klingt.
    double warp(const Track& t, const Loop& loop, double d, double q, int& near) const
    {
        near = -1; if (std::abs(q - 1) < 1.0e-6) return d; const auto it = std::upper_bound(t.hits.begin(), t.hits.end(), int(std::floor(d))); double p = 0, n = t.len; int ph = -1, nh = -1; if (it != t.hits.begin()) p = ph = *std::prev(it); if (it != t.hits.end()) n = nh = *it;
        if (loop.on && d < loop.b && n >= loop.b) { n = loop.b; nh = loop.a == 0 || std::binary_search(t.hits.begin(), t.hits.end(), loop.a) ? loop.a : -1; } if (loop.on && d >= loop.a && p < loop.a) { p = loop.a; ph = -1; }
        const double G = n - p, z = std::min(double(N / 4), 0.35 * G / std::max(1.0, q)), a = z * q; if (G < 8) return d;      // z: Zone in der Aufnahme, a: dieselbe Zone auf der gedehnten Achse
        if (d - p < a) { near = ph; return p + (d - p) / q; } if (n - d < a) { near = nh; return n - (n - d) / q; } return p + z + (d - p - a) * (G - 2 * z) / (G - 2 * a);
    }
    void load(const Track& t, const Loop& loop, int start, std::vector<float>* dst) const
    {
        const bool plain = ! loop.on || (start + N < loop.b - fade && (! wrapped || start >= loop.a));
        for (int c = 0; c < 2; ++c) { float* d = dst[c].data(); if (plain) for (int i = 0; i < N; ++i) d[i] = win[(size_t) i] * t.raw(c, start + i); else for (int i = 0; i < N; ++i) d[i] = win[(size_t) i] * sample(t, loop, c, start + i); std::fill(d + N, d + 2 * N, 0.0f); fft->performRealOnlyForwardTransform(d, true); }
    }
    void frame(const Track& t, const Loop& loop, double q, double ratio)
    {
        int near = -1; const int at = juce::roundToInt(warp(t, loop, pos, q, near)) - N / 2, H = N / 2; load(t, loop, at, now); const bool reset = fresh || (near >= 0 && near != lastHit); if (near >= 0) lastHit = near;
        if (! reset)
        {
            load(t, loop, at - hop, back); for (int k = 0; k <= H; ++k) { const float* a = &now[0][size_t(2 * k)]; const float* b = &now[1][size_t(2 * k)]; mag[(size_t) k] = a[0] * a[0] + a[1] * a[1] + b[0] * b[0] + b[1] * b[1]; }
            const auto m = [this, H](int k) { return k < 0 || k > H ? -1.0f : mag[(size_t) k]; }; const auto turn = [&](int from, int to, int pk)
            {
                const int c = now[0][size_t(2 * pk)] * now[0][size_t(2 * pk)] + now[0][size_t(2 * pk + 1)] * now[0][size_t(2 * pk + 1)] >= mag[(size_t) pk] * 0.5f ? 0 : 1; const float yr = old[c][size_t(2 * pk)], yi = old[c][size_t(2 * pk + 1)], xr = back[c][size_t(2 * pk)], xi = back[c][size_t(2 * pk + 1)];
                float cr = yr * xr + yi * xi, ci = yi * xr - yr * xi; const float s = std::sqrt(cr * cr + ci * ci); if (s < 1.0e-12f) return; cr /= s; ci /= s; for (int e = 0; e < 2; ++e) for (int k = from; k < to; ++k) { float* z = &now[e][size_t(2 * k)]; const float re = z[0] * cr - z[1] * ci, im = z[0] * ci + z[1] * cr; z[0] = re; z[1] = im; }
            };
            int from = 0, pk = -1, low = 0; for (int k = 0; k <= H; ++k)      // Grenze zwischen zwei Spitzen: das Tal dazwischen
            {
                const float v = m(k); if (pk >= 0 && v < m(low)) low = k; if (v >= m(k - 1) && v > m(k + 1) && v >= m(k - 2) && v > m(k + 2)) { if (pk >= 0) { turn(from, low, pk); from = low; } pk = k; low = k; }
            }
            if (pk >= 0) turn(from, H + 1, pk);
        }
        fresh = false; if (ratio > 1) { const int top = int(float(H) / float(ratio)); for (int c = 0; c < 2; ++c) std::fill(now[c].begin() + 2 * top, now[c].begin() + 2 * (H + 1), 0.0f); }   // was ueber die halbe Abtastrate steigen wuerde, faellt weg
        const juce::int64 s0 = done - N / 2; for (int i = N - hop; i < N; ++i) { const size_t k = size_t((s0 + i) & mask); out[0][k] = out[1][k] = norm[k] = 0; }
        for (int c = 0; c < 2; ++c) { std::copy(now[c].begin(), now[c].begin() + N + 2, old[c].begin()); fft->performRealOnlyInverseTransform(now[c].data()); }
        for (int i = 0; i < N; ++i) if (s0 + i >= 0) { const size_t k = size_t((s0 + i) & mask); const float w = win[(size_t) i]; out[0][k] += w * now[0][(size_t) i]; out[1][k] += w * now[1][(size_t) i]; norm[k] += w * w; }
        done += hop; pos += hop * q; wrap(loop, pos);
    }

    std::unique_ptr<juce::dsp::FFT> fft; int N = 4096, hop = 512, fade = 480, mask = 0, lastHit = -1; bool stretch = false, wrapped = false, fresh = true;
    double pos = 0, read = 0, shown = 0; juce::int64 done = 0;       // done: Mitte des naechsten Fensters im gedehnten Signal, read: Lesestelle darin
    std::vector<float> win, now[2], back[2], old[2], out[2], norm, mag;
};
} // namespace gk
