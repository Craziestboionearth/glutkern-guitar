// Ein Verzerrer-Modell fuer Amps und Pedale: Vorfilter, drei Roehrenstufen, Klangregler, Endstufe mit Netzteil und Uebernahmeverzerrung, Nachfilter.
// Die Werte je Klang stehen in Voices.h. Sie wurden per Messung an das Verhalten der Vorbilder angepasst.
#pragma once
#include "Dsp.h"

namespace gk
{
struct KnobF { int type; float f, q, lo, hi, olo, ohi; };     // 0 aus, 1 Tiefen, 2 Glocke, 3 Hoehen; Wirkung bei 0 und 10, Mitte neutral; olo/ohi: Pegel im Ganzen
struct Voice
{
    const char* name; float pre[5]; float p[13]; float gain[5], bright[5]; int pos, presPos, masterPre; float masterLaw; KnobF k[4]; float post[46]; float second[2]; float clean = 0, cleanHz = 1000;   // clean: unverzerrter Tiefenanteil parallel, wie im Vorbild des Klon
};
struct BoxVoice { const char* name; int kind; float post[46]; };

inline int voicePeaks() { return 13; }
struct PostFilter   // Hochpass, zwei Tiefpaesse, 13 Glocken
{
    Biquad f[16]; float level = 1;
    void reset() { for (auto& b : f) b.reset(); }
    void set(double sr, const float* v)
    {
        level = std::pow(10.0f, v[0] / 20); f[0].set(Biquad::LowCut, sr, v[1], v[2]); f[1].set(Biquad::HighCut, sr, v[3], v[4]); f[2].set(Biquad::HighCut, sr, v[5], v[6]);
        for (int i = 0; i < 13; ++i) f[3 + i].set(Biquad::Peak, sr, v[7 + 3 * i], v[8 + 3 * i], v[9 + 3 * i]);
    }
    void run(float* d, int n) { for (auto& b : f) b.run(d, n); for (int i = 0; i < n; ++i) d[i] *= level; }
};

struct AdaaTanh
{
    double x1 = 0, F1 = 0; void reset() { x1 = F1 = 0; }
    static double prim(double x) { const double a = std::abs(x); return a + std::log1p(std::exp(-2 * a)) - 0.6931471805599453; }
    double tick(double x) { const double F = prim(x), d = x - x1, y = std::abs(d) > 1e-4 ? (F - F1) / d : std::tanh(0.5 * (x + x1)); x1 = x; F1 = F; return y; }
};

struct VoiceEngine
{
    static constexpr int X = 8;
    juce::dsp::Oversampling<float> os { 1, 3, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
    AdaaTanh s[4]; double b[3] {}, h[3] {}, lp = 0, sag = 0, gv = 0, mv = 0, lv = 0; bool fresh = true; double sr = 48000; const Voice* cur = nullptr; Biquad hp, sh, pk, bri, tone[4]; PostFilter post; Biquad dc; std::vector<float> through; double cz = 0;

    void prepare(double r, int max) { sr = r; os.initProcessing((size_t) max); through.assign((size_t) max, 0); reset(); }
    void reset() { os.reset(); for (auto& x : s) x.reset(); for (int i = 0; i < 3; ++i) b[i] = h[i] = 0; lp = sag = cz = 0; hp.reset(); sh.reset(); pk.reset(); bri.reset(); for (auto& t : tone) t.reset(); post.reset(); dc.reset(); cur = nullptr; fresh = true; }

    static float table(const float* t, float k, bool taper) // fuenf Stuetzstellen; unterhalb von 2,5 wie ein echtes Poti bis fast null
    {
        k = juce::jlimit(0.0f, 1.0f, k); if (taper && k < 0.25f && t[0] < t[1] - 12) return std::max(std::max(t[0], -70.0f), t[1] + 30.0f * std::log10(std::max(k, 1e-3f) * 4));
        const float x = k * 4; const int i = std::min(3, int(x)); return t[i] + (t[i + 1] - t[i]) * (x - float(i));
    }
    static float swing(float v, float lo, float hi) { return v < 0.5f ? lo * (1 - 2 * v) : hi * (2 * v - 1); }

    // Regler 0..1: Gain, Bass, Mitten, Hoehen, Praesenz, Master. levelDb wirkt ganz am Ende.
    void process(float* d, int n, const Voice& V, const float* k, float levelDb)
    {
        const double fs = sr * X; if (cur != &V) { const bool start = fresh; cur = &V; if (start) for (int j = 0; j < 3; ++j) { const double b0 = V.p[1 + 2 * j]; s[j].x1 = b0; s[j].F1 = AdaaTanh::prim(b0); } hp.set(Biquad::LowCut, sr, 20, 0.7); firstOrder(hp, V.pre[0], 0, true); firstOrder(sh, V.pre[2], V.pre[1], false); pk.set(Biquad::Peak, sr, V.pre[4], 0.8, V.pre[3]); wide(pk, V.pre[4], V.pre[3]); post.set(sr, V.post); dc.set(Biquad::LowCut, sr, 12, 0.7); }
        const float br = table(V.bright, k[0], false); bri.set(Biquad::HighShelf, sr, 1200, 0.5, br);
        for (int i = 0; i < 4; ++i) { const auto& q = V.k[i]; const float v = k[1 + i]; const int at = i == 3 ? V.presPos : V.pos; const double r = at == 1 || at == 2 ? fs : sr; const float g = swing(v, q.lo, q.hi); if (q.type) { tone[i].set(q.type == 1 ? Biquad::LowShelf : q.type == 2 ? Biquad::Peak : Biquad::HighShelf, r, q.f, q.q, g); oset[i] = float(std::pow(10.0, swing(v, q.olo, q.ohi) / 20)); } else oset[i] = 1; }
        const double g = std::pow(10.0, (V.p[0] + table(V.gain, k[0], true)) / 20), m = std::pow(10.0, std::max(-80.0, 20.0 * V.masterLaw * std::log10(std::max(1e-3f, k[5]) * 2)) / 20), L = std::pow(10.0, levelDb / 20) * (V.masterPre ? 1 : m), pw = V.p[8] * (V.masterPre ? m : 1);
        if (fresh) { gv = g; mv = pw; lv = L; fresh = false; }
        if (V.clean > 0) { const double c = 1 - std::exp(-6.283185307 * V.cleanHz / sr); for (int i = 0; i < n; ++i) { cz += c * (d[i] - cz); through[(size_t) i] = float(cz * V.clean); } }
        for (int i = 0; i < n; ++i) d[i] = pk.tick(sh.tick(hp.tick(d[i]))); if (std::abs(br) > 0.05f) bri.run(d, n);
        const auto toneRun = [&](int at) { for (int i = 0; i < 4; ++i) if (V.k[i].type && (i == 3 ? V.presPos : V.pos) == at) { tone[i].run(d, n); for (int j = 0; j < n; ++j) d[j] *= oset[i]; } };
        toneRun(0); float* c[] { d }; juce::dsp::AudioBlock<float> blk(c, 1, (size_t) n); auto up = os.processSamplesUp(blk); float* u = up.getChannelPointer(0); const int N = (int) up.getNumSamples();
        const double upk = 1 - std::exp(-1 / (fs * 0.004)), dn = 1 - std::exp(-1 / (fs * 0.055)), sa = 1 - std::exp(-1 / (fs * 0.03)), se = 1 - std::exp(-1 / (fs * 0.18)), hc = 1 - std::exp(-6.283185307 * V.p[6] / fs), lc = 1 - std::exp(-6.283185307 * std::min((double) V.p[7], fs * 0.4) / fs), sm = 1 - std::exp(-1 / (fs * 0.008));
        const double bias[3] { V.p[1], V.p[3], V.p[5] }, t0[3] { std::tanh(bias[0]), std::tanh(bias[1]), std::tanh(bias[2]) }, dr[3] { 1, V.p[2], V.p[4] }, grid = V.p[10], sg = V.p[9], xk = V.p[11], xc = V.p[12]; int at1[4], at2[4], n1 = 0, n2 = 0; for (int i = 0; i < 4; ++i) if (V.k[i].type) { const int at = i == 3 ? V.presPos : V.pos; if (at == 1) at1[n1++] = i; if (at == 2) at2[n2++] = i; }
        for (int i = 0; i < N; ++i)
        {
            gv += (g - gv) * sm; mv += (pw - mv) * sm; double v = u[i] * gv;
            for (int j = 0; j < 3; ++j)
            {
                if (j == 1) for (int q = 0; q < n1; ++q) v = tone[at1[q]].tick(float(v)) * oset[at1[q]];
                v *= dr[j]; const double e = std::min(0.7, std::max(0.0, v - 0.7) * grid); b[j] += (e - b[j]) * (e > b[j] ? upk : dn);
                v = s[j].tick(v + bias[j] - b[j]) - t0[j]; h[j] += hc * (v - h[j]); v -= h[j]; if (j == 1) { lp += lc * (v - lp); v = lp; }
            }
            for (int q = 0; q < n2; ++q) v = tone[at2[q]].tick(float(v)) * oset[at2[q]];
            const double a = std::abs(v); sag += (a - sag) * (a > sag ? sa : se); v *= mv * (1 - sg * std::min(1.0, sag)); if (xk > 0.02) v -= xk * xc * std::tanh(v / xc); u[i] = float(s[3].tick(v));
        }
        os.processSamplesDown(blk); if (V.clean > 0) for (int i = 0; i < n; ++i) d[i] += through[(size_t) i]; toneRun(3); dc.run(d, n); post.run(d, n); const double sl = 1 - std::exp(-1 / (sr * 0.008)); for (int i = 0; i < n; ++i) { lv += (L - lv) * sl; d[i] = float(d[i] * lv); }
    }
private:
    float oset[4] { 1, 1, 1, 1 };
    void firstOrder(Biquad& q, double f, double gainDb, bool high) // bilinear: Hochpass s/(s+w) oder Anhebung (A s + w)/(s + w)
    {
        const double k = std::tan(juce::MathConstants<double>::pi * std::min(f, sr * 0.45) / sr), A = high ? 1 : std::pow(10.0, gainDb / 20), w = high ? 0 : k, a0 = 1 + k; q.b0 = (A + w) / a0; q.b1 = (w - A) / a0; q.b2 = 0; q.a1 = (k - 1) / a0; q.a2 = 0;
    }
    void wide(Biquad& q, double f, double gainDb)              // (1 - w2 + j w P/Q)/(1 - w2 + j w/Q)
    {
        const double k = std::tan(juce::MathConstants<double>::pi * std::min(f, sr * 0.45) / sr), P = std::pow(10.0, gainDb / 20), Q = 0.8, a0 = 1 + k / Q + k * k; q.b0 = (1 + k * P / Q + k * k) / a0; q.b1 = q.a1 = 2 * (k * k - 1) / a0; q.b2 = (1 - k * P / Q + k * k) / a0; q.a2 = (1 - k / Q + k * k) / a0;
    }
};
} // namespace gk
