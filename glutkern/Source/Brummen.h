// Zieht Netzbrummen ab, auch waehrend du spielst. Netzbrummen besteht aus festen Vielfachen von 50 oder 60 Hz, die alle an derselben Phase haengen.
// Hum misst Staerke und Phase jedes Vielfachen, sobald es allein zu hoeren ist, und erzeugt danach ein Gegenstueck, das vom Eingang abgezogen wird.
// Saiten bleiben unberuehrt: Es wird nichts gefiltert und nichts geregelt, sondern genau die gelernte Schwingung abgezogen. Ohne gelerntes Brummen bleibt das Signal bitgenau.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>

namespace gk
{
struct Hum
{
    using C = std::complex<float>; static constexpr int H = 64, K = 14, Short = 7, V = 8; static constexpr double Tau = 6.283185307179586;      // H: Vielfache, K: Fenster fuers Lernen, V: Breite der Rechenschleifen

    // Misst alle Vielfachen einer Grundfrequenz. Zwei ueberlappende Hann-Fenster von rund 0,2 s, alle rund 0,1 s ein neues Ergebnis.
    struct Bank
    {
        double base = 50, f = 50, th = 0, sr = 48000; int cycles = 5, count = 0, at = 0, len = 4800; bool half = false;
        alignas(32) float pr[H] {}, pi[H] {}, sr1[H] {}, si1[H] {}, ar[2][H] {}, ai[2][H] {}; C z[H] {}; float wr = 1, wi = 0, wsr = 1, wsi = 0; int warm = 0;
        void start(double b, double rate) { base = f = b; sr = rate; th = 0; cycles = b > 55 ? 6 : 5; warm = 0; for (auto& a : ar) std::fill(a, a + H, 0.0f); for (auto& a : ai) std::fill(a, a + H, 0.0f); half = false; frame(); }
        void frame()       // neuer Abschnitt: genau 'cycles' Netzperioden, Zeiger frisch aus der Phase
        {
            len = std::max(1, int(std::lround(cycles * sr / f))); at = 0; const int top = int(std::min(0.42 * sr, 3900.0) / base); count = std::min(H, top);
            for (int h = 0; h < H; ++h) { const double a = Tau * std::fmod((h + 1) * th, 1.0), s = Tau * (h + 1) * f / sr; pr[h] = float(std::cos(a)); pi[h] = float(std::sin(a)); sr1[h] = float(std::cos(s)); si1[h] = float(std::sin(s)); }
            wr = 1; wi = 0; wsr = float(std::cos(Tau * 0.5 / len)); wsi = float(std::sin(Tau * 0.5 / len));
        }
    };

    std::atomic<bool> on { true }, relearn { false };                  // on: Brummen abziehen. relearn: alles vergessen
    std::atomic<float> shownHz { 0 }, shownDb { -150 }, shownCut { 0 };  // Anzeige: Netzfrequenz, Pegel des Brummens am Eingang, gemessene Absenkung

    void prepare(double s) { sr = s; forget(); mix = 0; }
    void forget() { bank[0].start(50, sr); bank[1].start(60, sr); active = -1; weak = 1; job[0].stage = job[1].stage = 0; for (int h = 0; h < H; ++h) { m[h] = {}; cr[h] = ci[h] = dr[h] = di[h] = 0; sig[h] = 0; } for (auto& n : filled) n = 0; age = 0; lost = 0; shownHz = 0; shownDb = -150; shownCut = 0; }
    bool running() const { return active >= 0; }

    void process(float* d, int n, bool enabled)
    {
        const bool want = enabled && on.load(std::memory_order_relaxed); if (relearn.exchange(false)) forget();
        if (! want && mix <= 0) { if (asleep) return; asleep = true; forget(); return; } asleep = false; const float mk = 1.0f / float(sr * 0.05) * (want ? 1.0f : -1.0f);
        for (int i = 0; i < n; )
        {
            int run = std::min(n - i, 8192); for (int b = 0; b < 2; ++b) if (active < 0 || active == b) run = std::min(run, bank[b].len - bank[b].at);
            for (int b = 0; b < 2; ++b) if (active < 0 || active == b) listen(bank[b], d + i, run, active == b, mk);
            if (active < 0) mix = std::clamp(mix + mk * float(run), 0.0f, 1.0f); else for (int k = 0; k < run; ++k) d[i + k] = buf[k];
            i += run; now += run; for (int b = 0; b < 2; ++b) if (job[b].stage > 0 && job[b].stage < 9) for (job[b].wait += run; job[b].wait >= 64 && job[b].stage > 0 && job[b].stage < 9; job[b].wait -= 64) work(b); const int was = active; for (int b = 0; b < 2; ++b) if (was < 0 || was == b) if (bank[b].at >= bank[b].len) { ended(b); if (was < 0 && active >= 0) break; }
        }
    }

private:
    double sr = 48000; Bank bank[2]; int active = -1; C m[H] {}; float sig[H] {}; alignas(32) float cr[H] {}, ci[H] {}, dr[H] {}, di[H] {};     // m: gelerntes Brummen. c: gerade abgezogen, laeuft mit d weich zum Ziel. sig: Rauschleistung je Vielfachem
    C hist[2][K][H] {}; double ref[2][K] {}; long long when[2][K] {}, now = 0; int filled[2] {}, hp[2] {}; float mix = 0, buf[8192] {}; int age = 0, lost = 0; bool asleep = false;

