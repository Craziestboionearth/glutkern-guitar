// Klangbausteine von Glutkern. Alles hier ist echtzeitsicher (keine Allokation in process()).
#pragma once
#include <mutex>
#include <juce_dsp/juce_dsp.h>
#ifdef _WIN32      // NAM holt windows.h herein. Ohne diese Teile und Makros, sonst heissen Rectangle, near und andere dort etwas anderes
 #define NOGDI
 #define NOUSER
#endif
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"
// Der Resampler stammt aus dem iPlug-Umfeld und erwartet diese beiden Konstanten.
namespace iplug { static constexpr double PI = 3.14159265358979323846; }
#ifndef DEFAULT_BLOCK_SIZE
 #define DEFAULT_BLOCK_SIZE 1024
#endif
#include "dsp/ResamplingContainer/ResamplingContainer.h"
#ifdef _WIN32
 #undef near
 #undef far
 #undef small
 #undef DELETE
 #undef Yield
 #undef ERROR
#endif

namespace gk
{
inline float db(float d) { return juce::Decibels::decibelsToGain(d, -120.0f); }

struct Biquad
{
    // Doppelte Genauigkeit: tiefe Eckfrequenzen erzeugen sonst Rundungsrauschen, das ein High-Gain-Amp hoerbar macht.
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    float tick(float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return float(y);
    }
    void run(float* d, int n) { for (int i = 0; i < n; ++i) d[i] = tick(d[i]); }
    enum Type { LowCut, HighCut, LowShelf, HighShelf, Peak };
    void set(Type t, double sr, double f, double q, double gainDb = 0)
    {
        f = juce::jlimit(10.0, sr * 0.49, f);
        const double w = juce::MathConstants<double>::twoPi * f / sr, c = std::cos(w), s = std::sin(w), al = s / (2 * q);
        const double A = std::pow(10.0, gainDb / 40.0), r = 2 * std::sqrt(A) * al;
        double n0, n1, n2, d0, d1, d2;
        switch (t)
        {
            case LowCut:   n0 = (1 + c) / 2; n1 = -(1 + c); n2 = n0; d0 = 1 + al; d1 = -2 * c; d2 = 1 - al; break;
            case HighCut:  n0 = (1 - c) / 2; n1 = 1 - c;    n2 = n0; d0 = 1 + al; d1 = -2 * c; d2 = 1 - al; break;
            case LowShelf: n0 = A * ((A + 1) - (A - 1) * c + r); n1 = 2 * A * ((A - 1) - (A + 1) * c); n2 = A * ((A + 1) - (A - 1) * c - r);
                           d0 = (A + 1) + (A - 1) * c + r; d1 = -2 * ((A - 1) + (A + 1) * c); d2 = (A + 1) + (A - 1) * c - r; break;
            case HighShelf:n0 = A * ((A + 1) + (A - 1) * c + r); n1 = -2 * A * ((A - 1) + (A + 1) * c); n2 = A * ((A + 1) + (A - 1) * c - r);
                           d0 = (A + 1) - (A - 1) * c + r; d1 = 2 * ((A - 1) - (A + 1) * c); d2 = (A + 1) - (A - 1) * c - r; break;
            default:       n0 = 1 + al * A; n1 = -2 * c; n2 = 1 - al * A; d0 = 1 + al / A; d1 = -2 * c; d2 = 1 - al / A; break;
        }
        b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
    }
};

// Schaltet einen Baustein ohne Knacken an/aus; im Aus-Zustand kostet er nichts.
struct Fader
{
    juce::SmoothedValue<float> g;
    std::vector<float> dry[2];
    void prepare(double sr, int block, bool on)
    {
        g.reset(sr, 0.012);
        g.setCurrentAndTargetValue(on ? 1.0f : 0.0f);
        for (auto& d : dry) d.assign((size_t) block, 0.0f);
    }
    template <typename Fn, typename ResetFn>
    void run(bool on, float* const* ch, int nCh, int n, Fn&& fn, ResetFn&& rst)
    {
        const float target = on ? 1.0f : 0.0f;
        if (g.getTargetValue() != target)
        {
            if (on && ! g.isSmoothing()) rst();
            g.setTargetValue(target);
        }
        if (! g.isSmoothing()) { if (on) fn(); return; }
        for (int c = 0; c < nCh; ++c) std::copy(ch[c], ch[c] + n, dry[c].begin());
        fn();
        for (int i = 0; i < n; ++i)
        {
            const float w = g.getNextValue();
            for (int c = 0; c < nCh; ++c) ch[c][i] = dry[c][(size_t) i] + w * (ch[c][i] - dry[c][(size_t) i]);
        }
    }
};

// Misst am trockenen Signal, daempft hinter dem Amp: so verschwindet auch das Amp-Rauschen.
// Oeffnet an der Schwelle, schliesst aber erst, wenn der Ton im Grundrauschen verschwunden ist: Noten klingen ganz aus.
// Wird die Saite abgedaempft (schneller Abfall), schliesst es sofort an der Schwelle und bleibt so straff.
struct Gate
{
    static constexpr int H = 10; double sr = 48000, acc = 0; float env = 0, gain = 1, floorDb = -120, hist[H] {}, lastDb = -120; bool open = true, muted = false; int hold = 0, cnt = 0, age = 0, pos = 0;
    void prepare(double s) { sr = s; acc = 0; env = 0; gain = 1; floorDb = lastDb = -120; open = true; muted = false; hold = cnt = age = pos = 0; }
    void compute(const float* in, float* g, int n, float thrDb, float relMs)
    {
        const float on = db(thrDb), off = db(thrDb - 6.0f), dec = std::exp(-1.0f / float(sr * 0.012));
        const float atk = 1 - std::exp(-1.0f / float(sr * 0.0006)), rel = 1 - std::exp(-1.0f / float(sr * relMs * 0.001)); const int span = int(sr * 0.1);
        float shut = muted ? off : std::min(off, db(std::max(floorDb + 12.0f, thrDb - 45.0f)));
        for (int i = 0; i < n; ++i)
        {
            const float x = in[i]; env = std::max(std::abs(x), env * dec); acc += double(x) * x;
            if (++cnt >= span) { step(float(10 * std::log10(acc / cnt + 1e-14)), thrDb); acc = 0; cnt = 0; shut = muted ? off : std::min(off, db(std::max(floorDb + 12.0f, thrDb - 45.0f))); }
            if (env > on) { if (! open) age = 0; open = true; muted = false; hold = int(sr * 0.03); }
            else if (env < shut) { if (hold > 0) --hold; else open = false; }
            gain += ((open ? 1.0f : 0.0f) - gain) * (open ? atk : rel);
            g[i] = gain;
        }
    }
    void step(float lev, float thrDb)      // alle 100 ms
    {
        const float fall = lastDb - lev; lastDb = lev;
        if (! open) { floorDb += (lev - floorDb) * (lev < floorDb ? 1.0f : 0.3f); age = 0; return; }
        floorDb = std::min(floorDb, lev); if (age > 0 && fall > 6.0f) muted = true; hist[pos] = lev; pos = (pos + 1) % H; if (++age < H || lev > thrDb - 9) return;
        float a = 0, b = 0; for (int k = 0; k < H / 2; ++k) { a += hist[(pos + k) % H]; b += hist[(pos + H / 2 + k) % H]; }
        if ((a - b) / (H / 2) < 0.5f) { floorDb = b / (H / 2); open = false; }     // faellt nicht mehr ab: das ist Rauschen, kein Ton
    }
    bool closed() const { return ! open && gain < 1.0e-5f; }
};

// Mitlernender Rauschfilter ohne Latenz. Merkt sich in Spielpausen das Rauschen und Brummen je Frequenzbereich und blendet einen Bereich erst aus,
// wenn der Ton dort im Rauschen verschwunden ist. Offene Baender ergeben zusammen exakt das Original.
struct Denoise
{
    static constexpr int B = 8, H = 6; double sr = 48000; Biquad split[B - 1], lo[B][2], hi[B][2]; float env[B] {}, g[B] {}, want[B] {}, noise[B], hist[B][H] {}, mix = 0; double sum[B] {}; int cnt = 0, age = 0, pos = 0; std::atomic<bool> learned { false };
    static constexpr int R = 4096, L = 25; float ring[R] {}, slow[B][L] {}; int rp = 0, dec = 8, dc = 0, slowAge = 0, sp = 0; Biquad lp[2];      // Tonerkennung, auf etwa 6 kHz heruntergerechnet
    Denoise() { std::fill(noise, noise + B, -110.0f); }
    void prepare(double s)
    {
        sr = s; static const double f[B - 1] { 90, 180, 360, 720, 1440, 2880, 5760 }; for (int b = 0; b < B - 1; ++b) { split[b].set(Biquad::HighCut, sr, f[b], 0.707); split[b].reset(); }
        for (int b = 0; b < B; ++b) for (int k = 0; k < 2; ++k) { lo[b][k].reset(); hi[b][k].reset(); lo[b][k].set(Biquad::LowCut, sr, b ? f[b - 1] : 15, 0.8); hi[b][k].set(Biquad::HighCut, sr, b < B - 1 ? f[b] : 16000, 0.8); }
        for (int b = 0; b < B; ++b) { env[b] = 0; g[b] = want[b] = 1; sum[b] = 0; } cnt = age = pos = 0; dec = std::max(1, int(std::lround(sr / 6000))); for (auto& q : lp) { q.set(Biquad::HighCut, sr, 1800, 0.707); q.reset(); } std::fill(ring, ring + R, 0.0f); rp = dc = slowAge = sp = 0;
    }
    void process(float* d, int n, bool on)
    {
        if (! on && mix <= 0) return; const float rel = std::exp(-1.0f / float(sr * 0.045)), up = 1 - std::exp(-1.0f / float(sr * 0.0005)), down = 1 - std::exp(-1.0f / float(sr * 0.09)), mk = 1.0f / float(sr * 0.02); const int span = int(sr * 0.1);
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i]; { const float q = lp[1].tick(lp[0].tick(x)); if (++dc >= dec) { dc = 0; ring[rp] = q; rp = (rp + 1) & (R - 1); } } float prev = 0, y = 0; const bool look = (i & 7) == 0 || i == n - 1;
            for (int b = 0; b < B; ++b)
            {
                const float s = b < B - 1 ? split[b].tick(x) : x, part = s - prev; prev = s; float z = x; if (b > 0) for (auto& q : lo[b]) z = q.tick(z); if (b < B - 1) for (auto& q : hi[b]) z = q.tick(z);
                env[b] = std::max(std::abs(z), env[b] * rel); if (look) { const float l = juce::Decibels::gainToDecibels(env[b], -150.0f); want[b] = db(-juce::jlimit(0.0f, 100.0f, 8 * (noise[b] + 11 - l))); }
                sum[b] += env[b]; g[b] += (want[b] - g[b]) * (want[b] > g[b] ? up : down); y += part * g[b];
            }
            mix = juce::jlimit(0.0f, 1.0f, mix + (on ? mk : -mk)); d[i] = x + (y - x) * mix;
            if (++cnt >= span) { frame(); cnt = 0; }
        }
    }
    // Bleibt nach Abzug von allem, was sich mit 'period' wiederholt (Netzbrummen), eine Tonhoehe uebrig?
    bool pitched(double period) const
    {
        const double fs = sr / dec; const int N = int(fs * 0.28), D = int(std::lround(fs * period)), l0 = int(fs * 0.0012), l1 = int(fs * 0.0135); const auto at = [&](int k) { return ring[(rp - 1 - k + 2 * R) & (R - 1)] - ring[(rp - 1 - k - D + 2 * R) & (R - 1)]; };
        float r[2400]; const int M = std::min(2400, N + l1); for (int k = 0; k < M; ++k) r[k] = at(k); float best = 0; for (int l = l0; l <= l1; ++l) { float xy = 0, xx = 1e-20f, yy = 1e-20f; for (int k = 0; k + l < M; ++k) { xy += r[k] * r[k + l]; xx += r[k] * r[k]; yy += r[k + l] * r[k + l]; } best = std::max(best, xy / std::sqrt(xx * yy)); } return best > 0.3f;
    }
    void frame()        // alle 100 ms: klingt der Eingang gleichmaessig leise, ist es Rauschen
    {
        int calm = 0; float mean[B]; bool quiet = true; for (int b = 0; b < B; ++b) { hist[b][pos] = juce::Decibels::gainToDecibels(float(sum[b] / cnt), -150.0f); sum[b] = 0; } pos = (pos + 1) % H; age = std::min(age + 1, H);
        for (int b = 0; b < B; ++b)
        {
            float a = 0, c = 0, lowest = 99, highest = -200; for (int k = 0; k < H; ++k) { const float v = hist[b][(pos + k) % H]; (k < H / 2 ? a : c) += v / (H / 2); lowest = std::min(lowest, v); highest = std::max(highest, v); }
            mean[b] = 0.5f * (a + c); if (std::abs(a - c) < 0.8f && highest - lowest < 4.0f) ++calm; quiet = quiet && mean[b] < -42; if (age >= H) noise[b] = std::max(-125.0f, std::min(noise[b], highest));
        }
        // Rauschen ist gleichmaessig leise UND hat keine Tonhoehe. Starkes Brummen darf sich auch ueber lange, voellig gleichbleibende Zeit verraten; eine Saite wird immer leiser.
        bool louder = false, still = slowAge >= L; for (int b = 0; b < B; ++b) { slow[b][sp] = hist[b][(pos + H - 1) % H]; louder = louder || mean[b] > noise[b] + 1; } sp = (sp + 1) % L; slowAge = std::min(slowAge + 1, L);
        for (int b = 0; b < B && still; ++b) { float a = 0, c = 0; for (int k = 0; k < L; ++k) (k < L / 2 ? a : c) += slow[b][(sp + k) % L] / (k < L / 2 ? L / 2 : L - L / 2); still = std::abs(a - c) < 0.4f && mean[b] < -55; }
        if (age >= H && quiet && calm >= B - 1 && (! louder || still || ! (pitched(0.1) || (pitched(0.02) && pitched(1.0 / 60))))) { for (int b = 0; b < B; ++b) noise[b] = std::max(-125.0f, mean[b]); learned = true; }
    }
};

