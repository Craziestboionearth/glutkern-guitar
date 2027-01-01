// Polyphoner Oktaver: eine Filterbank zerlegt das Signal in Baender mit Betrag und Phase. Jede Stimme vervielfacht oder teilt nur die Phase, deshalb bleiben Akkorde sauber
// und nichts wird zerhackt. Attack wirkt je Band. Frequenzgaenge, Attack-Zeiten und Verstimmung sind am Vorbild gemessen. Wird aus Blocks.h eingebunden.
#pragma once

namespace gk
{
struct PolyBank
{
    static constexpr int Max = 128, Voices = 5;                 // Stimmen: -2, -1, +1, +2 Oktaven, Original
    enum { Down2, Down1, Up1, Up2, Dry };
    static float ratio(int v) { static const float r[Voices] { 0.25f, 0.5f, 2, 4, 1 }; return r[v]; }
    static constexpr float rel = 0.04f;                          // Sekunden, in denen der Attack nach einer Note wieder scharf wird
    int N = 0, tick = 0; double sr = 48000;
    alignas(16) float f[Max], pr[Max], pi[Max], g0[Max], sr1[Max], si1[Max], sr2[Max], si2[Max], sr3[Max], si3[Max], env[Max], mag[Max];
    alignas(16) float h1r[Max], h1i[Max], h2r[Max], h2i[Max], s1[Max], s2[Max], t1[Max], t2[Max], cr[Voices][Max], ci[Voices][Max], gain[Voices][Max], want[Voices][Max], dr[2][Max], di[2][Max]; float norm[Voices];

    void prepare(double rate)
    {
        sr = rate; N = 0; double b[Max], hz = 28; const double top = std::min(14000.0, sr * 0.42);
        while (N < Max && hz < top) { const double erb = 24.7 * (4.37e-3 * hz + 1); f[N] = float(hz); b[N] = erb * (0.36 + 0.24 * hz * hz / (hz * hz + 90000)); hz += b[N] * 0.66; ++N; }
        for (int k = 0; k < N; ++k) { const double r = std::exp(-6.283185307 * b[k] / sr), w = 6.283185307 * f[k] / sr; pr[k] = float(r * std::cos(w)); pi[k] = float(r * std::sin(w)); g0[k] = float(1 - r); }
        for (int v = 0; v < Voices; ++v)                        // Drehung je Band, damit Nachbarbaender auch nach dem Vervielfachen gleichphasig addieren
        {
            double psi = 0; const double q = ratio(v);
            for (int k = 0; k < N; ++k) { if (k > 0) { const double m = std::sqrt(double(f[k]) * f[k - 1]); psi -= q * 3 * (std::atan((m - f[k - 1]) / b[k - 1]) + std::atan((f[k] - m) / b[k])); } cr[v][k] = float(std::cos(psi)); ci[v][k] = float(std::sin(psi)); }
            double sum = 0; int n = 0; for (double t = 120; t < 2500; t *= 1.013, ++n) { double re = 0, im = 0; for (int k = 0; k < N; ++k) { const double x = (t - f[k]) / b[k], a = std::pow(1 + x * x, -1.5), p = -3 * std::atan(x) * q, c = std::cos(p), s = std::sin(p); re += a * (c * cr[v][k] - s * ci[v][k]); im += a * (c * ci[v][k] + s * cr[v][k]); } sum += std::sqrt(re * re + im * im); } norm[v] = float(2 * n / sum);   // 2: ein reeller Ton steckt je zur Haelfte in positiver und negativer Frequenz
        }
        for (auto& x : want) std::fill(x, x + Max, 0.0f); reset();
    }
    void reset() { for (auto* x : { sr1, si1, sr2, si2, sr3, si3, env, mag, h2r, h2i, h1i }) std::fill(x, x + Max, 0.0f); std::fill(h1r, h1r + Max, 0.0f); for (auto* x : { s1, s2, t1, t2 }) std::fill(x, x + Max, 1.0f); for (int v = 0; v < Voices; ++v) std::copy(want[v], want[v] + Max, gain[v]); tick = 0; }