    void listen(Bank& b, const float* x, int n, bool subtract, float mk)
    {
        const int N = (b.count + V - 1) / V * V; const int up = b.half ? 1 : 0; float wr = b.wr, wi = b.wi;
        for (int i = 0; i < n; ++i)
        {
            const float rise = 0.5f - 0.5f * wr, a = x[i] * rise, c = x[i] * (1 - rise); float sum[V] {}; float* ar0 = b.ar[up]; float* ai0 = b.ai[up]; float* ar1 = b.ar[1 - up]; float* ai1 = b.ai[1 - up];
            for (int h = 0; h < N; h += V) for (int v = 0; v < V; ++v)
            {
                const int k = h + v; const float r = b.pr[k], q = b.pi[k]; ar0[k] += a * r; ai0[k] -= a * q; ar1[k] += c * r; ai1[k] -= c * q;
                if (subtract) { sum[v] += cr[k] * r - ci[k] * q; cr[k] += dr[k]; ci[k] += di[k]; }
                b.pr[k] = r * b.sr1[k] - q * b.si1[k]; b.pi[k] = r * b.si1[k] + q * b.sr1[k];
            }
            const float w = wr * b.wsr - wi * b.wsi; wi = wr * b.wsi + wi * b.wsr; wr = w;
            if (subtract) { float s = 0; for (float v : sum) s += v; mix = std::clamp(mix + mk, 0.0f, 1.0f); buf[i] = x[i] - s * mix; }
        }
        b.wr = wr; b.wi = wi; b.at += n;
    }

    static C turned(double cycles) { const double a = -Tau * (cycles - std::floor(cycles)); return { float(std::cos(a)), float(std::sin(a)) }; }
    static C mul(C a, C b) { return { a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real() }; }      // std::complex prueft sonst jedes Produkt auf NaN

    void ended(int which)
    {
        Bank& b = bank[which]; const int done = b.half ? 0 : 1; b.half = ! b.half; for (int h = 0; h < H; ++h) { b.z[h] = C(b.ar[done][h], b.ai[done][h]) * (2.0f / float(b.len)); b.ar[done][h] = b.ai[done][h] = 0; }
        b.th = std::fmod(b.th + double(b.len) * b.f / sr, 1.0); const double hop = b.len / sr; if (b.warm < 2) { ++b.warm; b.frame(); return; }
        // Zu jeder Messung gehoeren Zeit und Zeigerphase in der Mitte ihres Fensters
        auto& p = hp[which]; for (int h = 0; h < H; ++h) hist[which][p][h] = b.z[h]; when[which][p] = now - b.len; ref[which][p] = b.th - double(b.len) * b.f / sr; p = (p + 1) % K; filled[which] = std::min(filled[which] + 1, K);
        while (job[which].stage > 0 && job[which].stage < 9) work(which);      // reicht die Zeit nie ganz, dann hier zu Ende
        const bool found = job[which].stage == 9; job[which].stage = 0; if (found) take(which);
        if (which == active) { track(b, hop); if (active < 0) return; show(b); }
        ask(which, which == active ? Short : K, hop); b.frame();
        if (which == active) aim(b);
    }

    // Verschiebt die Phase um dphi Perioden und haelt die laufende Ausgabe stetig
    void shift(int which, double dphi)
    {
        Bank& b = bank[which]; b.th += dphi; b.th -= std::floor(b.th); const C one = turned(dphi); C w = one;
        const auto spin = [](float& r, float& i, C q) { const C v = mul({ r, i }, q); r = v.real(); i = v.imag(); };
        for (int h = 0; h < H; ++h) { if (which == active) spin(cr[h], ci[h], w); for (int s = 0; s < 2; ++s) spin(b.ar[s][h], b.ai[s][h], w); b.z[h] = mul(b.z[h], w); w = mul(w, one); }
    }