// Eigener Overdrive: strafft den Bass vor der weichen, leicht unsymmetrischen Begrenzung (4x Oversampling).
struct Drive
{
    juce::dsp::Oversampling<float> os { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
    Biquad hp, tone, dc; double sr = 48000; float amt = -1, ton = -1;
    juce::SmoothedValue<float> pre, post; double x1 = 0, F1 = 0;
    static double curve(double x) { return std::tanh(x) + 0.08 * x / (1 + std::abs(x)); }
    static double prim(double x) { const double a = std::abs(x); return a + std::log1p(std::exp(-2 * a)) - 0.6931471805599453 + 0.08 * (a - std::log1p(a)); }
    void prepare(double s, int block)
    {
        sr = s; os.initProcessing((size_t) block); amt = ton = -1;
        dc.set(Biquad::LowCut, sr, 15, 0.707); pre.reset(sr * 4, 0.02); post.reset(sr, 0.02); reset();
    }
    void reset() { os.reset(); hp.reset(); tone.reset(); dc.reset(); x1 = 0; F1 = prim(0); }
    void process(float* d, int n, float a, float t, float lvlDb)
    {
        if (a != amt) { amt = a; hp.set(Biquad::LowCut, sr, 90 + 45 * a, 0.6); }
        if (t != ton) { ton = t; tone.set(Biquad::HighCut, sr, 900 * std::pow(2.0, t * 0.36), 0.65); }
        pre.setTargetValue(db(4 + 3.4f * a)); post.setTargetValue(db(lvlDb - 3 - 1.3f * a));
        hp.run(d, n);
        float* ch[] { d }; juce::dsp::AudioBlock<float> b(ch, 1, (size_t) n);
        auto up = os.processSamplesUp(b); float* u = up.getChannelPointer(0);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            // Stammfunktions-Verfahren (ADAA): glaettet die Kennlinie zwischen zwei Samples und
            // senkt Aliasing deutlich billiger als noch mehr Oversampling.
            const double x = double(u[i]) * pre.getNextValue() + 0.12, F = prim(x), dx = x - x1;
            u[i] = float(std::abs(dx) > 1.0e-4 ? (F - F1) / dx : curve(0.5 * (x + x1)));
            x1 = x; F1 = F;
        }
        os.processSamplesDown(b);
        dc.run(d, n); tone.run(d, n);
        for (int i = 0; i < n; ++i) d[i] *= post.getNextValue();
    }
};

