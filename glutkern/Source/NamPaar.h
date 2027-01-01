// Ein oder zwei NAM-Modelle in einem Baustein. Mit zweitem Modell laesst sich stufenlos von A nach B blenden.
// Beim Laden (nie im Audio-Thread) werden beide mit einem Gitarrensignal verglichen: Versatz, Polaritaet, Pegel und Aehnlichkeit.
#pragma once
namespace gk
{
// Ein Modell samt Schutz gegen Pegelloecher.
struct NamSide
{
    std::unique_ptr<Amp> amp; Biquad dc; int latency = 0, delay = 0;
    // Manche Aufnahmen brechen unterhalb eines Pegels ein (der Amp wurde dort nie sauber gelernt) und schneiden Noten ab. Dort wird das Signal in den
    // gelernten Bereich gehoben und hinterher exakt wieder abgesenkt: leise Toene bleiben leise, aber gleichmaessig wie bei einem echten Amp.
    float ref = 0, env = 0, lift = 1; std::vector<float> kb, wait; int lag = 0;
    static float weakPoint(Amp& a, double sr, int max)
    {
        // Vier Tonhoehen, Pegel von -44 bis -84 dB. Ein echter Amp verstaerkt Leises nie weniger als Lautes; faellt die Verstaerkung deutlich ab, liegt der Knick beim Maximum.
        const int part = std::max(2, int(sr * 0.045) / max); std::vector<float> z((size_t) max); float drop = 0, at = 0; const double fs[] { 98, 196, 330, 660 };
        for (double f : fs) { double ph = 0, best = -999, last = 0; float bestAt = -60; for (float lv = -44; lv >= -84; lv -= 4) { const float A = db(lv); double e = 0, x = 0; for (int b = 0; b < part * 2; ++b) { for (auto& s : z) { s = A * float(std::sin(ph)); ph = std::fmod(ph + 6.283185307179586 * f / sr, 6.283185307179586); if (b >= part) x += double(s) * s; } a.process(z.data(), max); if (b >= part) for (float s : z) e += double(s) * s; } last = 10 * std::log10((e + 1e-20) / x); if (last > best) { best = last; bestAt = lv; } } drop += float(best - last) / 4; at += bestAt / 4; }
        return drop > 4 ? db(at + 2) : 0.0f;
    }
    static juce::String keyOf(const juce::File& f, bool eco) { return f.getFullPathName() + "|" + juce::String(f.getSize()) + "|" + juce::String(f.getLastModificationTime().toMilliseconds()) + (eco ? "|e" : "|v"); }
    void clear() { amp.reset(); latency = delay = 0; ref = 0; wait.clear(); }
    void load(const juce::File& f, double sr, int max, bool eco)      // wirft, wenn die Datei nichts taugt
    {
        static std::mutex mx; static std::map<juce::String, float> known; const auto key = keyOf(f, eco); bool have = false; { std::lock_guard<std::mutex> q(mx); if (const auto it = known.find(key); it != known.end()) { ref = it->second; have = true; } }
        if (! have) { auto probe = Amp::load(f, sr, max, eco); ref = weakPoint(*probe, sr, max); std::lock_guard<std::mutex> q(mx); known[key] = ref; }
        amp = Amp::load(f, sr, max, eco); latency = amp->latency(); lag = latency + 4; kb.assign(size_t(max + lag), 1.0f);
    }
    void setDelay(int d) { delay = d; wait.assign((size_t) std::max(0, d), 0.0f); at = 0; }
    void reset() { dc.reset(); env = 0; lift = 1; std::fill(kb.begin(), kb.end(), 1.0f); std::fill(wait.begin(), wait.end(), 0.0f); at = 0; }
    void run(float* l, int n, double sr)
    {
        if (ref > 0)
        {
            const float dec = std::exp(-1.0f / float(sr * 0.12)), dn = 1 - std::exp(-1.0f / float(sr * 0.0002)), up = 1 - std::exp(-1.0f / float(sr * 0.05));
            for (int i = 0; i < n; ++i) { env = std::max(std::abs(l[i]), env * dec); const float want = juce::jlimit(1.0f, 100.0f, ref / (env + 1e-9f)); lift += (want - lift) * (want < lift ? dn : up); l[i] *= lift; kb[size_t(lag + i)] = lift; }
            amp->process(l, n); for (int i = 0; i < n; ++i) l[i] /= kb[(size_t) i]; std::copy(kb.begin() + n, kb.begin() + n + lag, kb.begin()); dc.run(l, n);
        }
        else { amp->process(l, n); dc.run(l, n); }
        if (delay > 0) for (int i = 0; i < n; ++i) { std::swap(l[i], wait[(size_t) at]); if (++at >= delay) at = 0; }
    }
private:
    int at = 0;
};

// Was beim Vergleich zweier Modelle herauskommt. Fuenf Stellungen des Gain-Reglers, weil sich Pegel und Aehnlichkeit mit der Zerre aendern.
struct NamMatch
{
    static inline double clear = 0.05;      // um so viel (0 bis 1) muss die Aehnlichkeit steigen, damit verschoben wird
    static constexpr int G = 5; int shift = 0; float sign = 1, level[G] { 1, 1, 1, 1, 1 }, rho[G] { 1, 1, 1, 1, 1 };      // shift: so viele Samples kommt B spaeter als A
    static float at(const float* t, float gainDb) { const float x = juce::jlimit(0.0f, float(G - 1) - 1e-3f, (gainDb + 20) / 10); const int i = int(x); return t[i] + (t[i + 1] - t[i]) * (x - float(i)); }

