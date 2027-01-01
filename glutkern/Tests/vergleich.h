// Vergleich zweier Aufnahmen mit echter Gitarre: Terzbaender, Lautstaerkeverlauf und Schaerfe
#pragma once
#include <juce_dsp/juce_dsp.h>
namespace vergleich
{
struct R { double band[23] {}, sharp = 0; std::vector<double> lv; };
inline R an(const std::vector<float>& m)
{
    R r; const int W = 12000; for (int i = 0; i + W <= (int) m.size(); i += W) { double e = 0; for (int k = i; k < i + W; ++k) e += double(m[(size_t) k]) * m[(size_t) k]; r.lv.push_back(10 * std::log10(e / W + 1e-14)); }
    static thread_local juce::dsp::FFT f(13); static thread_local std::vector<float> z(16384); std::vector<double> p(4097); for (int i = 0; i + 8192 < (int) m.size(); i += 4096) { std::fill(z.begin(), z.end(), 0.0f); for (int k = 0; k < 8192; ++k) z[(size_t) k] = m[size_t(i + k)] * (0.5f - 0.5f * std::cos(6.2831853f * float(k) / 8192)); f.performFrequencyOnlyForwardTransform(z.data()); for (int k = 0; k <= 4096; ++k) p[(size_t) k] += double(z[(size_t) k]) * z[(size_t) k]; }
    double all = 1e-20, hi = 1e-20; for (int b = 0; b < 23; ++b) { const double c = 62.5 * std::pow(2.0, b / 3.0), lo = c / std::pow(2.0, 1 / 6.0), up = c * std::pow(2.0, 1 / 6.0); double e = 1e-20; for (int k = 1; k <= 4096; ++k) { const double h = k * 48000.0 / 8192; if (h >= lo && h < up) e += p[(size_t) k]; } r.band[b] = 10 * std::log10(e); all += e; if (c > 2400 && c < 8200) hi += e; } r.sharp = 10 * std::log10(hi / all); return r;
}
inline double dyn(const R& a, const R& b)
{
    double top = -200; for (auto x : a.lv) top = std::max(top, x); double w = 1e-9, o = 0, e = 0; const size_t n = std::min(a.lv.size(), b.lv.size()); for (size_t i = 0; i < n; ++i) if (a.lv[i] > top - 42) { o += b.lv[i] - a.lv[i]; ++w; } o /= w; for (size_t i = 0; i < n; ++i) if (a.lv[i] > top - 42) e += std::abs(b.lv[i] - a.lv[i] - o); return e / w;
}
inline double col(const R& a, const R& b)
{
    double top = -200; for (auto x : a.band) top = std::max(top, x); double w = 1e-9, o = 0, e = 0; const auto wt = [&](int i) { return a.band[i] < top - 55 ? 0.0 : i == 0 ? 0.3 : i == 1 ? 0.6 : i == 20 ? 0.8 : i == 21 ? 0.6 : i == 22 ? 0.3 : 1.0; }; for (int i = 0; i < 23; ++i) { o += wt(i) * (b.band[i] - a.band[i]); w += wt(i); } o /= w; for (int i = 0; i < 23; ++i) e += wt(i) * std::abs(b.band[i] - a.band[i] - o); return e / w;
}
inline double sharper(const R& a, const R& b) { return b.sharp - a.sharp; }
}