// Ein geladenes NAM-Modell inklusive Abtastratenwandlung.
struct Amp
{
    std::unique_ptr<nam::DSP> model;
    std::unique_ptr<::dsp::ResamplingContainer<float, 1, 12>> rs;
    std::vector<float> tmp; float norm = 1; bool hasEco = false;
    static std::filesystem::path pathOf(const juce::File& f)
    {
       #if JUCE_WINDOWS
        return std::filesystem::path(f.getFullPathName().toWideCharPointer());      // sonst scheitern Umlaute im Dateinamen
       #else
        return std::filesystem::path(f.getFullPathName().toStdString());
       #endif
    }
    static std::unique_ptr<Amp> load(const juce::File& f, double sr, int block, bool eco)
    {
        auto a = std::make_unique<Amp>();
        nam::DspLoadOptions o; o.prewarm = false;
        a->model = nam::get_dsp(pathOf(f), o);
        if (a->model->NumInputChannels() != 1 || a->model->NumOutputChannels() != 1)
            throw std::runtime_error("Nur Mono-Modelle werden unterstuetzt");
        a->model->SetPrewarmOnReset(true);
        if (auto* s = dynamic_cast<nam::SlimmableModel*>(a->model.get()))
        {
            a->hasEco = ! s->GetSlimmableSizeBreakpoints().empty();
            s->SetSlimmableSize(eco ? 0.0 : 1.0);
        }
        double msr = a->model->GetExpectedSampleRate(); if (msr <= 0) msr = 48000;
        int inner = block;
        if (std::abs(msr - sr) > 1)
        {
            static std::once_flag tables; std::call_once(tables, [] { std::make_unique<::dsp::LanczosResampler<float, 1, 12>>(48000.0f, 44100.0f); });      // seine Tabellen fuellt sonst der erste, der kommt, auch zwei Threads zugleich. Er ist 1 MB gross, zu viel fuer den Stapel eines Threads
            a->rs = std::make_unique<::dsp::ResamplingContainer<float, 1, 12>>(msr);
            const int room = std::max(block, 256);      // Reset spielt sich mit rund 40 Samples Stille ein und liest bei kleineren Puffern ueber deren Ende hinaus: lautes Knacken beim Start
            a->rs->Reset(sr, room);
            inner = int(std::ceil(room * msr / sr)) + 8;
        }
        a->model->Reset(msr, inner);
        a->norm = a->model->HasLoudness() ? db(juce::jlimit(-30.0f, 30.0f, float(-18.0 - a->model->GetLoudness()))) : 1.0f;
        a->tmp.assign((size_t) block, 0.0f);
        return a;
    }
    int latency() const { return rs ? rs->GetLatency() : 0; }
    void process(float* d, int n)
    {
        if (! model) return;                        // leerer Platz: Signal laeuft durch
        float* in[] { d }; float* out[] { tmp.data() };
        if (rs) rs->ProcessBlock(in, out, n, [this](float** i, float** o, int m) { model->process(i, o, m); });
        else model->process(in, out, n);
        for (int i = 0; i < n; ++i) d[i] = tmp[(size_t) i] * norm;
    }
};

