// Obergrenze mehrstimmig: alle klingenden Saiten bekannt, gemeinsame Teiltonbank. orakel2 in f0(6 Kanaele) aus tau wissen_ms folgen
#include "bank.h"
#include <cstdio>
#include <cstdlib>
std::vector<float> rd(const char* f) { FILE* h = fopen(f, "rb"); fseek(h, 0, SEEK_END); std::vector<float> v(ftell(h) / 4); rewind(h); fread(v.data(), 4, v.size(), h); fclose(h); return v; }
int main(int c, char** a)
{
    auto x = rd(a[1]), f = rd(a[2]); const size_t N = x.size(); const float tau = atof(a[4]) * .001f; const int late = int(atof(a[5]) * 44.1); const int fol = atoi(a[6]), ZIEL = atoi(a[7]); static Bank b[6]; float cur[6] {}; bool on[6] {}; const float BB[] { 1.3e-4f, 9e-5f, 6e-5f, 1.4e-4f, 7e-5f, 4e-5f };
    for (auto& q : b) q.prepare(44100), q.speed(tau); std::vector<float> o(N, 0);
    const auto step = [&](float xx) { float p[6] {}, sum = 0; for (int s = 0; s < 6; ++s) if (on[s]) { float q = 0; for (int k = 0; k < Bank::K; ++k) q += b[s].cr[k] * b[s].zr[k] - b[s].ci[k] * b[s].zi[k]; p[s] = q; sum += q; } const float e = xx - sum; for (int s = 0; s < 6; ++s) if (on[s]) { auto& B = b[s]; for (int k = 0; k < Bank::K; ++k) { const float g = B.mu[k] * e; B.cr[k] += g * B.zr[k]; B.ci[k] -= g * B.zi[k]; const float r = B.zr[k] * B.wr[k] - B.zi[k] * B.wi[k]; B.zi[k] = B.zr[k] * B.wi[k] + B.zi[k] * B.wr[k]; B.zr[k] = r; } } return p[ZIEL]; };
    for (size_t i = 0; i < N; ++i)
    {
        bool neu = false; for (int s = 0; s < 6; ++s) { const float w = (int) i >= late ? f[s * N + i - late] : 0; if (w > 0 && (! on[s] || std::abs(12 * std::log2(w / cur[s])) > 0.3)) { b[s].B = BB[s] * std::pow(w / (440 * std::exp2(((const int[]) { 40, 45, 50, 55, 59, 64 }[s] - 69) / 12.)), 2); b[s].start(w); b[s].clear(); on[s] = true; neu = true; cur[s] = w; } else if (w > 0) cur[s] = w; else on[s] = false; }
        if (neu && late) { const int back = std::min<int>(late + 60, i); for (auto& q : b) q.speed(tau * .5f); for (int rep = 0; rep < 1; ++rep) for (int j = back; j > 0; --j) step(x[i - j]); for (auto& q : b) q.speed(tau); }
        o[i] = step(x[i]); if (! on[ZIEL]) o[i] = 0; if (fol && i % 64 == 0) for (int s = 0; s < 6; ++s) if (on[s]) b[s].follow(64);
    }
    FILE* h = fopen(a[3], "wb"); fwrite(o.data(), 4, o.size(), h); fclose(h);
}
