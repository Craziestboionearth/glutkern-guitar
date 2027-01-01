// Talkbox: ein Treiber blaest die Gitarre durch einen Schlauch in einen Mund, der dabei Vokale formt. Der Mund ist ein Vokaltrakt aus fuenf Resonanzen,
// die wie Zunge und Lippen gleiten statt zu springen. Wahlweise formt ihn die eigene Stimme am zweiten Eingang oder der eigene Mund vor der Kamera. Wird aus Blocks.h eingebunden.
#pragma once
#include "MundForm.h"

namespace gk
{
struct Vowels
{
    enum { U, O, A, AE, E, I, ER, M, N, L, Num };
    struct V { float f[4]; float lips; };        // Resonanzen in Hz, Lippenoeffnung in dB
    static const V& at(int v) { static const V t[Num] { { { 310, 790, 2250, 3250 }, -4 }, { { 440, 820, 2450, 3350 }, -1.5f }, { { 760, 1270, 2550, 3550 }, 0 }, { { 650, 1780, 2520, 3600 }, 0 }, { { 430, 2080, 2700, 3600 }, -1 }, { { 285, 2300, 3050, 3700 }, -2 }, { { 490, 1320, 1720, 3300 }, -1.5f }, { { 250, 950, 2150, 3200 }, -26 }, { { 260, 1450, 2450, 3350 }, -18 }, { { 360, 1150, 2750, 3500 }, -9 } }; return t[v]; }
};

// Die eigene Stimme als Mund: lineare Vorhersage auf etwa 12 kHz liefert die Resonanzen des Sprechers, ein Kreuzgliedfilter legt sie auf die Gitarre.
struct VoiceMouth
{
    static constexpr int P = 14, W = 320; double sr = 48000; int D = 4, dc = 0, hop = 60, hc = 0, wp = 0; float ring[W] {}, win[W] {}, k[P] {}, k1[P] {}, b[P + 1] {}, pre = 0, gain = 0, gain1 = 0; Biquad am[4], ae[4], ao[4];
    float env = 0, top = 0, open = 0; bool heard = false; int still = 0;
    void prepare(double s)
    {
        sr = s; D = std::max(1, int(std::lround(sr / 12000))); hop = int(sr / D * 0.005); static const double q[4] { 0.5098, 0.6013, 0.9, 2.5629 };
        for (int i = 0; i < 4; ++i) for (auto* f : { &am[i], &ae[i], &ao[i] }) f->set(Biquad::HighCut, sr, sr / D * 0.41, q[i]); for (int i = 0; i < W; ++i) win[i] = 0.5f - 0.5f * std::cos(6.2831853f * (float(i) + 0.5f) / float(W)); reset();
    }
    void reset() { for (int i = 0; i < 4; ++i) for (auto* f : { &am[i], &ae[i], &ao[i] }) f->reset(); std::fill(ring, ring + W, 0.0f); std::fill(k, k + P, 0.0f); std::fill(k1, k1 + P, 0.0f); std::fill(b, b + P + 1, 0.0f); pre = gain = gain1 = env = top = open = 0; dc = hc = wp = still = 0; heard = false; }
    void frame()
    {
        double r[P + 1], a[P + 1] { 1 }; float x[W]; for (int i = 0; i < W; ++i) x[i] = ring[(wp + i) % W] * win[i];
        for (int l = 0; l <= P; ++l) { double s = 0; for (int i = l; i < W; ++i) s += double(x[i]) * x[i - l]; r[l] = s; }
        if (r[0] < 1e-7) return;                 // still: der Mund behaelt seine letzte Form
        double e = r[0] = r[0] * 1.0003 + 1e-9; const double r0 = e;
        for (int m = 1; m <= P; ++m) { double q = r[m]; for (int j = 1; j < m; ++j) q += a[j] * r[m - j]; q = juce::jlimit(-0.995, 0.995, -q / e); double t[P + 1]; std::copy(a, a + P + 1, t); for (int j = 1; j < m; ++j) t[j] = a[j] + q * a[m - j]; t[m] = q; std::copy(t, t + P + 1, a); e *= 1 - q * q; k1[m - 1] = float(q); }
        gain1 = float(std::sqrt(e / r0));
    }
    float tick(float mic, float x)
    {
        const float am0 = std::abs(mic); env = std::max(am0, env * dec()); top = std::max(env, top * slow()); if (env > 0.003f) { heard = true; still = 0; } else still = std::min(still + 1, 1 << 28);
        const float want = env < 0.0015f ? 0.0f : juce::jlimit(0.0f, 1.0f, (20 * std::log10(env / std::max(top, 0.01f) + 1e-6f) + 34) / 22); open += (want - open) * (want > open ? up() : down());
        for (int i = 0; i < 4; ++i) { mic = am[i].tick(mic); x = ae[i].tick(x); } float y = 0;
        if (++dc >= D)
        {
            dc = 0; const float p = mic - 0.94f * pre; pre = mic; ring[wp] = p; wp = (wp + 1) % W; if (++hc >= hop) { hc = 0; frame(); }
            const float g = 1.0f / float(hop); gain += (gain1 - gain) * g * 2; for (int i = 0; i < P; ++i) k[i] += (k1[i] - k[i]) * g * 2;       // zwischen zwei stabilen Formen bleibt auch der Weg stabil
            float f = x * gain; for (int i = P - 1; i >= 0; --i) { f -= k[i] * b[i]; b[i + 1] = b[i] + k[i] * f; } b[0] = f; y = f * float(D);
        }
        for (auto& q : ao) y = q.tick(y); return y;
    }
    float dec() const { return 1 - float(1 / (sr * 0.02)); } float slow() const { return 1 - float(1 / (sr * 5)); } float up() const { return float(1 / (sr * 0.004)); } float down() const { return float(1 / (sr * 0.018)); }
};

struct Talk
{
    enum Mode { Pedal, Note, Level, Beat, Voice, Cam }; static constexpr int NumWords = 21, Babble = 12, NumPhrases = 4, C = 8;     // hinter den Woertern stehen die Silbenfolgen: jeder Ton oder Schlag spricht die naechste Silbe
    struct Key { float t; int v; float lips; }; struct Word { int n; Key k[10]; };
    static const Word& word(int w)
    {
        using V = Vowels; static const Word t[NumWords] {
            { 4, { { 0, V::U, -12 }, { 0.14f, V::U, 0 }, { 0.62f, V::A, 0 }, { 1, V::A, 0 } } },                                                   // Wah
            { 5, { { 0, V::U, -14 }, { 0.10f, V::U, 0 }, { 0.36f, V::A, 0 }, { 0.58f, V::A, 0 }, { 1, V::U, -1 } } },                              // Wow
            { 4, { { 0, V::I, -5 }, { 0.12f, V::I, 0 }, { 0.42f, V::AE, 0 }, { 1, V::A, -1 } } },                                                 // Yeah
            { 4, { { 0, V::I, -4 }, { 0.16f, V::I, 0 }, { 0.55f, V::A, 0 }, { 1, V::A, 0 } } },                                                   // Ya
            { 4, { { 0, V::U, -12 }, { 0.14f, V::U, 0 }, { 0.62f, V::I, 0 }, { 1, V::I, 0 } } },                                                  // Wi
            { 3, { { 0, V::A, 0 }, { 0.32f, V::A, 0 }, { 1, V::I, 0 } } },                                                                       // Ai
            { 3, { { 0, V::A, 0 }, { 0.32f, V::A, 0 }, { 1, V::U, 0 } } },                                                                       // Au
            { 3, { { 0, V::O, 0 }, { 0.34f, V::O, 0 }, { 1, V::I, 0 } } },                                                                       // Oi
            { 5, { { 0, V::I, -5 }, { 0.10f, V::I, 0 }, { 0.38f, V::A, 0 }, { 0.55f, V::A, 0 }, { 1, V::U, 0 } } },                               // Yow
            { 7, { { 0, V::U, -14 }, { 0.20f, V::A, 0 }, { 0.32f, V::A, 0 }, { 0.50f, V::U, -12 }, { 0.70f, V::A, 0 }, { 0.82f, V::A, 0 }, { 1, V::U, -1 } } },   // Wow-Wow
            { 7, { { 0, V::M, 0 }, { 0.10f, V::M, 0 }, { 0.20f, V::A, 0 }, { 0.44f, V::A, 0 }, { 0.54f, V::M, 0 }, { 0.66f, V::A, 0 }, { 1, V::A, 0 } } },          // Mama
            { 10, { { 0, V::A, 0 }, { 0.13f, V::A, 0 }, { 0.22f, V::E, 0 }, { 0.35f, V::E, 0 }, { 0.44f, V::I, 0 }, { 0.57f, V::I, 0 }, { 0.66f, V::O, 0 }, { 0.80f, V::O, 0 }, { 0.90f, V::U, 0 }, { 1, V::U, 0 } } },
            { 4, { { 0, V::M, 8 }, { 0.16f, V::A, 0 }, { 0.5f, V::A, 0 }, { 1, V::I, 0 } } },                                                      // Plappern: wird je Ton neu gewuerfelt
            { 4, { { 0, V::E, -9 }, { 0.10f, V::AE, 0 }, { 0.45f, V::E, 0 }, { 1, V::I, 0 } } },                                                  // Hey
            { 4, { { 0, V::O, -5 }, { 0.10f, V::O, 0 }, { 0.50f, V::O, 0 }, { 1, V::U, 0 } } },                                                   // Oh
            { 4, { { 0, V::U, -16 }, { 0.12f, V::U, 0 }, { 0.80f, V::U, 0 }, { 1, V::U, -2 } } },                                                 // Uh
            { 5, { { 0, V::N, 0 }, { 0.12f, V::N, 0 }, { 0.24f, V::O, 0 }, { 0.60f, V::O, 0 }, { 1, V::U, 0 } } },                                // No
            { 7, { { 0, V::N, 0 }, { 0.10f, V::N, 0 }, { 0.20f, V::A, 0 }, { 0.44f, V::A, 0 }, { 0.54f, V::N, 0 }, { 0.66f, V::A, 0 }, { 1, V::A, 0 } } },          // Nana
            { 7, { { 0, V::L, 0 }, { 0.10f, V::L, 0 }, { 0.20f, V::A, 0 }, { 0.44f, V::A, 0 }, { 0.54f, V::L, 0 }, { 0.66f, V::A, 0 }, { 1, V::A, 0 } } },          // Lala
            { 5, { { 0, V::U, -20 }, { 0.10f, V::U, 0 }, { 0.34f, V::A, 0 }, { 0.62f, V::A, 0 }, { 1, V::O, -16 } } },                            // Wap: geht am Ende wieder zu
            { 5, { { 0, V::I, -5 }, { 0.10f, V::I, 0 }, { 0.34f, V::AE, 0 }, { 0.60f, V::A, 0 }, { 1, V::O, -1 } } } };                           // Yeow
        return t[juce::jlimit(0, NumWords - 1, w)];
    }
    struct Phrase { int n; int w[8]; };
    static const Phrase& phrase(int w) { static const Phrase t[NumPhrases] { { 2, { 15, 0 } }, { 3, { 0, 1, 2 } }, { 8, { 1, 15, 19, 1, 15, 19, 1, 2 } }, { 4, { 13, 14, 2, 16 } } }; return t[juce::jlimit(0, NumPhrases - 1, w - NumWords)]; }      // Uh-Wah, Wah-Wow-Yeah, Arena, Hey-Oh-Yeah-No
    // Dauer eines Wortes in Sekunden: drei feste Laengen, danach Notenwerte im Songtempo
    static float seconds(int d, double bpm) { static const float fix[] { 0.18f, 0.35f, 0.7f }, beat[] { 0.25f, 1.0f / 3, 0.5f, 0.75f, 2.0f / 3, 1, 1.5f, 2, 4 }; return d < 3 ? fix[juce::jlimit(0, 2, d)] : float(60 / juce::jlimit(30.0, 300.0, bpm)) * beat[juce::jlimit(0, 8, d - 3)]; }