struct Eq
{
    Biquad f[5][2]; float last[6] {}; double sr = 48000;
    void prepare(double s) { sr = s; std::fill(last, last + 6, -999.0f); reset(); }
    void reset() { for (auto& x : f) for (auto& y : x) y.reset(); }
    // v: Bass, Mitten, Mittenfrequenz, Hoehen, Low Cut, High Cut
    void copyLeftToRight() { for (auto& x : f) x[1] = x[0]; }
    void process(float* const* d, int nCh, int n, const float* v)
    {
        // Werte gleiten in Teilbloecken von 32 Samples, damit Reglerfahrten nicht zippern.
        for (int p = 0; p < n; p += 32)
        {
            bool ch[6];
            for (int i = 0; i < 6; ++i)
            {
                if (last[i] == -999.0f) { last[i] = v[i]; ch[i] = true; continue; }
                const float diff = v[i] - last[i]; ch[i] = diff != 0;
                last[i] = std::abs(diff) < 0.001f * std::max(1.0f, std::abs(v[i])) ? v[i] : last[i] + diff * 0.08f;
            }
            if (ch[4]) f[0][0].set(Biquad::LowCut, sr, last[4], 0.707);
            if (ch[0]) f[1][0].set(Biquad::LowShelf, sr, 140, 0.7, last[0]);
            if (ch[1] || ch[2]) f[2][0].set(Biquad::Peak, sr, last[2], 0.8, last[1]);
            if (ch[3]) f[3][0].set(Biquad::HighShelf, sr, 3200, 0.7, last[3]);
            if (ch[5]) f[4][0].set(Biquad::HighCut, sr, last[5], 0.707);
            for (auto& x : f)
            {
                auto& a = x[0]; auto& b = x[1]; b.b0 = a.b0; b.b1 = a.b1; b.b2 = a.b2; b.a1 = a.a1; b.a2 = a.a2;
                for (int c = 0; c < nCh; ++c) x[c].run(d[c] + p, std::min(32, n - p));
            }
        }
    }
};

