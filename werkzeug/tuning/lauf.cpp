// lauf in aus halbtoene alle grenze [rate] [stand.txt]: das virtuelle Tuning auf eine Spur anwenden, mit Rechenzeit je 64 Samples
#include "../../glutkern/Source/TiefsaiteNetz.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
std::vector<float> rd(const char* f) { FILE* h = fopen(f, "rb"); fseek(h, 0, SEEK_END); std::vector<float> v(ftell(h) / 4); rewind(h); fread(v.data(), 4, v.size(), h); fclose(h); return v; }
int main(int c, char** a)
{
    auto x = rd(a[1]), nw = getenv("NETZ") ? rd(getenv("NETZ")) : gk::lowStringWeights(); const float s = atof(a[3]), all = atof(a[4]); const double sr = c > 6 ? atof(a[6]) : 44100; static gk::LowString t; t.prepare(sr, nw.data()); t.limit = atoi(a[5]); if (getenv("OHNE")) t.chords = false; gk::Transposer glob; glob.prepare(sr); const bool part = getenv("TEIL"); FILE* log = c > 7 ? fopen(a[7], "w") : nullptr; double worst = 0, tot = 0; std::vector<double> all_;
    for (size_t i = 0; i < x.size(); i += 64)
    {
        const auto t0 = std::chrono::steady_clock::now(); const size_t e = std::min(x.size(), i + 64); for (size_t k = i; k < e; ++k) { float low = 0; const float r = t.tick(x[k], part ? 0 : s + all, low); x[k] = part ? low : (all != 0 ? glob.tick(r, all) : r) + low; } const double d = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); all_.push_back(d); tot += d;
        if (log) { fprintf(log, "%.4f %d %d %.2f %.2f", (i + 64) / sr, t.lowNote, t.others, t.g, t.m); fprintf(log, " V%.2f", t.shift.d / sr * 1000); for (int k = 0; k < t.madeN; ++k) fprintf(log, " %.2f", t.made[k]); fprintf(log, "\n"); }
    }
    std::sort(all_.begin(), all_.end()); const double b = 64 / sr; fprintf(stderr, "Last mittel %.2f %%, 99.9%% der Bloecke %.1f %%, hoechstens %.1f %%\n", 100 * tot / all_.size() / b, 100 * all_[size_t(all_.size() * .999)] / b, 100 * all_.back() / b); if (log) fclose(log);
    FILE* h = fopen(a[2], "wb"); fwrite(x.data(), 4, x.size(), h); fclose(h);
}
