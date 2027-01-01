// Virtuelles Tuning: loest die tiefe E-Saite aus dem Gitarrensignal, damit nur sie tiefer klingt. Kein JUCE, damit es sich allein messen laesst.
// 1. Alle 4 ms schaetzt ein kleines Netz, welche Toene klingen und welcher der tiefste ist (TiefsaiteNetz.h, gelernt an gerechneten Saiten, siehe werkzeug/tuning).
// 2. Liegt der tiefste Ton unter der Grenze (ab Werk bis 4. Bund, darunter gibt es ihn nur auf der tiefen Saite), gehoert er zur tiefen Saite.
// 3. Klingt sie allein, geht das ganze Signal in den Transposer. Klingen andere mit, zieht eine auf den Griff gerechnetes Filter nur die tiefe Saite heraus.
#pragma once
#include "Transpose.h"
#include <cstring>
namespace gk
{
// Zieht einen von mehreren bekannten Toenen aus dem Gemisch: das im Mittel beste Filter (Wiener) fuer genau diesen Griff, ohne Vorlauf.
// Es sieht nur jeden dec-ten Abtastwert der letzten 45 ms, das reicht bis gut 2 kHz. Fallen Teiltoene zweier Saiten zusammen, teilt es nach der ueblichen Staerke auf.
struct Picker
{
    static constexpr int Max = 256; static constexpr double Secs = 0.045, Decay = 0.05, Noise = 0.03;
    int n = 0; double fs = 4410; double k[Max] {}, r[Max] {}, a[Max] {}, x[Max] {}, t[Max] {}; double damp[Max] {};
    void prepare(double rate) { fs = rate; n = std::min(Max, int(Secs * fs)); for (int i = 0; i < n; ++i) damp[i] = std::exp(-i / (fs * Decay)); }
    void add(double pitch, double much, double* to)      // Aehnlichkeit eines gezupften Tons mit sich selbst, i Abtastwerte spaeter
    {
        const double f0 = 440 * std::exp2((pitch - 69) / 12), bend = 1.2e-4 * std::exp2((pitch - 40) / 6) * (pitch >= 50 ? 0.4 : 1.0);
        for (int h = 1; h < 40; ++h) { const double f = h * f0 * std::sqrt(1 + bend * h * h); if (f > std::min(2000.0, fs * 0.46)) break; const double g = much / ((1 + std::pow(f / 900, 4)) * (1 + h * h / 9.0)), w = 6.283185307179586 * f / fs, c = 2 * std::cos(w); double y0 = g, y1 = g * std::cos(w); for (int i = 0; i < n; ++i) { to[i] += y0 * damp[i]; const double y2 = c * y1 - y0; y0 = y1; y1 = y2; } }
    }
    // Loest das Gleichungssystem nach Levinson. out[i] gehoert zum Abtastwert vor i Schritten.
    void solve(const float* pitch, const float* much, int count, float* out)      // much: wie sicher der Ton klingt
    {
        std::fill(k, k + n, 0.0); std::fill(r, r + n, 0.0); add(pitch[0], 1, r); std::copy(r, r + n, k); for (int i = 1; i < count; ++i) add(pitch[i], much[i], k); k[0] *= 1 + Noise;
        std::fill(a, a + n, 0.0); std::fill(x, x + n, 0.0); a[0] = 1; double e = k[0]; x[0] = r[0] / e;
        for (int m = 1; m < n; ++m) { double q = 0; for (int i = 0; i < m; ++i) q += a[i] * k[m - i]; const double g = -q / e; for (int i = 0; i <= m; ++i) t[i] = a[i] + g * a[m - i]; std::copy(t, t + m + 1, a); e *= 1 - g * g; double z = r[m]; for (int i = 0; i < m; ++i) z -= x[i] * k[m - i]; z /= e; for (int i = 0; i <= m; ++i) x[i] += z * a[m - i]; }
        for (int i = 0; i < n; ++i) out[i] = float(x[i]);
    }
};

// Das Netz: zwei Zeitfenster als Spektrum hinein, je Halbton E2..E5 "klingt" und der tiefste Ton heraus
struct NoteNet
{
    static constexpr int F = 144, In = 2 * F + 1, H1 = 128, H2 = 96, Notes = 37, Out = 52; static constexpr double Secs[2] { 0.022, 0.046 };
    std::vector<float> w; std::vector<float> cs[2], ring, buf; int N[2] {}, dec = 10, at = 0, mask = 0; double b[2][5] {}, z[2][2] {}; float play[Notes] {}, low[15] {}, level = 0; std::vector<float> f, h1, h2, o;
    void prepare(double sr, const float* weights)
    {
        dec = std::max(1, int(std::lround(sr / 4410))); const double fs = sr / dec; w.assign(weights, weights + size()); int n = 1; while (n < fs * 0.06) n <<= 1; mask = n - 1; ring.assign((size_t) n, 0); at = 0; std::memset(z, 0, sizeof z); f.assign(In, 0); h1.assign(H1, 0); h2.assign(H2, 0); o.assign(Out, 0); std::fill(play, play + Notes, 0.0f); std::fill(low, low + 15, 0.0f); level = 0;
        for (int i = 0; i < 2; ++i) { const double wc = std::tan(3.14159265358979 * 1200 / sr), q = i ? 1.3065629648764 : 0.5411961001462, a0 = 1 + wc / q + wc * wc; b[i][0] = b[i][2] = wc * wc / a0; b[i][1] = 2 * b[i][0]; b[i][3] = 2 * (wc * wc - 1) / a0; b[i][4] = (1 - wc / q + wc * wc) / a0; }
        for (int i = 0; i < 2; ++i) { N[i] = int(std::lround(Secs[i] * fs)); cs[i].assign(size_t(2 * F * N[i]), 0); double s = 0; for (int k = 0; k < N[i]; ++k) s += std::sin(3.14159265358979 * (k + 0.5) / N[i]); for (int q = 0; q < F; ++q) for (int k = 0; k < N[i]; ++k) { const double p = 6.283185307179586 * 70 * std::exp2(q / 36.0) * (k - N[i] + 1) / fs, h = std::sin(3.14159265358979 * (k + 0.5) / N[i]) / s; cs[i][size_t((2 * q) * N[i] + k)] = float(std::cos(p) * h); cs[i][size_t((2 * q + 1) * N[i] + k)] = float(std::sin(p) * h); } } buf.assign((size_t) N[1], 0);
    }
    static constexpr int size() { return In * H1 + H1 + H1 * H2 + H2 + H2 * Out + Out; }
    float smooth(float x) { double v = x; for (int i = 0; i < 2; ++i) { const double y = b[i][0] * v + z[i][0]; z[i][0] = b[i][1] * v - b[i][3] * y + z[i][1]; z[i][1] = b[i][2] * v - b[i][4] * y; v = y; } return float(v); }
    void push(float y) { ring[(size_t) at] = y; at = (at + 1) & mask; }
    static float dot(const float* a, const float* c, int n) { float s0[8] {}; int i = 0; for (; i + 8 <= n; i += 8) for (int k = 0; k < 8; ++k) s0[k] += a[i + k] * c[i + k]; float s = 0; for (; i < n; ++i) s += a[i] * c[i]; for (float k : s0) s += k; return s; }
    void look()
    {
        float mx = 0; for (int i = 0; i < 2; ++i) { for (int k = 0; k < N[i]; ++k) buf[(size_t) k] = ring[size_t((at - N[i] + k) & mask)]; for (int q = 0; q < F; ++q) { const float c = dot(cs[i].data() + 2 * q * N[i], buf.data(), N[i]), s = dot(cs[i].data() + (2 * q + 1) * N[i], buf.data(), N[i]), e = c * c + s * s; f[size_t(i * F + q)] = e; mx = std::max(mx, e); } }
        mx += 1e-12f; for (int q = 0; q < 2 * F; ++q) f[(size_t) q] = 10 * std::log10(f[(size_t) q] / mx + 1e-5f) / 25 + 1; level = 10 * std::log10(mx); f[2 * F] = std::clamp(level / 50 + 1, -1.0f, 1.0f);
        const float* p = w.data(); const auto layer = [&p](const std::vector<float>& x, std::vector<float>& y, bool relu) { const int n = (int) x.size(), m = (int) y.size(); for (int j = 0; j < m; ++j) y[(size_t) j] = dot(p + j * n, x.data(), n); p += n * m; for (int j = 0; j < m; ++j) { y[(size_t) j] += p[j]; if (relu) y[(size_t) j] = std::max(0.0f, y[(size_t) j]); } p += m; }; layer(f, h1, true); layer(h1, h2, true); layer(h2, o, false);
        for (int k = 0; k < Notes; ++k) play[k] = 1 / (1 + std::exp(-o[(size_t) k])); float m = -1e9f, s = 0; for (int k = 0; k < 15; ++k) m = std::max(m, o[size_t(Notes + k)]); for (int k = 0; k < 15; ++k) s += low[k] = std::exp(o[size_t(Notes + k)] - m); for (float& k : low) k /= s;
    }
};

struct LowString
{
    static constexpr int Base = 40, Voices = 6;
    double sr = 48000; NoteNet net; Picker pick; Transposer shift; int limit = 4; bool chords = true;      // limit: bis zu diesem Bund gehoert ein tiefster Ton zur tiefen Saite. chords: Ein-Finger-Powerchords bis zum 12. Bund
    std::vector<float> line; int len = 0, turn = 0, spot = 0, dc = 0, hop = 176, hc = 0; float h[2][Picker::Max] {}; int cur = 0; float blend = 1;      // line: je Phase ein doppelt geschriebener Ring, damit das Filter am Stueck lesen kann
    int lowNote = -1, want = -1, wantFor = 0, lost = 0, others = 0, aloneFor = 0; bool alone = false, active = false; int idle = 0; float g = 0, m = 0; int age[NoteNet::Notes] {}, gone[NoteNet::Notes] {}; bool on[NoteNet::Notes] {};
    float hpz = 0, fast = 0, slow = 0, cents = 0; int calm = 0; float made[Voices] {}, sure[Voices] {}; int madeN = 0, form[Voices] {}, forms = 0;      // calm: Samples seit dem letzten Anschlag. cents: Verstimmung der tiefen Saite. made, sure: Toene, fuer die das Filter gilt. form: der letzte Griff, als Abstand zum tiefsten Ton
    void prepare(double s, const float* weights) { sr = s; net.prepare(s, weights); pick.prepare(s / net.dec); len = pick.n; line.assign(size_t(net.dec * len * 2), 0); hop = int(s * 0.004); shift.prepare(s); cents = 0; reset(); }
    void reset() { std::fill(line.begin(), line.end(), 0.0f); turn = spot = dc = hc = 0; lowNote = want = -1; wantFor = lost = others = aloneFor = madeN = forms = idle = 0; alone = active = false; g = m = hpz = fast = slow = 0; blend = 1; calm = 0; shift.reset(); std::fill(net.ring.begin(), net.ring.end(), 0.0f); std::memset(net.z, 0, sizeof net.z); std::memset(age, 0, sizeof age); std::memset(gone, 0, sizeof gone); std::memset(on, 0, sizeof on); }
    void think()
    {
        net.look(); if (net.low[14] > 0.6f || net.level < -78) return;      // still: Stand behalten, der naechste Ton ist meist wieder auf derselben Saite
        // tiefster Ton. Ohne neuen Anschlag darf er von der tiefen Saite aus ueber die Grenze rutschen (Bending, Slide)
        const bool held = lowNote >= 0 && calm > int(sr * 0.06); const auto sumTo = [&](int top, int& l) { float s0 = 0; l = 0; for (int k = 0; k <= std::min(12, top); ++k) { s0 += net.low[k]; if (net.low[k] > net.low[l]) l = k; } return s0; };
        int l = 0; float pl = sumTo(limit, l); if (pl < 0.6f && held) { int l2 = 0; const float p2 = sumTo(12, l2); if (p2 > 0.6f && std::abs(Base + l2 - lowNote) <= 1) { pl = p2; l = l2; } }
        if (pl < 0.6f && chords) { int l2 = 0; const float p2 = sumTo(12, l2); if (p2 > 0.6f && net.play[l2 + 5] > 0.5f && net.play[l2 + 10] > 0.5f && net.play[l2 + 7] < 0.5f) { pl = p2; l = l2; } }      // ein Finger ueber drei Saiten: Quarte und kleine Septime ueber dem Grundton
        if (pl > 0.6f) { lost = 0; if (want == l) ++wantFor; else { want = l; wantFor = 1; } if (wantFor >= 2 || pl > 0.93f) lowNote = Base + l; } else if (pl >= 0.3f) lost = 0; else if (++lost >= (calm < int(sr * 0.09) ? 3 : 10)) { lowNote = want = -1; wantFor = 0; }
        // welche Toene dazu klingen
        others = 0; for (int k = 0; k < NoteNet::Notes; ++k) { if (net.play[k] > 0.5f) { gone[k] = 0; if (++age[k] >= 2) on[k] = true; } else { age[k] = 0; if (net.play[k] < 0.3f && ++gone[k] >= 4) on[k] = false; } if (net.play[k] > 0.4f && std::abs(Base + k - lowNote) > 1) ++others; }
        const bool early = calm < int(sr * 0.045); float most = 0; for (int k = 0; k < NoteNet::Notes; ++k) if (std::abs(Base + k - lowNote) > 1) most = std::max(most, net.play[k]); const bool one = lowNote >= 0 && others == 0 && (alone || ! early || most < 0.12f); if (one == alone) aloneFor = 0; else if (++aloneFor >= (one ? 3 : 2)) { alone = one; aloneFor = 0; }
        if (alone && lowNote >= 0 && calm > int(sr * 0.11)) tune();
        if (lowNote < 0 || blend < 1) return;
        // Kurz nach dem Anschlag ist der Griff noch unsicher: jeder Ton zaehlt so viel, wie das Netz ihm zutraut, und der letzte Griff gilt als Vermutung, auch verschoben
        float now[Voices], much[Voices]; int c = 0; now[c] = float(lowNote) + cents * 0.01f; much[c++] = 1; const auto add = [&](int note, float w) { if (std::abs(note - lowNote) <= 1 || c >= Voices) return; const float q = float(note) + cents * 0.005f; for (int i = 1; i < c; ++i) if (std::abs(now[i] - q) < 0.5f) { much[i] = std::max(much[i], w); return; } now[c] = q; much[c++] = w; };
        for (int k = 0; k < NoteNet::Notes; ++k) if (on[k] && (! early || net.play[k] > 0.1f)) add(Base + k, early ? std::max(0.3f, net.play[k]) : 1.0f); if (early) { for (int i = 0; i < forms; ++i) add(lowNote + form[i], 0.4f); for (int k = 0; k < NoteNet::Notes; ++k) if (! on[k] && net.play[k] > 0.15f) add(Base + k, net.play[k]); }
        else { forms = c - 1; for (int i = 1; i < c; ++i) form[i - 1] = int(std::lround(now[i] - now[0])); }
        bool same = c == madeN; for (int i = 0; i < c && same; ++i) same = std::abs(now[i] - made[i]) < 0.04f && std::abs(much[i] - sure[i]) < 0.2f; if (same) return;
        std::copy(now, now + c, made); std::copy(much, much + c, sure); madeN = c; cur ^= 1; pick.solve(now, much, c, h[cur]); blend = g > 0 ? 0.0f : 1.0f;
    }
    // Wie weit liegt die allein klingende tiefe Saite neben dem Halbton? Drei Perioden Abstand, 60 ms Fenster
    void tune()
    {
        const double fs = sr / net.dec, T = 3 * fs / (440 * std::exp2((lowNote - 69) / 12.0)); const int lo = int(T * 0.965), hi = int(T * 1.035) + 1, W = int(fs * 0.055); if (hi - lo > 30 || W + hi >= net.mask) return; const auto y = [&](int i) { return net.ring[size_t((net.at - 1 - i) & net.mask)]; }; float c[32], best = -2; int bi = 0;
        for (int L = lo; L <= hi; ++L) { float a = 0, e1 = 1e-12f, e2 = 1e-12f; for (int i = 0; i < W; ++i) { const float u = y(i), v = y(i + L); a += u * v; e1 += u * u; e2 += v * v; } c[L - lo] = a / std::sqrt(e1 * e2); if (c[L - lo] > best) { best = c[L - lo]; bi = L - lo; } }
        if (best < 0.9f || bi == 0 || bi == hi - lo) return; const float d = c[bi - 1] - 2 * c[bi] + c[bi + 1], f = d < -1e-9f ? 0.5f * (c[bi - 1] - c[bi + 1]) / d : 0; const float off = float(1200 * std::log2(T / (lo + bi + f))); if (std::abs(off) < 45) cents += 0.05f * (off - cents);
    }
    // low: Anteil der tiefen Saite, schon verschoben um semis. Rueckgabe: der Rest
    float tick(float x, float semis, float& low, bool go = true)      // go = false: weich zurueck zum unveraenderten Signal, danach ist active wieder false
    {
        if (! active) { if (! go) { low = 0; return x; } reset(); active = true; } hpz += 0.12f * (x - hpz); const float e = (x - hpz) * (x - hpz); fast += (e - fast) * float(1 / (sr * 0.0007)); slow += (fast - slow) * float(1 / (sr * (fast > slow ? 0.012 : 0.05))); if (calm < (1 << 28)) ++calm; if (fast > 1e-8f && fast > 6 * slow && calm > sr * 0.045) calm = 0;
        const float y = net.smooth(x); if (++dc >= net.dec) { dc = 0; net.push(y); }
        float* p = line.data() + turn * 2 * len; const int at = len - 1 - spot; p[at] = p[at + len] = x; const float* z = p + at; if (++turn >= net.dec) { turn = 0; if (++spot >= len) spot = 0; }      // z[i]: der Wert vor i * dec Samples
        float part = 0; if (g > 0 && m < 1) { part = NoteNet::dot(h[cur], z, len); if (blend < 1) part = blend * part + (1 - blend) * NoteNet::dot(h[cur ^ 1], z, len); } if (blend < 1) blend = std::min(1.0f, blend + float(1 / (sr * 0.004)));
        if (go) idle = 0; else if (g <= 0 && ++idle > int(sr * 0.06)) { active = false; low = 0; return x; } if (++hc >= hop) { hc = 0; if (go) think(); }
        const float step = float(1 / (sr * 0.005)); g = std::clamp(g + (go && lowNote >= 0 ? step : -step), 0.0f, 1.0f); m = std::clamp(m + (alone ? step : -step), 0.0f, 1.0f); part = g * (part + m * (x - part)); low = shift.tick(part, semis); return x - part;
    }
};
}