struct Echo
{
    std::vector<float> buf[2]; int w = 0, mask = 0; double sr = 48000; float t = 0, lp[2] {}, hp[2] {};
    juce::SmoothedValue<float> mix;
    void prepare(double s)
    {
        sr = s; const int len = juce::nextPowerOfTwo(int(sr * 1.3) + 8); mask = len - 1;
        for (auto& b : buf) b.assign((size_t) len, 0.0f);
        mix.reset(sr, 0.02); t = 0; reset();
    }
    void reset() { for (auto& b : buf) std::fill(b.begin(), b.end(), 0.0f); lp[0] = lp[1] = hp[0] = hp[1] = 0; }
    float read(int c, float dl) const
    {
        const int i = int(dl); const float fr = dl - float(i);
        return buf[c][size_t((w - i) & mask)] * (1 - fr) + buf[c][size_t((w - i - 1) & mask)] * fr;
    }
    float process(float* l, float* r, int n, float ms, float fb, float mx, juce::SmoothedValue<float>& send)
    {
        float pk = 0;
        const float target = float(sr) * ms * 0.001f; if (t == 0) t = target;
        const float k = 1 - std::exp(-1.0f / float(sr * 0.09)), a = 1 - std::exp(-6.2832f * 4200 / float(sr)), h = 1 - std::exp(-6.2832f * 110 / float(sr));
        mix.setTargetValue(mx);
        for (int i = 0; i < n; ++i)
        {
            t += (target - t) * k;
            float a0 = read(0, t), a1 = read(1, t);
            lp[0] += a * (a0 - lp[0]); lp[1] += a * (a1 - lp[1]);
            hp[0] += h * (lp[0] - hp[0]); hp[1] += h * (lp[1] - hp[1]);
            const float y0 = lp[0] - hp[0], y1 = lp[1] - hp[1];
            buf[0][(size_t) w] = 0.5f * (l[i] + r[i]) * send.getNextValue() + y1 * fb;   // Pingpong
            buf[1][(size_t) w] = y0;
            w = (w + 1) & mask;
            const float m = mix.getNextValue();
            l[i] += y0 * m; r[i] += y1 * m; pk = std::max(pk, std::max(std::abs(y0), std::abs(y1)));
        }
        return pk;
    }
};

