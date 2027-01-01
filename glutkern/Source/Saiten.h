// Alle Saiten auf einmal stimmen: ein durchgeschlagener Griff ohne Greifhand wird in die einzelnen Saiten zerlegt. Laeuft nie im Audio-Thread.
// Die Stimmung ist bekannt. Gesucht wird fuer jede Saite die Tonhoehe, die ihre Obertoene am besten erklaert, waehrend die Obertoene der anderen Saiten herausgerechnet werden.
#pragma once
#include <vector>
#include <array>
#include <complex>
#include <algorithm>
#include <cmath>
#include "Dsp.h"

namespace gk
{
struct StringReading { bool heard = false, own = false; float cents = 0, level = -100, trust = 0; };      // cents: Abweichung vom Sollton. own: klingt eindeutig, nicht nur in Obertoenen, die sie mit anderen teilt. level: dB unter der lautesten Saite. trust: Abstand zur naechstbesten Deutung, 0..1

class Strings
{
public:
    static constexpr int Max = 8, Harm = 10; double tie = 0.3; static constexpr double Rate = 4000, Top = 1700, Range = 130;      // Range: so weit darf eine Saite daneben liegen (Cent)

    // x: Fenster mit etwa Rate Abtastwerten je Sekunde, nach dem Anschlag. tuning: MIDI-Noten der Leersaiten
    std::vector<StringReading> analyse(const float* x, int n, double sr, const std::vector<int>& tuning)
    {
        rate = sr; len = n; transform(x, n); S.clear(); std::vector<StringReading> out(tuning.size()); if (n < 800) return out;
        for (int m : tuning) { One s; s.want = 440 * std::pow(2.0, (m - 69) / 12.0); S.push_back(s); }
        std::vector<int> order(tuning.size()); for (size_t i = 0; i < order.size(); ++i) order[i] = (int) i; std::sort(order.begin(), order.end(), [&](int a, int b) { return tuning[(size_t) a] < tuning[(size_t) b]; });
        for (int pass = 0; pass < 3; ++pass) for (int i : order) search(S[(size_t) i], limits(i, order), pass);
        double top = 0; for (auto& s : S) { strength(s); top = std::max(top, s.energy); }
        for (size_t i = 0; i < S.size(); ++i) { auto& s = S[i]; auto& o = out[i]; o.cents = float(s.cents); o.level = float(10 * std::log10(s.energy / std::max(top, 1e-30) + 1e-10)); o.trust = float(s.margin); const double own = 10 * std::log10(s.own / std::max(top, 1e-30) + 1e-12), over = 10 * std::log10(s.excess + 1e-12); o.own = own > -30 && s.margin > 0.4;
            // Hat die Saite Obertoene fuer sich, entscheiden die. Sonst muss sie deutlich staerker klingen, als es die tieferen Saiten an dieser Stelle tun wuerden
            o.heard = o.own || (s.score > 0.3 && s.margin > 0.6 && (over > 3 || over < -100)); }
        return out;
    }
    struct Partial { double hz, room; };      // room: Energie, die dieser Oberton nach dem Klangbild seiner Saite haben duerfte
    struct One { double env[Harm + 11] {}; double want = 0, cents = 0, stiff = 8e-5, score = 0, energy = 0, margin = 0, own = 0, excess = 0; bool on = false; double part(int h) const { return want * std::pow(2.0, cents / 1200) * h * std::sqrt((1 + stiff * h * h) / (1 + stiff)); } };
    std::vector<One> S;

private:
    using C = std::complex<double>; static constexpr int Bits = 14, Len = 1 << Bits; std::vector<C> F; double rate = Rate; int len = 0;
    void transform(const float* x, int n)
    {
        // Hann-Fenster, Zeitnullpunkt in der Fenstermitte: dann ist das Bild eines Tons rein reell verteilt
        std::vector<C> a((size_t) Len); n = std::min(n, Len); const double mid = (n - 1) * 0.5; double sum = 0;
        for (int i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos(2 * M_PI * (i + 0.5) / n); sum += w; a[(size_t) i] = x[i] * w; }
        for (int i = 1, j = 0; i < Len; ++i) { int b = Len >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[(size_t) i], a[(size_t) j]); }
        for (int l = 2; l <= Len; l <<= 1) { const C w = std::polar(1.0, -2 * M_PI / l); std::vector<C> t((size_t) l / 2); t[0] = 1; for (int k = 1; k < l / 2; ++k) t[(size_t) k] = k % 64 ? t[(size_t) k - 1] * w : std::polar(1.0, -2 * M_PI * k / l); for (int i = 0; i < Len; i += l) for (int k = 0; k < l / 2; ++k) { const C u = a[(size_t) (i + k)], v = a[(size_t) (i + k + l / 2)] * t[(size_t) k]; a[(size_t) (i + k)] = u + v; a[(size_t) (i + k + l / 2)] = u - v; } }
        F.assign((size_t) Len / 2, {}); for (int k = 0; k < Len / 2; ++k) F[(size_t) k] = a[(size_t) k] * std::polar(1.0 / sum, 2 * M_PI * k * mid / Len);
    }
    double kernel(double hz) const { const double u = hz * len / rate; const double a = std::abs(u); if (a < 1e-6) return 1; if (std::abs(a - 1) < 1e-6) return 0.5; return std::sin(M_PI * u) / (M_PI * u) / (1 - u * u); }