    static constexpr int N = 6; struct Pose { float x[N] {}; };     // log2 der vier Resonanzen, Lippen in dB, Ausgleich in dB
    double sr = 48000; Over over; Shaper s1, s2; Biquad hp1, mid, dcut, hp2, horn, top, air, body; Line tube; float tubeLp = 0; std::vector<float> dry, w; VoiceMouth mouth; Biquad teeth, lid, sib; float bright = 0, brightTo = 0, seen = 0; int step = 0; bool used = false;
    float ms = 0, slow = 0, lev = 0; Glide drive, mix;
    struct Reso { float a = 0, b = 0, c = 0, y1 = 0, y2 = 0; void set(double f, double bw, double sr) { f = std::min(f, sr * 0.45); const double r = std::exp(-juce::MathConstants<double>::pi * bw / sr); c = float(-r * r); b = float(2 * r * std::cos(juce::MathConstants<double>::twoPi * f / sr)); a = 1 - b - c; } float tick(float x) { const float y = a * x + b * y1 + c * y2; y2 = y1; y1 = y; return y; } } res[5];
    Pose at, mid1; bool posed = false; float level[Vowels::Num] {}, sized = -1, lipNow = 0, lipStep = 0; int cc = 0;
    float fast = 0, bed = 0, hfast = 0, hbed = 0, hx = 0, peak = 0, follow = 0, pos = 1, phase = 0; int since = 1 << 20, calm = 1 << 20; bool armed = true; Word babble; juce::uint32 seed = 7; int lastV = Vowels::A;
    std::atomic<float> open { 0.5f }, wide { 0.5f };      // fuer das Bild