// Hall: Diffusion + 8 verkoppelte, leicht modulierte Verzoegerungen.
struct Hall
{
    static constexpr int N = 8; std::vector<float> line[N], ap[4]; int pos[N] {}, apos[4] {}; float len[N] {}, lp[N] {}, g[N] {};
    double sr = 48000; float phase = 0, hpS = 0, lastSize = -1; juce::SmoothedValue<float> mix;
    void prepare(double s)
    {
        sr = s; const float ms[N] { 31.7f, 37.1f, 41.3f, 47.9f, 53.3f, 61.1f, 67.7f, 73.9f }, am[4] { 4.7f, 7.3f, 11.9f, 17.1f };
        for (int i = 0; i < N; ++i) { len[i] = float(sr) * ms[i] * 0.001f; line[i].assign(size_t(len[i]) + 40, 0.0f); pos[i] = 0; }
        for (int i = 0; i < 4; ++i) { ap[i].assign(size_t(sr * am[i] * 0.001), 0.0f); apos[i] = 0; }
        mix.reset(sr, 0.02); lastSize = -1; reset();
    }
    void reset() { for (auto& l : line) std::fill(l.begin(), l.end(), 0.0f); for (auto& a : ap) std::fill(a.begin(), a.end(), 0.0f); std::fill(lp, lp + N, 0.0f); hpS = 0; }
    float process(float* l, float* r, int n, float seconds, float damp, float mx, juce::SmoothedValue<float>& send)
    {
        float pk = 0;
        if (seconds != lastSize) { lastSize = seconds; for (int i = 0; i < N; ++i) g[i] = std::pow(10.0f, -3.0f * len[i] / (float(sr) * seconds)); }
        const float cut = 1 - std::exp(-6.2832f * (9000 - 7500 * damp) / float(sr)), h = 1 - std::exp(-6.2832f * 160 / float(sr));
        const float inc = 6.2832f * 0.55f / float(sr);
        mix.setTargetValue(mx);
        for (int i = 0; i < n; ++i)
        {
            float x = 0.5f * (l[i] + r[i]) * send.getNextValue(); hpS += h * (x - hpS); x -= hpS;
            for (int k = 0; k < 4; ++k)
            {
                auto& b = ap[k]; float& s = b[(size_t) apos[k]]; const float o = s - 0.62f * x; s = x + 0.62f * o; x = o;
                if (++apos[k] >= (int) b.size()) apos[k] = 0;
            }
            phase += inc; if (phase > 6.2832f) phase -= 6.2832f;
            const float m0 = std::sin(phase) * 7 + 8, m1 = std::cos(phase) * 7 + 8;
            float v[N];
            for (int k = 0; k < N; ++k)
            {
                const int sz = (int) line[k].size(); const float dl = len[k] + ((k & 1) ? m0 : m1);
                float rp = float(pos[k]) - dl; if (rp < 0) rp += float(sz);
                const int a = int(rp); const float fr = rp - float(a);
                const float s = line[k][size_t(a % sz)] * (1 - fr) + line[k][size_t((a + 1) % sz)] * fr;
                lp[k] += cut * (s - lp[k]); v[k] = lp[k] * g[k];
            }
            const float wl = v[0] - v[2] + v[4] - v[6], wr = v[1] - v[3] + v[5] - v[7];
            for (int st = 1; st < N; st <<= 1)
                for (int a = 0; a < N; a += st << 1)
                    for (int b = a; b < a + st; ++b) { const float p = v[b], q = v[b + st]; v[b] = p + q; v[b + st] = p - q; }
            for (int k = 0; k < N; ++k)
            {
                line[k][(size_t) pos[k]] = v[k] * 0.35355339f + x * 0.35f;
                if (++pos[k] >= (int) line[k].size()) pos[k] = 0;
            }
            const float m = mix.getNextValue(); l[i] += wl * m; r[i] += wr * m; pk = std::max(pk, std::max(std::abs(wl), std::abs(wr)));
        }
        return pk;
    }
};