    // Halbierte Phasen kennen nur bis auf das Vorzeichen, wohin sie zeigen: schwache Baender richten sich nach dem staerkeren Nachbarn
    void align(const float* hr, const float* hi, const float* c, const float* s, float* t) const
    {
        const auto same = [&](int a, int b) { const float ar = hr[a] * c[a] - hi[a] * s[a], ai = hr[a] * s[a] + hi[a] * c[a], br = hr[b] * c[b] - hi[b] * s[b], bi = hr[b] * s[b] + hi[b] * c[b]; return ar * br + ai * bi >= 0; };
        for (int k = 1; k < N; ++k) if (mag[k] < mag[k - 1]) t[k] = same(k, k - 1) ? t[k - 1] : -t[k - 1];
        for (int k = N - 2; k >= 0; --k) if (mag[k] < mag[k + 1] && (k == 0 || mag[k + 1] > mag[k - 1])) t[k] = same(k, k + 1) ? t[k + 1] : -t[k + 1];
    }
    // up: Attack-Schritt je Sample (1 = ohne). out: tiefe Stimmen, hohe Stimmen, Original
    void run(float x, float up, const bool* on, float& low, float& high, float& dry)
    {
        const int n = N; const float fall = std::max(up, 1 / (rel * float(sr))); const bool sub = on[Down1] || on[Down2];
        if ((tick++ & 63) == 0) { if (on[Down1]) align(h1r, h1i, cr[Down1], ci[Down1], t1); if (on[Down2]) align(h2r, h2i, cr[Down2], ci[Down2], t2); }
        float L = 0, H = 0, D = 0; alignas(16) float zr[Max], zi[Max], a[Max], u[Max];
        for (int k = 0; k < n; ++k)
        {
            const float g = g0[k], c = pr[k], s = pi[k]; float r1 = sr1[k] * c - si1[k] * s + g * x, i1 = sr1[k] * s + si1[k] * c; sr1[k] = r1; si1[k] = i1;
            const float r2 = sr2[k] * c - si2[k] * s + g * r1, i2 = sr2[k] * s + si2[k] * c + g * i1; sr2[k] = r2; si2[k] = i2;
            const float r3 = sr3[k] * c - si3[k] * s + g * r2, i3 = sr3[k] * s + si3[k] * c + g * i2; sr3[k] = r3; si3[k] = i3;
            const float m = std::sqrt(r3 * r3 + i3 * i3 + 1e-24f), e = env[k] + (m - env[k]) * (m > env[k] ? up : fall), q = std::min(m, e), w = 1 / m; env[k] = e; mag[k] = m; a[k] = q; zr[k] = r3 * w; zi[k] = i3 * w; u[k] = m;
        }
        if (on[Dry]) for (int k = 0; k < n; ++k) D += gain[Dry][k] * a[k] * (zr[k] * cr[Dry][k] - zi[k] * ci[Dry][k]);
        if (on[Up1] || on[Up2]) for (int k = 0; k < n; ++k)
        {
            const float r = zr[k] * zr[k] - zi[k] * zi[k], i = 2 * zr[k] * zi[k], r4 = r * r - i * i, i4 = 2 * r * i;
            H += a[k] * (gain[Up1][k] * (r * dr[0][k] - i * di[0][k]) + gain[Up2][k] * (r4 * dr[1][k] - i4 * di[1][k]));
        }
        if (sub) for (int k = 0; k < n; ++k)
        {
            const auto half = [](float r, float i, float& hr, float& hi) { const float p = std::sqrt(std::max(0.0f, 0.5f * (1 + r))), q = std::copysign(std::sqrt(std::max(0.0f, 0.5f * (1 - r))), i), s = std::copysign(1.0f, p * hr + q * hi); hr = p * s; hi = q * s; };
            half(zr[k], zi[k], h1r[k], h1i[k]); half(h1r[k], h1i[k], h2r[k], h2i[k]); s1[k] += (t1[k] - s1[k]) * 0.02f; s2[k] += (t2[k] - s2[k]) * 0.02f;
            L += a[k] * (gain[Down1][k] * s1[k] * (h1r[k] * cr[Down1][k] - h1i[k] * ci[Down1][k]) + gain[Down2][k] * s2[k] * (h2r[k] * cr[Down2][k] - h2i[k] * ci[Down2][k]));
        }
        low = L; high = H; dry = D;
    }
    // Verstimmung: neben jeder hohen Stimme laeuft eine zweite, deren Tonhoehe zweimal je Sekunde auf und ab wandert. Sie entsteht durch Drehen der Phase, ohne Verzoegerung.
    void sway(float cents, float s)
    {
        for (int v = 0; v < 2; ++v)
        {
            const float c = cents > 0 ? (std::pow(2.0f, cents / 1200) - 1) * ratio(v + Up1) * 0.5f * s : 0.0f, w = cents > 0 ? 0.5f * std::min(1.0f, cents) : 0.0f, late = -6.2831853f * 0.002f;   // im Mittel zwei Millisekunden spaeter
            for (int k = 0; k < N; ++k) { const float b = (c + late * ratio(v + Up1)) * f[k], x = w > 0 ? 1 + w * std::cos(b) : 1.0f, y = w > 0 ? w * std::sin(b) : 0.0f, p = cr[v + Up1][k], q = ci[v + Up1][k]; dr[v][k] = p * x - q * y; di[v][k] = q * x + p * y; }
        }
    }
    void glide(float k) { for (int v = 0; v < Voices; ++v) for (int i = 0; i < N; ++i) gain[v][i] += (want[v][i] - gain[v][i]) * k; }
};

struct PolyBlock : Block
{
    using Block::Block; PolyBank b; Osc lfo; float cents = 0; float last[8] {}, direct = 0; bool fresh = true; bool mono() const override { return true; }
    void prepare() override { b.prepare(sr); fresh = true; }
    void reset() override { b.reset(); fresh = true; }
    static constexpr int Up2() { return PolyBank::Up2; }
    static float attackTime(float a) { static const float t[] { 0.0005f, 0.003f, 0.008f, 0.021f, 0.055f, 0.17f, 0.45f, 0.9f, 1.9f, 5, 13 }; const float x = juce::jlimit(0.0f, 10.0f, a); const int i = std::min(9, int(x)); return t[i] * std::pow(t[i + 1] / t[i], x - float(i)); }
    // 0..3 Pegel der Stimmen, 4 Original, 5 Attack, 6 Verstimmung, 7 Filter
    void shape(const float* p)
    {
        for (int v = 0; v < 5; ++v)
        {
            const float g = p[v] < -39.5f ? 0.0f : db(p[v]) * b.norm[v], q = PolyBank::ratio(v);
            for (int k = 0; k < b.N; ++k)
            {
                const float in = b.f[k], fo = in * q; float w = g; if (fo > sr * 0.45f) w = 0;
                if (v < 2) { const float x = in / 260; w *= x / std::sqrt(1 + x * x); }                       // tiefe Stimmen unten schlank, damit sie nicht wummern
                if (v < 2) { const float x = fo / p[7], y = 1 - x * x; w /= std::sqrt(y * y + 2 * x * x); }   // Filter nur auf den Stimmen
                if (v < 2) { const float x = fo / p[7] / 1.0f; w /= 1 + x * x * x * x; }
                else if (v < 4) { const float x = fo / (v == Up2() ? p[7] * 1.32f : p[7]), y = 1 - x * x, o = fo / 1317, h = in / 8386; w /= std::sqrt((y * y + x * x * 2.3f) * (1 + o * o) * (1 + h * h)); }   // die hohen Stimmen sind oben runder
                b.want[v][k] = w;
            }
        }
    }
    void process(float* l, float* r, int n, bool st, const float* p, const Ctx& c, juce::SmoothedValue<float>& in) override
    {
        juce::ignoreUnused(r, st, c, in); bool same = ! fresh; for (int i = 0; i < 8; ++i) same = same && last[i] == p[i]; if (! same) { std::copy(p, p + 8, last); shape(p); if (fresh) b.glide(1); }
        const bool slow = p[5] > 0.05f; const float up = slow ? 1 - std::exp(-1 / float(sr * attackTime(p[5]))) : 1.0f, d0 = p[4] < -39.5f || slow ? 0.0f : db(p[4]), gk = 1 - std::exp(-16 / float(sr * 0.012)), dk = 1 - std::exp(-1 / float(sr * 0.012)); const float goal = p[6] <= 0.05f ? 0.0f : p[6] < 5 ? 3.5f * p[6] : 17.5f + 4.5f * (p[6] - 5); if (fresh) { direct = d0; cents = goal; b.sway(cents, 0); } fresh = false;
        bool on[5]; for (int v = 0; v < 5; ++v) { on[v] = p[v] > -39.5f && (v < 4 || slow); if (! on[v]) for (int k = 0; k < b.N && ! on[v]; k += 7) on[v] = b.gain[v][k] > 1e-5f; } if (! slow) std::fill(b.want[4], b.want[4] + b.N, 0.0f); else if (! same || b.want[4][0] == 0) shape(p);
        for (int i = 0; i < n; ++i)
        {
            if ((i & 15) == 0) b.glide(gk); if ((i & 7) == 0 && (goal > 0 || cents > 0)) { cents += (goal - cents) * gk; if (goal == 0 && cents < 0.01f) cents = 0; b.sway(cents, Osc::sine(lfo.step(16, sr))); } const float x = l[i]; float lo, hi, dr; b.run(x, up, on, lo, hi, dr);
            direct += (d0 - direct) * dk; l[i] = x * direct + dr + lo + hi;
        }
    }
};
} // namespace gk