    static float testTone(double t, juce::Random& rn, Biquad& pink)      // Akkorde und Einzelnoten mit Anschlag, dazu etwas Rauschen fuer die Hoehen
    {
        static const double notes[6][3] { { 82.4, 123.5, 164.8 }, { 110, 164.8, 220 }, { 196, 0, 0 }, { 329.6, 0, 0 }, { 98, 146.8, 196 }, { 493.9, 0, 0 } }; const double k = std::fmod(t, 0.2); const auto& f = notes[int(t / 0.2) % 6]; double x = 0;
        for (double q : f) if (q > 0) for (int h = 1; h < 12; ++h) x += std::sin(6.283185307 * q * h * t) * std::exp(-k * (2.0 + h)) / h; return float((x * 0.12 + 0.35 * pink.tick(rn.nextFloat() * 2 - 1) * std::exp(-k * 12)) * std::min(1.0, k * 400));
    }
    static NamMatch measure(NamSide& a, NamSide& b, double sr, int max)
    {
        const int order = sr > 60000 ? 13 : 12, N = 1 << order, reach = int(sr * 0.008) + std::abs(a.latency - b.latency), H = N / 2 + 1; juce::dsp::FFT fft(order); std::vector<float> win((size_t) N), fa((size_t) N * 2), fb((size_t) N * 2), xa, xb; std::vector<double> saa((size_t) H), sbb((size_t) H); std::vector<std::complex<double>> sab((size_t) H), all((size_t) H);
        struct Gain { std::vector<std::complex<double>> ab; double aa = 0, bb = 0; } g[G]; for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos(6.2831853f * float(i) / float(N)); NamMatch m; const int skip = int(sr * 0.15), len = int(sr * 1.2) / max * max;
        for (int k = 0; k < G; ++k)
        {
            juce::Random rn(5); Biquad pink; pink.set(Biquad::HighCut, sr, 1800, 0.5); xa.assign((size_t) len, 0); for (int i = 0; i < len; ++i) xa[(size_t) i] = testTone(i / sr, rn, pink) * db(float(k * 10 - 20)); xb = xa; for (int i = 0; i + max <= len; i += max) { a.run(xa.data() + i, max, sr); b.run(xb.data() + i, max, sr); }
            for (auto* x : { &xa, &xb }) { Biquad sh, hp; sh.set(Biquad::HighShelf, sr, 1500, 0.707, 4); hp.set(Biquad::LowCut, sr, 38, 0.5); for (auto& s : *x) s = hp.tick(sh.tick(s)); }      // Gewichtung wie beim Lautheitsabgleich
            std::fill(saa.begin(), saa.end(), 0.0); std::fill(sbb.begin(), sbb.end(), 0.0); std::fill(sab.begin(), sab.end(), 0.0);
            for (int o = skip; o + N <= len; o += N / 2)
            {
                std::fill(fa.begin(), fa.end(), 0.0f); std::fill(fb.begin(), fb.end(), 0.0f); for (int i = 0; i < N; ++i) { fa[(size_t) i] = xa[size_t(o + i)] * win[(size_t) i]; fb[(size_t) i] = xb[size_t(o + i)] * win[(size_t) i]; } fft.performRealOnlyForwardTransform(fa.data(), true); fft.performRealOnlyForwardTransform(fb.data(), true);
                for (int f = 0; f < H; ++f) { const std::complex<double> A(fa[(size_t) f * 2], fa[(size_t) f * 2 + 1]), B(fb[(size_t) f * 2], fb[(size_t) f * 2 + 1]); saa[(size_t) f] += std::norm(A); sbb[(size_t) f] += std::norm(B); sab[(size_t) f] += std::conj(A) * B; }
            }
            // Je Frequenz auf Aehnlichkeit normiert und wie im Gehoer nach Oktaven gewichtet: so entscheidet nicht allein das lauteste Band ueber den Versatz.
            g[k].ab = sab; for (int f = 1; f < H; ++f) { g[k].aa += saa[(size_t) f]; g[k].bb += sbb[(size_t) f]; const double hz = f * sr / N; if (hz > 70 && hz < 7000) all[(size_t) f] += sab[(size_t) f] / std::sqrt(saa[(size_t) f] * sbb[(size_t) f] + 1e-30) / hz; }
        }
        const auto score = [&](const std::vector<std::complex<double>>& s, int d) { double y = 0; const auto step = std::polar(1.0, 6.283185307179586 * d / N); std::complex<double> w = 1; for (int f = 0; f < H; ++f) { y += (s[(size_t) f] * w).real(); w *= step; } return y; };      // d: B um d Samples frueher
        double best = 0; for (int d = -reach; d <= reach; ++d) { const double y = score(all, d); if (std::abs(y) > std::abs(best)) { best = y; m.shift = d; } } m.sign = best < 0 ? -1.0f : 1.0f;
        // Sehr verschiedene Amps passen nirgends richtig: dann nur den bekannten Versatz der Wandlung ausgleichen, statt nach einem Zufallstreffer zu verschieben oder umzupolen.
        const int plain = b.latency - a.latency; double most = 0; for (int f = 1; f < H; ++f) { const double hz = f * sr / N; if (hz > 70 && hz < 7000) most += G / hz; } if (score(all, plain) > 0 && std::abs(best) - score(all, plain) < clear * most) { m.shift = plain; m.sign = 1; }
        for (int k = 0; k < G; ++k) { m.level[k] = float(juce::jlimit(0.03, 30.0, std::sqrt((g[k].aa + 1e-20) / (g[k].bb + 1e-20)))); m.rho[k] = float(juce::jlimit(0.0, 1.0, m.sign * score(g[k].ab, m.shift) / std::sqrt(g[k].aa * g[k].bb + 1e-30))); } return m;
    }
};

// Blende zwischen A und B. Steht sie ganz auf einer Seite, ruht das andere Modell; es laeuft an, bevor es wieder zu hoeren ist.
struct NamFade
{
    NamMatch match; float pos = 0; int warm = 0, idle = 0, fresh = 0; bool on[2] { true, true }, first = true; std::vector<float> buf; Glide lv, rh;
    void prepare(int max) { buf.assign((size_t) max, 0.0f); reset(); }
    void reset() { first = true; lv = {}; rh = {}; }
    static void gains(float x, float rho, float& a, float& b) { const float k = 1 / std::sqrt((1 - x) * (1 - x) + x * x + 2 * x * (1 - x) * rho); a = (1 - x) * k; b = x * k; }      // gleiche Leistung, egal wie aehnlich sich beide sind
    void process(NamSide& a, NamSide& b, float* l, int n, double sr, float want, float gainDb)
    {
        NamSide* s[] { &a, &b }; if (first) { pos = want; on[0] = want < 1; on[1] = want > 0; warm = idle = 0; first = false; }
        for (int k = 0; k < 2; ++k) { const float mine = k ? 1 - want : want, here = k ? 1 - pos : pos; if (! on[k] && (mine < 1 || here < 1)) { on[k] = true; s[k]->reset(); warm = fresh = int(sr * 0.03); } }
        if (pos == want && (pos == 0 || pos == 1)) { idle += n; if (idle > sr * 0.25) on[pos == 0 ? 1 : 0] = false; } else idle = 0;
        std::copy(l, l + n, buf.begin()); float* d[] { l, buf.data() };
        if (fresh > 0) { const int k = pos == 0 ? 1 : 0, full = int(sr * 0.03), ramp = int(sr * 0.005); for (int i = 0; i < n && fresh > 0; ++i, --fresh) d[k][i] *= std::min(1.0f, float(full - fresh) / float(ramp)); }      // weicher Einsatz am Eingang
        for (int k = 0; k < 2; ++k) if (on[k]) s[k]->run(d[k], n, sr); else std::fill(d[k], d[k] + n, 0.0f);
        const float step = 1 - std::exp(-1.0f / float(sr * 0.01)), lt = NamMatch::at(match.level, gainDb) * match.sign, rt = NamMatch::at(match.rho, gainDb);
        for (int i = 0; i < n; ++i)
        {
            if (warm > 0) --warm; else if (pos != want) { pos += (want - pos) * step; if (std::abs(want - pos) < 2e-4f) pos = want; }
            float ga, gb; gains(pos, rh.to(rt, 0.002f), ga, gb); l[i] = d[0][i] * ga + d[1][i] * gb * lv.to(lt, 0.002f);
        }
    }
};
} // namespace gk