// Haelt einen Halleffekt nach dem Ausschalten am Leben, bis seine Fahne verklungen ist.
struct Tail
{
    juce::SmoothedValue<float> send; float held[3] {}; bool running = false; int quiet = 0;
    void prepare(double sr, bool on) { send.reset(sr, 0.012); send.setCurrentAndTargetValue(on ? 1.0f : 0.0f); running = on; quiet = 0; }
    template <typename Fx> void run(Fx& fx, bool on, float* l, float* r, int n, const float* v, int holdSamples)
    {
        if (on) { std::copy(v, v + 3, held); if (! running) { fx.reset(); running = true; } }
        if (! running) return;
        send.setTargetValue(on ? 1.0f : 0.0f);
        const float pk = fx.process(l, r, n, held[0], held[1], held[2], send);
        quiet = (! on && pk < 1.0e-5f) ? quiet + n : 0;
        if (quiet > holdSamples) { running = false; send.setCurrentAndTargetValue(0); }
    }
};

// Stimmgeraet: der Audio-Thread schreibt nur mit, gerechnet wird (YIN) in der Oberflaeche.
struct Tuner
{
    static constexpr int Size = 1 << 18; std::atomic<long long> total { 0 }; std::vector<std::atomic<float>> ring = std::vector<std::atomic<float>>((size_t) Size); std::atomic<int> w { 0 }; double sr = 48000;
    void push(const float* d, int n) { int p = w.load(std::memory_order_relaxed); for (int i = 0; i < n; ++i) { ring[(size_t) p].store(d[i], std::memory_order_relaxed); p = (p + 1) & (Size - 1); } w.store(p, std::memory_order_release); total.fetch_add(n, std::memory_order_release); }
    struct Reading { float hz = 0, cents = 0; int note = -1; };
    Reading analyse() const
    {
        const int D = std::max(1, int(std::lround(sr / 22050))), W = 1100, L = 800, skip = 260, N = (W + L + skip) * D;
        std::vector<float> x((size_t) (W + L)); Biquad a, b; a.set(Biquad::HighCut, sr, 1400, 0.54); b.set(Biquad::HighCut, sr, 1400, 1.31);
        int p = (w.load(std::memory_order_acquire) - N + Size * 4) & (Size - 1); float pk = 0;
        for (int i = 0; i < N; ++i) { const float y = b.tick(a.tick(ring[(size_t) p].load(std::memory_order_relaxed))); p = (p + 1) & (Size - 1); const int k = i / D - skip; if (i % D == 0 && k >= 0) { x[(size_t) k] = y; pk = std::max(pk, std::abs(y)); } }
        if (pk < 0.0012f) return {};
        std::vector<float> d((size_t) L + 1, 1.0f); double run = 0;
        for (int t = 1; t <= L; ++t) { float s = 0; for (int i = 0; i < W; ++i) { const float e = x[(size_t) i] - x[(size_t) (i + t)]; s += e * e; } run += s; d[(size_t) t] = run > 0 ? float(s * t / run) : 1.0f; }
        for (int t = 12; t < L; ++t)
            if (d[(size_t) t] < 0.14f)
            {
                while (t + 1 < L && d[(size_t) t + 1] < d[(size_t) t]) ++t;
                const float y0 = d[(size_t) t - 1], y1 = d[(size_t) t], y2 = d[(size_t) t + 1], den = y0 - 2 * y1 + y2;
                const double per = t + (den > 0 ? 0.5 * (y0 - y2) / den : 0.0), hz = sr / D / per, n = 69 + 12 * std::log2(hz / 440.0);
                Reading r; r.hz = float(hz); r.note = int(std::lround(n)); r.cents = float((n - r.note) * 100); return r;
            }
        return {};
    }
};

} // namespace gk