    void prepare(double s, int max) { sr = s; over.os.initProcessing((size_t) max); dry.assign((size_t) max, 0); w.assign((size_t) max, 0); tube.size(int(sr * 0.012)); mouth.prepare(s); hp1.set(Biquad::LowCut, sr, 110, 0.7); mid.set(Biquad::Peak, sr, 900, 0.6, 5); dcut.set(Biquad::LowCut, sr, 60, 0.7); hp2.set(Biquad::LowCut, sr, 150, 0.75); teeth.set(Biquad::LowCut, sr, 2500, 0.7); lid.set(Biquad::HighCut, sr, 7500, 0.7); sib.set(Biquad::LowCut, sr, 4200, 0.7); horn.set(Biquad::Peak, sr, 1500, 0.8, 2.5); top.set(Biquad::HighCut, sr, 6400, 0.75); air.set(Biquad::HighShelf, sr, 2400, 0.6, 17); body.set(Biquad::HighShelf, sr, 1600, 0.6, 7); sized = -1; }
    void reset()
    {
        over.os.reset(); s1.reset(); s2.reset(); for (auto* f : { &hp1, &mid, &dcut, &hp2, &horn, &top, &air, &body, &teeth, &lid, &sib }) f->reset(); bright = brightTo = seen = 0; step = 0; used = false; tube.clear(); mouth.reset(); for (auto& r : res) r.y1 = r.y2 = 0;
        tubeLp = ms = slow = lev = fast = bed = hfast = hbed = hx = peak = follow = phase = 0; pos = 1; posed = false; cc = 0; since = calm = 1 << 20; gap[0] = gap[1] = 9; pace = 1; armed = true; babble = word(Babble); seed = 7; lastV = Vowels::A;
    }
    // Wie laut klingt dieser Vokal mit einer verzerrten Gitarre? Wird vorab ausgerechnet, damit "u" nicht verschwindet und "a" nicht herausknallt.
    static void coeffs(Reso* r, const float* f, double sr) { static const float bw[] { 75, 85, 130, 190, 320 }; for (int i = 0; i < 5; ++i) r[i].set(f[i], bw[i] * (f[i] > 2600 && i < 2 ? 1.3f : 1.0f), sr); }
    void measure(float scale)
    {
        const auto shelf = [&](const Biquad& q, std::complex<double> z) { return std::abs((q.b0 + q.b1 * z + q.b2 * z * z) / (1.0 + q.a1 * z + q.a2 * z * z)); };
        for (int v = 0; v < Vowels::Num; ++v)
        {
            float f[5]; for (int i = 0; i < 4; ++i) f[i] = Vowels::at(v).f[i] * scale; f[4] = 4350 * scale; Reso r[5]; coeffs(r, f, sr); double e = 0;
            for (double hz = 110; hz < std::min(6500.0, sr * 0.45); hz += 55) { const auto z = std::polar(1.0, -6.283185307179586 * hz / sr); double m = 200 / hz * shelf(air, z) * shelf(top, z) * shelf(hp2, z); for (auto& q : r) m *= std::abs(double(q.a) / (1.0 - double(q.b) * z - double(q.c) * z * z)); if (hz > 1500) m *= 1.4; e += m * m; }
            level[v] = float(-10 * std::log10(e + 1e-12));
        }
    }
    Pose vowel(int v, float lips, float scale) const { Pose p; const auto& q = Vowels::at(v); for (int i = 0; i < 4; ++i) p.x[i] = std::log2(q.f[i] * scale); p.x[4] = q.lips + lips; p.x[5] = level[v]; return p; }
    Pose along(const Word& q, float u, float scale) const
    {
        int i = 0; while (i < q.n - 2 && u >= q.k[i + 1].t) ++i; const auto &a = q.k[i], &b = q.k[i + 1]; float f = juce::jlimit(0.0f, 1.0f, (u - a.t) / std::max(1e-4f, b.t - a.t)); f = f * f * (3 - 2 * f);
        auto x = vowel(a.v, a.lips, scale); const auto y = vowel(b.v, b.lips, scale); for (int j = 0; j < N; ++j) x.x[j] += f * (y.x[j] - x.x[j]); return x;
    }
    // Der Mund vor der Kamera: wie weit offen und wie breit, dazwischen gleiten die Vokale. Lippen zu heisst still.
    Pose face(float o, float wd, float scale) const
    {
        using V = Vowels; static const int grid[3][3] { { V::U, V::ER, V::I }, { V::O, V::ER, V::E }, { V::A, V::A, V::AE } }; static const float at3[3] { 0.28f, 0.60f, 0.95f };
        const float y = o <= at3[1] ? juce::jlimit(0.0f, 1.0f, (o - at3[0]) / (at3[1] - at3[0])) : 1 + juce::jlimit(0.0f, 1.0f, (o - at3[1]) / (at3[2] - at3[1])), x = juce::jlimit(0.0f, 2.0f, wd * 2); const int i = std::min(1, int(y)), j = std::min(1, int(x)); const float fy = y - float(i); float fx = x - float(j); if (j == 1) fx += (fx * fx - fx) * std::min(1.0f, y); Pose p;      // weit offen ist erst ein richtig breiter Mund ein „ae“
        for (int a = 0; a < 2; ++a) for (int b = 0; b < 2; ++b) { const float g = (a ? fy : 1 - fy) * (b ? fx : 1 - fx); const auto q = vowel(grid[i + a][j + b], 0, scale); for (int k = 0; k < N; ++k) p.x[k] += g * q.x[k]; }
        p.x[4] -= 42 * std::pow(juce::jlimit(0.0f, 1.0f, 1 - (o - 0.03f) / 0.10f), 1.5f) * juce::jlimit(0.0f, 1.0f, (0.95f - wd) / 0.2f);      // ein breites „i“ hat die Zaehne fast zu und soll trotzdem klingen
        return p;
    }
    const Word& spoken(int wd) const { return wd == Babble ? babble : word(wd < NumWords ? wd : phrase(wd).w[step % phrase(wd).n]); }
    int dice(int n) { seed = seed * 1664525u + 1013904223u; return int((seed >> 16) % juce::uint32(n)); }
    void roll()
    {
        static const int set[] { Vowels::A, Vowels::E, Vowels::I, Vowels::O, Vowels::U, Vowels::AE, Vowels::ER }; int a = lastV, b; do a = set[dice(7)]; while (a == lastV); do b = set[dice(7)]; while (b == a); lastV = b;
        babble.n = 4; const bool lips = dice(3) > 0; babble.k[0] = { 0, lips ? (int) Vowels::M : a, lips ? 8.0f : -4.0f }; babble.k[1] = { 0.16f, a, 0 }; babble.k[2] = { 0.5f, a, 0 }; babble.k[3] = { 1, b, 0 };
    }
    // Anschlag erkennen: schnelle gegen langsame Huellkurve, zusaetzlich in den Hoehen, wo das Plektrum auch in einen klingenden Ton hinein auffaellt
    bool struck(float x)
    {
        const float fs = float(sr), ax = std::abs(x); hx += (x - hx) * std::min(1.0f, 6.2832f * 1800 / fs); const float ah = std::abs(x - hx); const float d = 1 - 1 / (fs * 0.012f), kb = 1 / (fs * 0.045f);
        fast = std::max(ax, fast * d); bed += (fast - bed) * kb; hfast = std::max(ah, hfast * (1 - 1 / (fs * 0.006f))); hbed += (hfast - hbed) * kb; peak = std::max(fast, peak * (1 - 1 / (fs * 5))); since = std::min(since + 1, 1 << 28); const float thr = std::max(0.0016f, peak * 0.05f); calm = fast < thr * 0.7f ? std::min(calm + 1, 1 << 28) : 0;
        if (fast < bed * 1.2f && hfast < hbed * 1.5f) armed = true;
        if (armed && fast > thr && since > int(sr * 0.088) && (fast > bed * 1.75f || (hfast > hbed * 3.0f && hfast > 0.04f * peak && fast > bed * 1.12f))) { armed = false; gap[0] = gap[1]; gap[1] = float(since) / fs; since = 0; return true; } return false;
    }