    // Sind die letzten 'k' Messungen eine gleichbleibende Schwingung auf Vielfachen der Netzfrequenz? Nur dann ist es Brummen: eine Saite liegt daneben und wird leiser.
    // Die Suche nach der genauen Frequenz ist auf viele kleine Schritte verteilt, damit kein einzelner Audioblock lange rechnet.
    struct Job { int stage = 0, k = 0, i = 0, wait = 0; double hop = 0, mid = 0, best = 0, bs = -1; long long from = 0; C z[K][H], mean[H]; float var[H]; } job[2];
    void ask(int which, int k, double hop)
    {
        if (filled[which] < k) return; Bank& b = bank[which]; Job& o = job[which]; const int n = b.count; double all = 0; o.from = when[which][(hp[which] - k + 2 * K) % K];
        for (int j = 0; j < k; ++j) { const int q = (hp[which] - k + j + 2 * K) % K; const C one = turned(b.th - b.f * double(now - when[which][q]) / sr - ref[which][q]); C w = one; for (int h = 0; h < n; ++h) { o.z[j][h] = mul(hist[which][q][h], w); w = mul(w, one); all += std::norm(o.z[j][h]); } }
        if (all <= 1e-13) return; o.stage = 1; o.k = k; o.i = 0; o.wait = 0; o.hop = hop; o.mid = 0; o.best = 0; o.bs = -1;
    }
    void work(int which)        // ein Schritt: eine Frequenz pruefen, zuletzt bewerten
    {
        Job& o = job[which]; const Bank& b = bank[which]; const int n = b.count, k = o.k; const bool own = which == active;
        struct S { double wide, step; int top; }; const S st[] { own ? S { 0.05, 0.01, std::min(n, 10) } : S { 0.12, 0.015, std::min(n, 10) }, { 0.012, 0.004, std::min(n, 30) }, { 0.004, 0.001, n } };
        if (o.stage <= 3)
        {
            const S& c = st[o.stage - 1]; const double d = o.mid - c.wide + o.i * c.step; double s = 0; const C one = turned(d * o.hop); C step = one;
            for (int h = 0; h < c.top; ++h) { C w = 1, a = 0; for (int j = 0; j < k; ++j) { a += mul(o.z[j][h], w); w = mul(w, step); } s += std::norm(a); step = mul(step, one); }
            if (s > o.bs) { o.bs = s; o.best = d; } if (++o.i * c.step > 2 * c.wide + 0.5 * c.step) { o.mid = o.best; o.bs = -1; o.i = 0; ++o.stage; } return;
        }
        const C one = turned(o.best * o.hop); C step = one; double coherent = 0, loose = 0, early = 0, late = 0, strongest = 0, known = 0; int sure = 0;
        for (int h = 0; h < n; ++h)
        {
            C w = 1, a = 0, first = 0; float e = 0; for (int j = 0; j < k; ++j) { a += mul(o.z[j][h], w); e += std::norm(o.z[j][h]); w = mul(w, step); if (j == k / 2 - 1) first = a; } step = mul(step, one); const C last = (a - first) / float(k - k / 2); first /= float(k / 2); a /= float(k);
            const float v = std::max(0.0f, e / float(k) - std::norm(a)) + 1e-18f, snr = std::norm(a) * float(k) / (v * 1.5f); o.var[h] = v; loose += v; o.mean[h] = snr > 14 ? a : C();
            if (snr > 14) { const double q = std::norm(a); coherent += q; early += std::norm(first); late += std::norm(last); strongest = std::max(strongest, q); if (std::norm(m[h]) > 0) known += q; ++sure; }
        }
        // Brummen hat mehrere Vielfache und bleibt gleich laut. Ein Oberton, der zufaellig auf dem Raster liegt, ist allein und klingt ab.
        const bool level = late > early * 0.9 && late < early * 1.11; o.stage = 0;
        if (! level || sure < 3 || coherent > 0.0032) return;      // lauter als -28 dBFS ist kein Brummen, sondern Spiel oder ein Messton
        if (own) { if (loose > coherent * 0.03 + 2.5 * noise()) return; if (strongest > 0.9 * coherent && known < 0.9 * coherent) return; }
        else if (loose > coherent * 0.15 || strongest > 0.97 * coherent || other(which, k)) return;
        o.stage = 9;
    }
    void take(int which)
    {
        Bank& b = bank[which]; Job& o = job[which]; const bool fresh = which != active; if (fresh) { active = which; for (int h = 0; h < H; ++h) cr[h] = ci[h] = dr[h] = di[h] = 0; }
        shift(which, o.best * double(now - o.from) / sr); b.f += fresh ? o.best : o.best * 0.3; for (int h = 0; h < H; ++h) { m[h] = h < b.count ? o.mean[h] : C(); sig[h] = h < b.count ? o.var[h] : 0; }
        if (fresh) filled[which] = 0; age = 0; lost = 0;
    }
    bool other(int which, int k) const { const int o = 1 - which; return filled[o] < std::min(k, K - 1) || power(which) < power(o); }      // Klingt es auf dem anderen Raster staerker? 300 und 600 Hz gehoeren zu beiden
    double power(int w) const { double s = 0; for (int h = 0; h < bank[w].count; ++h) for (int j = 0; j < K; ++j) s += std::norm(hist[w][j][h]) / K; return s; }
    double noise() const { double s = 0; for (float v : sig) s += v; return s; }

