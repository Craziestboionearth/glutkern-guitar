// Transponieren in Echtzeit, auch mehrstimmig. Kein JUCE, damit es sich allein messen laesst.
// Ein Lesekopf laeuft schneller oder langsamer als die Aufnahme und springt an die aehnlichste Stelle zurueck, sobald
// sich eine sehr gute anbietet, spaetestens nach 30 ms. Anschlaege werden erkannt und sofort durchgereicht.
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
namespace gk
{
struct Transposer
{
    // Alle Zeiten in Sekunden, an Akkorden, Powerchords, Palm Mutes, Laeufen und Leads mit bekanntem Sollergebnis abgestimmt
    static constexpr double Fade = 0.005, Win = 0.012, Reach = 0.030, MinHop = 0.0055, EarlyDown = 0.015, EarlyUp = 0.002, HitLand = 0.004, HitFade = 0.003, HitUp = 0.002; static constexpr float Good = 0.985f;
    static constexpr int Taps = 24, Phases = 256;
    double sr = 48000; std::vector<float> ring, low; int mask = 0, w = 0, lmask = 0, lw = 0, dec = 4, dc = 0; std::vector<float> sinc; float cut = 1, coarse = 0.004f, a1 = 0, a2 = 0;
    double d = 200, d2 = 0; int left = 0, len = 1; float rho = 1; float mix = 0; bool active = false; float fast = 0, slow = 0, hpz = 0; int since = 1 << 28, tick0 = 0; double lo = 100;
    void prepare(double s) { sr = s; int n = 1; while (n < sr * 0.13) n <<= 1; mask = n - 1; ring.assign((size_t) n, 0); dec = std::max(1, int(std::lround(sr / 12000))); int m = 1; while (m < sr * 0.13 / dec) m <<= 1; lmask = m - 1; low.assign((size_t) m, 0); lo = sr * 0.001; table(1); reset(); }
    void reset() { std::fill(ring.begin(), ring.end(), 0.0f); std::fill(low.begin(), low.end(), 0.0f); w = lw = dc = 0; d = lo + Taps; left = 0; fast = slow = hpz = a1 = a2 = 0; since = 1 << 28; mix = 0; active = false; }
    void table(double c) { cut = float(c); sinc.resize(size_t((Phases + 1) * Taps)); for (int p = 0; p <= Phases; ++p) { double sum = 0; for (int t = 0; t < Taps; ++t) { const double x = t - (Taps / 2 - 1) - double(p) / Phases, y = 3.141592653589793 * x * c, z = x / (Taps / 2), wn = std::abs(z) >= 1 ? 0 : 0.42 + 0.5 * std::cos(3.141592653589793 * z) + 0.08 * std::cos(6.283185307179586 * z), v = (std::abs(y) < 1e-9 ? 1 : std::sin(y) / y) * wn; sinc[size_t(p * Taps + t)] = float(v); sum += v; } for (int t = 0; t < Taps; ++t) sinc[size_t(p * Taps + t)] /= float(sum); } }
    float read(double del) const { const double q = double(w) - 1 - del, fl = std::floor(q); const int i = int(fl); const float f = float(q - fl) * Phases; const int p = int(f); const float g = f - float(p); const float* s0 = &sinc[size_t(p * Taps)]; const float* s1 = s0 + Taps; float y = 0; for (int t = 0; t < Taps; ++t) y += ring[size_t((i + t - (Taps / 2 - 1)) & mask)] * (s0[t] + g * (s1[t] - s0[t])); return y; }
    float raw(int del) const { return ring[size_t((w - 1 - del) & mask)]; }
    float rawLow(int del) const { return low[size_t((lw - 1 - del) & lmask)]; }
    // beste Stelle im Bereich from..to; Rueckgabe: Aehnlichkeit 0..1
    float search(double from, double to)
    {
        const int L0 = std::max(1, int(from / dec)), L1 = std::max(L0 + 1, int(to / dec)), W = int(sr * Win / dec), at = int(d / dec), a0 = -std::min(std::max(0, std::min(at, L0) - 1), W / 2); float ref[1024], ex = 1e-12f, best = -9; int bl = L0; for (int k = 0; k < W; ++k) { ref[k] = rawLow(at + a0 + k); ex += ref[k] * ref[k]; }
        static thread_local std::vector<float> buf; buf.resize(size_t(L1 - L0 + 1 + W)); for (size_t k = 0; k < buf.size(); ++k) buf[k] = rawLow(L0 + a0 + int(k)); float e = 1e-12f; for (int k = 0; k < W; ++k) e += buf[(size_t) k] * buf[(size_t) k];
        for (int L = 0; L <= L1 - L0; ++L) { float x = 0; const float* b = buf.data() + L; for (int k = 0; k < W; ++k) x += b[k] * ref[k]; const float s = x / std::sqrt(std::max(1e-12f, e) * ex) - 0.02f * float(L) / float(L1 - L0 + 1); if (s > best) { best = s; bl = L0 + L; } e += b[W] * b[W] - b[0] * b[0]; }
        const int D = int(d), T = bl * dec, WW = int(sr * Win), s0 = -std::min(std::max(0, std::min(D, T) - dec - 2), WW / 2); float cc[33]; const int h = dec + 1; float r2 = -2; int bk = 0; const auto corr = [&](int k) { float x = 0, ee = 1e-12f, xx = 1e-12f; for (int i = 0; i < WW; i += 2) { const float u = raw(D + s0 + i), v = raw(T + k + s0 + i); x += u * v; ee += v * v; xx += u * u; } return x / std::sqrt(ee * xx); };
        for (int k = -h; k <= h; ++k) { cc[k + h] = corr(k); if (cc[k + h] > r2) { r2 = cc[k + h]; bk = k; } } double fr = 0; if (bk > -h && bk < h) { const float y0 = cc[bk + h - 1], y1 = cc[bk + h], y2 = cc[bk + h + 1], q = y0 - 2 * y1 + y2; if (q < -1e-9f) fr = std::clamp(0.5 * (y0 - y2) / q, -0.5, 0.5); }
        d2 = T + bk + fr + (d - D); return std::clamp(r2, 0.0f, 1.0f);
    }
    void go(int f, float r) { rho = r; left = len = std::max(8, f); }
    float tick(float x, float semis)
    {
        const bool want = std::abs(semis) > 0.004f; if (! want && mix <= 0) { active = false; return x; } if (! active) { reset(); active = true; }
        ring[(size_t) w] = x; w = (w + 1) & mask; a1 += 0.45f * (x - a1); a2 += 0.45f * (a1 - a2); if (++dc >= dec) { dc = 0; low[(size_t) lw] = a2; lw = (lw + 1) & lmask; }
        hpz += 0.12f * (x - hpz); const float e = (x - hpz) * (x - hpz); fast += (e - fast) * float(1 / (sr * 0.0007)); slow += (fast - slow) * float(1 / (sr * (fast > slow ? 0.012 : 0.05))); if (since < (1 << 28)) ++since; const bool hit = fast > 1e-8f && fast > 6 * slow && since > sr * 0.045; if (hit) since = 0;
        const double r = std::exp2(double(semis) / 12), v = 1 - r, c = std::min(1.0, 0.92 / std::max(1.0, r)); if (std::abs(c - cut) > coarse) table(c); d += v; if (left > 0) d2 += v; const double floor = lo + Taps / 2 + 2; float y;
        if (left > 0) { const float q = 1 - float(left) / float(len), a = q * q * (3 - 2 * q), g = 1 - a; y = (g * read(std::max(floor - lo, d)) + a * read(std::max(floor - lo, d2))) / std::sqrt(a * a + g * g + 2 * a * g * rho); if (--left == 0) d = d2; }
        else
        {
            y = read(std::max(floor - lo, d)); const int f = int(sr * Fade); const double need = floor + f * std::max(0.0, r - 1), mn = sr * MinHop;
            if (hit && v > 0 && d > floor + sr * HitLand) { const float q = search(floor, floor + sr * HitLand); go(int(sr * HitFade), q); }
            else if (hit && v < 0 && d > floor + sr * (std::max(HitUp, 0.025 * (r - 1)) + 0.0025)) { const double t = floor + sr * std::max(HitUp, 0.025 * (r - 1)); const float q = search(t, t + sr * 0.002); go(int(sr * HitFade), q); }
            else if (v < 0)
            {
                const double mx = sr * Reach; if (d < need) { double hi = mx; if (since < sr * 0.06) hi = std::clamp(double(since) - d, mn * 1.6, mx); const float q = search(d + mn, d + hi); go(f, q); }
                else if (d < need + sr * EarlyUp && ++tick0 % 64 == 0) { double hi = mx; if (since < sr * 0.06) hi = std::clamp(double(since) - d, mn * 1.6, mx); const float q = search(d + mn, d + hi); if (q > Good) go(f, q); }
            }
            else if (v > 0)
            {
                const double mx = sr * Reach; if (d > floor + mx) { const float q = search(floor, d - mn); go(f, q); }
                else if (d > floor + mx - sr * EarlyDown && ++tick0 % 64 == 0) { const float q = search(floor, d - mn); if (q > Good) go(f, q); }
            }
        }
        mix = std::clamp(mix + (want ? 1.0f : -1.0f) / float(sr * 0.01), 0.0f, 1.0f); return x + (y - x) * mix;
    }
};
}