    // p: Mund, Steuerung, Dauer, Groesse, Treiber, Anteil, Wort. mic: zweiter Eingang oder nullptr
    void process(float* l, int n, const float* p, const float* di, const float* mic, double bpm, const MouthCam* cam = nullptr)
    {
        const float fs = float(sr), scale = std::exp2((5 - p[3]) * 0.09f), dr = p[4]; if (sized != scale) { sized = scale; measure(scale); }
        std::copy(l, l + n, dry.begin()); const float* src = di ? di : dry.data(); int mode = juce::jlimit(0, 5, int(p[1])); const int wd = juce::jlimit(0, NumWords + NumPhrases - 1, int(p[6])); const float dur = seconds(int(p[2]), bpm), art = p[0] * 0.01f;
        // Treiber: gleicht den Pegel aus, zerrt und verliert dabei Bass und Hoehen wie ein Druckkammerlautsprecher am Schlauch
        const float up = 1 - std::exp(-1 / (fs * 0.004f)), dn = 1 - std::exp(-1 / (fs * 0.06f)), sd = 1 - std::exp(-1 / (fs * 0.02f)), g = db(-3 + 2.5f * dr), even = db(5.0f * std::exp(-0.30f * dr) - 1.1f);
        for (int i = 0; i < n; ++i) { const float x = mid.tick(hp1.tick(dry[(size_t) i])), q = x * x; ms += (q - ms) * (q > ms ? up : dn); w[(size_t) i] = x / (std::sqrt(ms) + 4.0e-4f); }
        over.run(w.data(), n, [&](float* u, int m) { for (int i = 0; i < m; ++i) u[i] = s2.tick(1.8f * s1.tick(u[i] * drive.to(g, 0.0004f) + 0.22f) - 0.2f); });
        const float tl = fs * 0.0068f, keep = 1 - 0.055f * dr, camOpen = cam ? cam->open.load() : 0, camWide = cam ? cam->wide.load() : 0.5f, lu = 1 - std::exp(-1 / (fs * 0.006f)), ld = 1 - std::exp(-1 / (fs * 0.07f)); const bool voice = mode == Voice && mic != nullptr, face0 = mode == Cam && cam != nullptr && cam->seen; const float see = 1 / (fs * 0.12f);
        for (int i = 0; i < n; ++i)
        {
            const size_t j = (size_t) i; const float x = src[i]; const bool hit = struck(x); if (hit)
            {
                const bool fresh = calmBefore > sr * 0.3 || gap[1] > std::max(1.2f, 3 * dur); if (fresh) { step = 0; used = false; }
                if (mode != Beat) { if (wd == Babble) roll(); if (used) ++step; used = true; }
                else if (! fresh) { const float off = phase > 0.5f ? phase - 1 : phase; if (std::abs(off) < 0.3f) { if (off < 0) turn(wd); phase = off < 0 ? 0 : phase * 0.3f; } }      // der Takt rastet auf dein Spiel ein, sonst laeuft er langsam davon
                pos = 0; pace = juce::jlimit(std::min(0.11f, dur), dur, 0.95f * std::max(gap[0], gap[1])); if (calmBefore > sr * 0.3) { phase = 0; posed = false; cc = 0; }
            }
            calmBefore = calm; seen += juce::jlimit(-see, see, (face0 ? 1.0f : 0.0f) - seen);
            pos = std::min(1.0f, pos + 1 / (std::min(pace, dur) * fs));      // bei schnellen Laeufen spricht der Mund schneller, damit jedes Wort fertig wird
            phase += 1 / (dur * fs); if (phase >= 1) { phase -= 1; if (mode == Beat) turn(wd); }
            if (cc == 0)
            {
                const float ctl = float(C) / fs; { const float L = 20 * std::log10((fast + 1e-6f) / std::max(peak, 0.004f)), t = juce::jlimit(0.0f, 1.0f, (L + 23) / 19); follow += (t - follow) * (1 - std::exp(-ctl / (t > follow ? 0.012f : 0.08f + 0.3f * dur))); }
                float u = mode == Pedal ? art : mode == Level ? follow : mode == Beat ? phase : pos; if (mode == Pedal && wd >= NumWords) { const int c = phrase(wd).n; const float x = std::min(art * float(c), float(c) - 1e-3f); step = int(x); u = x - float(step); }      // das Pedal faehrt durch die ganze Folge
                const Word& q = mode == Pedal && wd == Babble ? word(11) : spoken(wd); auto want = along(q, u, scale); if (mode != Pedal) { const auto rest = vowel(Vowels::ER, 0, scale); for (int k = 0; k < N; ++k) want.x[k] = rest.x[k] + art * (want.x[k] - rest.x[k]); }
                if (seen > 0) { const auto f = face(camOpen, camWide, scale); for (int k = 0; k < N; ++k) want.x[k] += seen * (f.x[k] - want.x[k]); }
                const float k = 1 - std::exp(-ctl / (mode == Pedal || mode == Level ? 0.012f : seen > 0 ? 0.009f : juce::jlimit(0.004f, 0.009f, dur * 0.03f))); if (! posed) { at = mid1 = want; posed = true; } for (int z = 0; z < N; ++z) { mid1.x[z] += (want.x[z] - mid1.x[z]) * k; at.x[z] += (mid1.x[z] - at.x[z]) * k; }
                float f[5]; for (int z = 0; z < 4; ++z) f[z] = std::exp2(at.x[z]); f[4] = 4350 * scale; coeffs(res, f, sr); lipStep = (db(at.x[4]) - lipNow) / float(C); lipGain = db(at.x[5] + 6); brightTo = 0.30f + 0.70f * juce::jlimit(0.0f, 1.0f, (f[0] / scale - 260) / 450);
            }
            cc = (cc + 1) % C; lipNow += lipStep;
            float y = hp2.tick(dcut.tick(w[j])); const float back = tube.at(tl); tubeLp += 0.35f * (back - tubeLp); y -= 0.24f * tubeLp; tube.push(y); y = horn.tick(y); bright += (brightTo - bright) * 0.01f; const float leak = lid.tick(teeth.tick(y)) * 0.42f * bright; y = top.tick(y);      // der Schlauch wirft einen Teil zurueck
            const bool own = voice && mouth.heard; float z = y, lips = lipNow, sss = 0; if (voice) { const float m = mouth.tick(mic[i], y); if (own) { z = body.tick(m) * 1.4f; lips = mouth.open; } sss = sib.tick(mic[i]) / std::max(mouth.top, 0.02f); }
            if (! own) { for (auto& r : res) z = r.tick(z); z = air.tick(z) * lipGain; }
            z += leak;                               // Zaehne und Wangen: ein Rest der Hoehen kommt an den Resonanzen vorbei, sonst klingt es dumpf wie durch eine Wand
            const float e = z * z; lev += (e - lev) * (e > lev ? lu : ld); z *= std::pow(lev + 1e-4f, -0.3f) * even; if (own) z += 1.1f * sss;      // eigenes S, T und F kommen direkt durch, die kann die Gitarre nicht formen.         // Mikrofon-Kompressor: trifft ein Oberton genau eine Resonanz, wird es nicht schlagartig laut
            const float a = dry[j] * dry[j]; slow += (a - slow) * sd; const float out = std::pow(slow + 1e-12f, 0.5f * keep) * 0.18f / std::pow(0.1f, keep) * std::min(1.0f, slow * 1e8f);
            l[i] = dry[j] + mix.to(p[5] * 0.01f, 0.002f) * (z * lips * out - dry[j]);
        }
        const float f1 = std::exp2(at.x[0]) / scale, f2 = std::exp2(at.x[1]) / scale; if (voice && mouth.heard) { open = mouth.open; wide = 0.5f; } else { open = juce::jlimit(0.0f, 1.0f, (f1 - 230) / 500) * juce::jlimit(0.0f, 1.0f, 1.15f + at.x[4] / 20); wide = juce::jlimit(0.0f, 1.0f, (f2 - 780) / 1400); }
    }
    void turn(int wd) { if (wd == Babble) roll(); else ++step; }
    float lipGain = 1, gap[2] { 9, 9 }, pace = 1; int calmBefore = 0;
};
} // namespace gk