    // Folgt dem Netz: Phase und Frequenz aus allen Vielfachen, die gerade frei von Saiten sind
    void track(Bank& b, double hop)
    {
        const int n = b.count; float w[H] {}, tol[H] {}; C q[H] {}; float total = 0; int have = 0;
        for (int h = 0; h < n; ++h) if (const float p = std::norm(m[h]); p > 0) { const float r = sig[h] / p; if (r > 0.1f) continue; w[h] = std::sqrt(p) / (r + 0.02f); tol[h] = 0.35f + 1.5f * std::sqrt(r); q[h] = mul(b.z[h], std::conj(m[h])) / p; total += w[h]; ++have; }
        if (have == 0) { ++age; return; }
        const double unsure = blur(age + 1, hop), wide = std::min(0.5, 3 * unsure + 0.004); const int steps = 24; double best = 0; float bs = -1;
        const auto fit = [&](double d) { float s = 0; const C one = turned(d); C t = one; for (int h = 0; h < n; ++h) { if (w[h] > 0) s += w[h] * std::max(0.0f, 1 - std::norm(mul(q[h], t) - 1.0f) / (tol[h] * tol[h])); t = mul(t, one); } return s; };
        for (int i = -steps; i <= steps; ++i) if (const float s = fit(wide * i / steps); s > bs) { bs = s; best = wide * i / steps; }
        int in = 0; float share = 0; double num = 0, den = 0; for (int h = 0; h < n; ++h) if (w[h] > 0) { const C e = mul(q[h], turned((h + 1) * best)); if (std::norm(e - 1.0f) < tol[h] * tol[h]) { ++in; share += w[h]; const double g = w[h] * double(h + 1); num += g * std::arg(e) / Tau; den += g * (h + 1); } }
        if (in >= std::min(3, have) && share > (have < 6 ? 0.7f : in < 5 ? 0.4f : 0.2f) * total)
        {
            const double d = best + num / den; b.f += std::clamp(0.12 * d / hop, -0.02, 0.02); b.f = std::clamp(b.f, b.base - 0.5, b.base + 0.5); C before[H]; std::copy(b.z, b.z + H, before); shift(active, 0.6 * d); age = 0;
            if (share > 0.7f * total) for (int h = 0; h < n; ++h) if (w[h] > 0) { const C e = mul(before[h], turned((h + 1) * d)); if (std::norm(e - m[h]) < tol[h] * tol[h] * std::norm(m[h])) m[h] += (e - m[h]) * 0.25f; }
        }
        else ++age;
        // Weniger als gelernt? Dann ist der Lautstaerkeregler zu oder die Gitarre steht guenstiger. Zu viel abziehen hiesse Brummen dazugeben.
        float a = 0, c = 0; for (int h = 0; h < n; ++h) if (w[h] > 0) { a += std::min(std::norm(b.z[h]), std::norm(m[h])); c += std::norm(m[h]); } weak = c > 0 && a < 0.35f * c ? std::sqrt(a / c) * 0.7f : 1.0f; lost = weak < 0.5f ? lost + 1 : 0;
        if (lost > 40) forget();
    }
    float weak = 1; static double blur(int frames, double hop) { const double t = frames * hop; return 0.0005 + 0.002 * t + 0.001 * t * t; }      // so weit kann die Phase davongelaufen sein, in Perioden
    void aim(const Bank& b)        // neues Ziel fuer das Gegenstueck. Je unsicherer die Phase, desto weniger wird bei hohen Vielfachen abgezogen
    {
        const double u = age == 0 ? 0 : Tau * blur(age, b.len / sr); for (int h = 0; h < H; ++h) { const float k = weak * float(std::exp(-0.5 * u * u * (h + 1) * (h + 1))); const C t = m[h] * k; dr[h] = (t.real() - cr[h]) / float(b.len); di[h] = (t.imag() - ci[h]) / float(b.len); }
    }
    void show(const Bank& b)
    {
        if (active < 0) return; double a = 0, c = 0; for (int h = 0; h < b.count; ++h) { a += std::norm(m[h]); c += std::norm(b.z[h] - C(cr[h], ci[h])); } shownHz = float(b.base); shownDb = float(10 * std::log10(a * 0.5 + 1e-15)); if (age == 0) shownCut = float(10 * std::log10((a + 1e-15) / (c + 1e-15)));
    }
};
}
