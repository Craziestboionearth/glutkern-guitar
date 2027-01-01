// Prototyp: Teiltonbank der tiefen Saite (gemeinsames LMS), Nachholen aus dem Ringspeicher
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstring>
struct Bank
{
    static constexpr int K = 32; double sr = 44100; float zr[K], zi[K], wr[K], wi[K], cr[K], ci[K], pr[K], pi[K], mu[K]; float off[K]; int n = 0; double f0 = 0; float B = 1.2e-4f; int cnt = 0; float tau = 0.012f, gain = 0.25f; float e2 = 0, x2 = 0;
    void prepare(double s) { sr = s; clear(); std::fill(off, off + K, 0.0f); }
    void clear() { for (int k = 0; k < K; ++k) zr[k] = 1, zi[k] = cr[k] = ci[k] = pr[k] = pi[k] = 0; }
    double hz(int k) const { const double q = k + 1; return q * f0 * std::sqrt(1 + B * q * q) + off[k]; }
    void rates() { n = 0; for (int k = 0; k < K; ++k) { const double f = hz(k); if (f > std::min(3400.0, sr * 0.42)) break; const double w = 2 * M_PI * f / sr; wr[k] = float(std::cos(w)); wi[k] = float(std::sin(w)); ++n; } for (int k = n; k < K; ++k) cr[k] = ci[k] = 0; }
    void speed(float t) { tau = t; for (int k = 0; k < K; ++k) mu[k] = float(2 / (tau * sr)); }
    void start(double f) { f0 = f; std::fill(off, off + K, 0.0f); rates(); }
    float tick(float x)
    {
        float p = 0; for (int k = 0; k < K; ++k) p += cr[k] * zr[k] - ci[k] * zi[k]; const float e = x - p;
        for (int k = 0; k < K; ++k) { const float g = mu[k] * e; cr[k] += g * zr[k]; ci[k] -= g * zi[k]; const float a = zr[k] * wr[k] - zi[k] * wi[k]; zi[k] = zr[k] * wi[k] + zi[k] * wr[k]; zr[k] = a; }
        return p;
    }
    void follow(int N)      // alle N Samples: Frequenzen nachfuehren
    {
        double num = 0, den = 1e-20; double d[K]; const double c = sr / (2 * M_PI * N); for (int k = 0; k < n; ++k)
        {
            const double re = cr[k] * pr[k] + ci[k] * pi[k], im = ci[k] * pr[k] - cr[k] * pi[k], m = std::hypot(re, im); d[k] = m > 1e-14 ? std::atan2(im, re) * c : 0; const double q = k + 1, w = k < 12 ? m : 0; num += w * q * d[k]; den += w * q * q; pr[k] = cr[k]; pi[k] = ci[k];
            const float nn = 1.5f - 0.5f * (zr[k] * zr[k] + zi[k] * zi[k]); zr[k] *= nn; zi[k] *= nn;
        }
        const double df = std::clamp(num / den, -3.0, 3.0); f0 += gain * df; for (int k = 0; k < n; ++k) { const float lim = 0.02f * (k + 1) * (k + 1) * 0.1f + 1.0f; off[k] = std::clamp(off[k] + 0.04f * float(std::clamp(d[k] - (k + 1) * df, -6.0, 6.0)), -lim, lim); } rates();
    }
};