    // Wie viel Energie erklaert ein Ton bei hz zusaetzlich zu den bekannten Toenen in der Naehe? amp: seine Staerke
    double gain(double hz, const Partial* near, int count, double& total, double* amp = nullptr) const
    {
        const double res = rate / len, step = rate / Len; const int a = std::max(1, (int) std::ceil((hz - 1.6 * res) / step)), b = std::min(Len / 2 - 1, (int) std::floor((hz + 1.6 * res) / step)), hop = std::max(1, int(res / step / 4));
        constexpr int M = 6; double f[M], room[M]; int m = 0; for (int i = 0; i < count && m < M - 1; ++i) if (std::abs(near[i].hz - hz) < 3 * res) { bool twin = false; for (int j = 0; j < m; ++j) if (std::abs(f[j] - near[i].hz) < 0.12 * res) { twin = true; room[j] += near[i].room; } if (! twin) { room[m] = near[i].room; f[m++] = near[i].hz; } }
        f[m] = hz; room[m++] = 0; double G[M][M] {}, re[M] {}, im[M] {}; total = 0;
        for (int k = a; k <= b; k += hop) { double w[M]; const C v = F[(size_t) k]; total += std::norm(v); for (int i = 0; i < m; ++i) { w[i] = kernel(k * step - f[i]); re[i] += w[i] * v.real(); im[i] += w[i] * v.imag(); for (int j = 0; j <= i; ++j) G[i][j] += w[i] * w[j]; } }
        // Cholesky: der letzte Ton kommt zuletzt, sein Anteil ist genau der Zugewinn
        const double unit = G[m - 1][m - 1]; double got = 0; for (int i = 0; i < m; ++i) { G[i][i] *= 1.0005; if (i < m - 1) G[i][i] += unit * std::min(50.0, tie * total / unit / std::max(room[i], 1e-30)); for (int j = 0; j <= i; ++j) { double s = G[i][j]; for (int k = 0; k < j; ++k) s -= G[i][k] * G[j][k]; if (i == j) G[i][i] = std::sqrt(std::max(s, 1e-12)); else G[i][j] = s / G[j][j]; } for (int k = 0; k < i; ++k) { re[i] -= G[i][k] * re[k]; im[i] -= G[i][k] * im[k]; } re[i] /= G[i][i]; im[i] /= G[i][i]; got = re[i] * re[i] + im[i] * im[i]; }
        if (amp) *amp = std::sqrt(got) / G[m - 1][m - 1]; return got;
    }
    // Hoehere Saiten duerfen hier alles erklaeren: ihr Klangbild ist an dieser Stelle nur geschaetzt
    std::vector<Partial> others(const One& s, double lo, double hi) const { std::vector<Partial> v; for (auto& o : S) if (&o != &s && o.on) for (int h = 1; h <= Harm + 10; ++h) { const double f = o.part(h); if (f > hi) break; if (f >= lo) v.push_back({ f, o.want < s.want ? o.env[h] : 1e9 }); } return v; }
    bool shared(const One& s, int h) const { const double f = s.part(h), res = rate / len; for (auto& o : S) if (&o != &s) for (int k = 1; k <= Harm; ++k) if (std::abs(o.part(k) - f) < (o.on ? 1.5 * res : std::max(1.5 * res, 0.025 * f))) return true; return false; }
    // Klangbild einer Saite aus den Obertoenen, die sie fuer sich allein hat. Dazwischen wird geschaetzt.
    void envelope(One& s)
    {
        double db[Harm + 11]; bool ok[Harm + 11] {}; int last = 0; const double res = rate / len;
        for (int h = 1; h <= Harm + 10 && s.part(h) < Top; ++h) if (! shared(s, h)) { const int a = int((s.part(h) - res) * Len / rate), b = int((s.part(h) + res) * Len / rate) + 1; double m = 0; for (int k = std::max(1, a); k <= std::min(b, Len / 2 - 1); ++k) m = std::max(m, std::norm(F[(size_t) k])); db[h] = 10 * std::log10(m + 1e-30); ok[h] = true; }
        for (int h = 1; h <= Harm + 10; ++h) { if (ok[h]) { last = h; } else { int next = h + 1; while (next <= Harm + 10 && ! ok[next]) ++next; const bool r = next <= Harm + 10; const double k = last && r ? double(h - last) / (next - last) : 0; db[h] = last && r ? db[last] + (db[next] - db[last]) * k : last ? db[last] - 20 * std::log10(double(h) / last) : r ? db[next] : -300; } }
        for (int h = 1; h <= Harm + 10; ++h) s.env[h] = std::pow(10.0, db[h] / 10);
    }
    std::pair<double, double> limits(int i, const std::vector<int>& order) const
    {
        double lo = -Range, hi = Range; for (int j : order) if (j != i) { const double d = 1200 * std::log2(S[(size_t) j].want / S[(size_t) i].want); if (d < 0) lo = std::max(lo, d * 0.5); if (d > 0) hi = std::min(hi, d * 0.5); } return { lo, hi };
    }
    void search(One& s, std::pair<double, double> lim, int pass)
    {
        struct H { int h; std::vector<Partial> near; double peak; }; std::vector<H> hs; s.on = false; const double up = std::pow(2.0, Range / 1200) * 1.01;
        for (int h = 1; h <= Harm && s.want * h < Top; ++h) hs.push_back({ h, others(s, s.want * h / up - 6, s.want * h * up + 6), 0 });
        const auto coarse = [&](double c, auto&& f) { One t = s; t.cents = c; for (auto& h : hs) { double tot; const double g = gain(t.part(h.h), h.near.data(), (int) h.near.size(), tot); f(h, g, tot); } };
        const double fine = 1200 / M_LN2 * (rate / len) / (s.want * (double) hs.size()) * 0.3, stepC = std::clamp(fine, 1.0, 8.0); std::vector<std::vector<double>> table; std::vector<double> at;
        for (double c = lim.first; c <= lim.second; c += stepC) { at.push_back(c); table.emplace_back(); coarse(c, [&](H& h, double g, double tot) { h.peak = std::max(h.peak, tot); table.back().push_back(g); }); }
        double most = 1e-30; for (auto& h : hs) most = std::max(most, h.peak); const auto weigh = [&](const H& h) { return std::pow(h.peak / most, 0.25) / std::max(h.peak, 1e-30); };
        double best = -1, norm = 0; for (auto& h : hs) norm += std::pow(h.peak / most, 0.25); int pick = 0;
        for (size_t i = 0; i < at.size(); ++i) { double v = 0; for (size_t k = 0; k < hs.size(); ++k) v += table[i][k] * weigh(hs[k]); if (v > best) { best = v; pick = (int) i; } }
        const auto value = [&](double c, double b) { const double keep = s.stiff; s.stiff = b; double v = 0; coarse(c, [&](H& h, double g, double) { v += g * weigh(h); }); s.stiff = keep; return v; };
        double c = at[(size_t) pick], b = s.stiff; best = value(c, b);
        for (double d = stepC; d > 0.15; d *= 0.5) for (int k = 0; k < 2; ++k) { for (double q : { c - d, c + d }) if (const double v = value(q, b); v > best) { best = v; c = q; } if (pass > 0) for (double q : { b / (1 + d * 0.15), b * (1 + d * 0.15) }) if (q > 5e-6 && q < 6e-4) if (const double v = value(c, q); v > best) { best = v; b = q; } }
        s.cents = c; s.stiff = b; s.score = best / norm; { double second = 0; for (size_t i = 0; i < at.size(); ++i) if (std::abs(at[i] - c) > std::max(12.0, 1200 / M_LN2 * (rate / len) / s.want)) { double v = 0; for (size_t k = 0; k < hs.size(); ++k) v += table[i][k] * weigh(hs[k]); second = std::max(second, v); } s.margin = 1 - second / std::max(best, 1e-30); } s.on = true; envelope(s);
    }
    // energy: was der Saite zugeschrieben wird. own: davon in Obertoenen, die keine andere Saite hat. excess: wie weit gemeinsame Obertoene ueber dem liegen, was tiefere Saiten erwarten lassen
    void strength(One& s)
    {
        s.energy = s.own = 0; double seen = 0, due = 1e-30;
        for (int h = 1; h <= 6 && s.want * h < Top; ++h)
        {
            const double f = s.part(h), res = rate / len; const auto near = others(s, f - 12, f + 12); double tot, a, all; const double g = gain(f, near.data(), (int) near.size(), tot, &a); gain(f, nullptr, 0, tot, &all); if (h <= 3) s.energy += a * a;
            double room = 0; bool higher = false; for (auto& p : near) if (std::abs(p.hz - f) < 1.3 * res) { if (p.room > 1e8) higher = true; else room += p.room; }
            if (room == 0 && ! higher) { if (g > 0.6 * tot) s.own += a * a; } else if (! higher) { seen += all * all; due += room; }
        }
        s.excess = seen / due;
    }
};

// Hoert dem Stimmgeraet zu, findet den letzten Anschlag und haelt das Ergebnis, bis wieder angeschlagen wird. Aufruf aus der Oberflaeche, etwa 30-mal je Sekunde.
struct StringTuner
{
    std::vector<int> tuning { 40, 45, 50, 55, 59, 64 }; std::vector<StringReading> shown; bool strummed = false; int changes = 0;      // strummed: der letzte Anschlag traf mehrere Saiten. changes: zaehlt neue Ergebnisse
    static constexpr float Fine = 3;                                // bis hierher gilt eine Saite als gestimmt (Cent), wie beim einzelnen Ton
    void reset() { shown.clear(); last.clear(); strummed = false; onset = -1; ticks = 0; ++changes; }
    void use(const std::vector<int>& t) { if (t != tuning) { tuning = t; reset(); } }
    bool tick(const Tuner& t) { return ++ticks % 5 == 0 && look(t); }
    bool look(const Tuner& t)
    {
        const long long now = t.total.load(std::memory_order_acquire); const int D = std::max(1, (int) std::lround(t.sr / Strings::Rate)), taps = 16 * D + 1, room = Tuner::Size - 2048 - taps; const double sr = t.sr / D; const int n = std::min(int(1.75 * sr), room / D);
        if (tuning.empty() || tuning.size() > (size_t) Strings::Max) return false;
        if (taps != (int) low.size()) { low.resize((size_t) taps); double sum = 0; for (int i = 0; i < taps; ++i) { const double u = i - (taps - 1) * 0.5, x = 2 * M_PI * 0.42 / D * u; low[(size_t) i] = float((std::abs(x) < 1e-9 ? 1 : std::sin(x) / x) * (0.5 + 0.5 * std::cos(2 * M_PI * u / (taps + 1)))); sum += low[(size_t) i]; } for (auto& v : low) v /= float(sum); }
        const int need = (n - 1) * D + taps; raw.resize((size_t) need); int p = (t.w.load(std::memory_order_acquire) - need + Tuner::Size * 2) & (Tuner::Size - 1); for (auto& v : raw) { v = t.ring[(size_t) p].load(std::memory_order_relaxed); p = (p + 1) & (Tuner::Size - 1); }
        x.resize((size_t) n); for (int i = 0; i < n; ++i) { float s = 0; const float* q = raw.data() + i * D; for (int k = 0; k < taps; ++k) s += q[k] * low[(size_t) k]; x[(size_t) i] = s; }
        // Anschlag: der Pegel springt innerhalb von 60 ms auf mehr als das Doppelte
        const int F = int(sr / 100), frames = n / F; env.resize((size_t) frames); for (int f = 0; f < frames; ++f) { float e = 0; for (int i = 0; i < F; ++i) e += x[(size_t) (n - (frames - f) * F + i)] * x[(size_t) (n - (frames - f) * F + i)]; env[(size_t) f] = std::sqrt(e / float(F)); }
        for (int f = frames - 1; f >= 6; --f) if (env[(size_t) f] > 0.0015f && env[(size_t) f] > 2.2f * std::max({ env[(size_t) f - 3], env[(size_t) f - 4], env[(size_t) f - 5], env[(size_t) f - 6] })) { const long long at = now - (long long) (frames - f) * F * D; if (onset < 0 || at > onset + (long long) (0.03 * t.sr)) { if (onset < 0 || at > onset + (long long) (0.12 * t.sr)) { last.clear(); judged = false; } onset = at; } break; }
        if (onset < 0) return false;
        const double age = double(now - onset) / t.sr; if (age > 12) { if (! strummed) return false; reset(); return true; }
        const int len = std::min(n, int(std::min(age - 0.09, 1.2) * sr)); if (len < int(0.45 * sr) || age > 7) return false; float e = 0; for (int i = n - len; i < n; ++i) e += x[(size_t) i] * x[(size_t) i]; if (std::sqrt(e / float(len)) < 0.0008f) return false; { float q = 0; const int m = int(sr / 10); for (int i = n - m; i < n; ++i) q += x[(size_t) i] * x[(size_t) i]; if (q / float(m) < 0.04f * e / float(len)) return false; }      // abgedaempft: halb leere Fenster messen falsch
        const auto r = strings.analyse(x.data() + (n - len), len, sr, tuning); int own = 0, all = 0; for (auto& q : r) { own += q.own; all += q.heard; }
        if (! judged) { const bool many = all >= 3 && own >= std::min(3, (int) tuning.size() - 1); judged = true; if (many != strummed || many) { strummed = many; shown.assign(r.size(), {}); ++changes; } }
        if (! strummed) return true;
        // Eine Saite erscheint erst, wenn zwei Messungen zusammenpassen. Verklingt sie, bleibt ihr letzter Wert stehen.
        if (last.size() == r.size()) for (size_t i = 0; i < r.size(); ++i) if (r[i].heard && last[i].heard && std::abs(r[i].cents - last[i].cents) < 6) { const bool held = shown[i].heard && std::abs(shown[i].cents - r[i].cents) < 8; const float c = held ? shown[i].cents + (r[i].cents - shown[i].cents) * 0.5f : r[i].cents; shown[i] = r[i]; shown[i].cents = c; }
        last = r; ++changes; return true;
    }
private:
    Strings strings; std::vector<StringReading> last; std::vector<float> raw, low, x, env; long long onset = -1; int ticks = 0; bool judged = false;
};
} // namespace gk
