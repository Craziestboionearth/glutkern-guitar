// Klang-Abgleich ohne KI: misst das mittlere Klangbild einer Aufnahme und das eigene, der Unterschied wird zu einem EQ mit 26 Terzbaendern.
// Ohne Latenz und ohne Faltung, deshalb lassen sich Staerke und Grenzen live drehen, morphen und je Szene speichern.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "Dsp.h"

namespace gk
{
constexpr int ToneBands = 26;                                      // Terzen von 50 Hz bis 16 kHz
using Tone = std::array<float, ToneBands>;                         // Klangbild in dB je Band
inline double toneHz(int i) { return 1000 * std::exp2((i - 13) / 3.0); }

// Mittelt ueber viele kurze Ausschnitte. Zaehlt nur, was klingt, und laesst je Band die lautesten und leisesten Ausschnitte weg: Quietscher, einzelne Schlaege und Pausen fallen heraus.
class ToneMeter
{
public:
    void prepare(double rate)
    {
        sr = rate; const int order = sr > 60000 ? 14 : 13; size = 1 << order; fft = std::make_unique<juce::dsp::FFT>(order); win.resize((size_t) size); for (int i = 0; i < size; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * float(i) / float(size));
        work.assign((size_t) size * 2, 0); hist.assign((size_t) size, 0); part.clear(); for (int b = 0; b < ToneBands; ++b)     // sanft ueberlappende Baender
        {
            Part p; const double f = toneHz(b); p.from = juce::jmax(1, int(std::ceil(f * std::exp2(-1 / 3.0) * size / sr))); const int to = juce::jmin(size / 2 - 1, int(f * std::exp2(1 / 3.0) * size / sr)); double sum = 0;
            for (int k = p.from; k <= to; ++k) { const double d = 3 * std::log2(k * sr / size / f), c = std::cos(juce::MathConstants<double>::halfPi * juce::jlimit(-1.0, 1.0, d)); p.w.push_back(float(c * c)); sum += c * c; } for (auto& w : p.w) w = float(w / juce::jmax(1e-9, sum)); part.push_back(std::move(p));
        }
        clear();
    }
    void clear() { frames.clear(); fill = 0; }
    double rate() const { return sr; } int length() const { return size; }
    void push(const float* d, int n)        // laufendes Signal, halb ueberlappend
    {
        while (n > 0) { const int k = juce::jmin(n, size - fill); std::copy(d, d + k, hist.begin() + fill); fill += k; d += k; n -= k; if (fill == size) { frame(hist.data(), nullptr); std::copy(hist.begin() + size / 2, hist.end(), hist.begin()); fill = size / 2; } }
    }
    void frame(const float* a, const float* b)  // ein Ausschnitt; b: zweiter Kanal, dessen Leistung dazukommt
    {
        std::array<float, ToneBands + 1> r {}; std::array<double, ToneBands> e {};
        for (const float* d : { a, b }) if (d != nullptr) { for (int i = 0; i < size; ++i) work[(size_t) i] = d[i] * win[(size_t) i]; std::fill(work.begin() + size, work.end(), 0.0f); fft->performFrequencyOnlyForwardTransform(work.data(), true); for (size_t k = 0; k < part.size(); ++k) { double s = 0; for (size_t i = 0; i < part[k].w.size(); ++i) { const double m = work[(size_t) part[k].from + i]; s += part[k].w[i] * m * m; } e[k] += s; } }
        double all = 0; for (int k = 0; k < ToneBands; ++k) { r[(size_t) k] = float(10 * std::log10(e[(size_t) k] / double(size) + 1e-14)); if (toneHz(k) > 90 && toneHz(k) < 8000) all += e[(size_t) k] * toneHz(k); } r[ToneBands] = float(10 * std::log10(all / (double(size) * sr) + 1e-14)); frames.push_back(r);
    }
    bool result(Tone& out) const
    {
        const auto use = active(); if (use.size() < 6) return false; std::vector<float> v(use.size());
        for (int k = 0; k < ToneBands; ++k) { for (size_t i = 0; i < use.size(); ++i) v[i] = frames[(size_t) use[i]][(size_t) k]; std::sort(v.begin(), v.end()); const size_t lo = v.size() / 10, hi = juce::jmax(lo + 1, size_t(double(v.size()) * 0.95)); double s = 0; for (size_t i = lo; i < hi; ++i) s += std::pow(10.0, 0.1 * v[i]); out[(size_t) k] = float(10 * std::log10(s / double(hi - lo) + 1e-20)); } return true;
    }
    double played() const { return double(active().size()) * size / 2 / sr; }      // Sekunden, in denen wirklich etwas klang
private:
    std::vector<int> active() const
    {
        std::vector<float> l; for (auto& f : frames) l.push_back(f[ToneBands]); if (l.empty()) return {}; const size_t at = size_t(double(l.size() - 1) * 0.95); std::nth_element(l.begin(), l.begin() + (long) at, l.end()); const float gate = juce::jmax(-75.0f, l[at] - 24); std::vector<int> r; for (size_t i = 0; i < frames.size(); ++i) if (frames[i][ToneBands] > gate) r.push_back((int) i); return r;
    }
    struct Part { int from = 0; std::vector<float> w; }; std::vector<Part> part; std::unique_ptr<juce::dsp::FFT> fft; std::vector<float> win, work, hist; std::vector<std::array<float, ToneBands + 1>> frames; double sr = 48000; int size = 8192, fill = 0;
};

// Ein gemessenes Paar: so klingt die Aufnahme, so klingt der eigene Sound. Liegt als kleine Datei in der Bibliothek.
struct ToneProfile
{
    Tone target {}, own {}; bool valid = false; juce::String source;
    static constexpr const char* extension = ".klang";
    static bool parse(const juce::String& s, Tone& t) { const auto a = juce::StringArray::fromTokens(s, " ", ""); if (a.size() != ToneBands) return false; for (int i = 0; i < ToneBands; ++i) { const float v = a[i].getFloatValue(); if (! std::isfinite(v)) return false; t[(size_t) i] = juce::jlimit(-200.0f, 100.0f, v); } return true; }
    static juce::String text(const Tone& t) { juce::StringArray a; for (float v : t) a.add(juce::String(v, 2)); return a.joinIntoString(" "); }
    static ToneProfile load(const juce::File& f) { ToneProfile p; if (f.getSize() < 100000) if (const auto x = juce::parseXML(f); x && x->hasTagName("Klangprofil")) { p.source = x->getStringAttribute("aufnahme"); p.valid = parse(x->getStringAttribute("ziel"), p.target) && parse(x->getStringAttribute("eigen"), p.own); } return p; }
    bool save(const juce::File& f) const { juce::XmlElement x("Klangprofil"); x.setAttribute("format", 1); x.setAttribute("aufnahme", source); x.setAttribute("ziel", text(target)); x.setAttribute("eigen", text(own)); f.getParentDirectory().createDirectory(); return x.writeTo(f); }

    // Unterschied als Kurve: geglaettet, um die mittlere Lautstaerke bereinigt, begrenzt und an den Raendern ausgeblendet.
    struct Shape { float amount = 1, from = 80, to = 10000, limit = 15, fine = 7; float lowest() const { return -1.8f * limit; } };      // Absenken darf weiter gehen als Anheben: es holt kein Rauschen hoch
    void curve(const Shape& s, Tone& out) const
    {
        Tone d; for (size_t i = 0; i < d.size(); ++i) d[i] = target[i] - own[i]; const float base = 0.35f + 0.25f * (10 - s.fine); double mean = 0, sum = 0;
        for (int i = 0; i < ToneBands; ++i)      // im Bass breiter glaetten: dort trennt ein Band schon einzelne Toene, und die haengen am Gespielten statt am Klang
        {
            const float f = float(toneHz(i)), sig = base * (f < 400 ? 1 + 0.6f * std::min(1.0f, std::log2(400 / f)) : 1.0f), q = 1 / (2 * sig * sig); double y = 0, w = 0; const int reach = std::min(8, int(sig * 3) + 1); for (int j = std::max(0, i - reach); j <= std::min(ToneBands - 1, i + reach); ++j) { const double g = std::exp(-float((i - j) * (i - j)) * q); y += g * d[(size_t) j]; w += g; } out[(size_t) i] = float(y / w);
            if (f >= std::max(150.0f, s.from) && f <= std::min(5000.0f, s.to)) { mean += out[(size_t) i]; sum += 1; }
        }
        if (sum < 1) { for (float v : out) mean += v; sum = ToneBands; } mean /= sum;
        for (int it = 0; it < 12; ++it)     // stoesst die Kurve an die Grenze, verschiebt sich ihre Mitte so, dass moeglichst wenig verloren geht
        {
            double lost = 0; int n = 0; for (int i = 0; i < ToneBands; ++i) if (const float f = float(toneHz(i)); f >= std::max(100.0f, s.from) && f <= std::min(8000.0f, s.to)) { const float x = out[(size_t) i] - float(mean); lost += x - juce::jlimit(s.lowest(), s.limit, x); ++n; } if (n == 0 || lost == 0) break; mean += lost / n;
        }
        for (int i = 0; i < ToneBands; ++i) { const float f = float(toneHz(i)), past = std::max(std::log2(s.from / f), std::log2(f / s.to)), edge = juce::jlimit(0.0f, 1.0f, 1 - std::max(0.0f, past) * 1.5f); out[(size_t) i] = juce::jlimit(s.lowest(), s.limit, out[(size_t) i] - float(mean)) * edge * s.amount; }
    }
    float makeup(const Tone& c) const     // haelt den eigenen Sound gleich laut, damit An und Aus ein fairer Vergleich ist
    {
        double a = 0, b = 0; for (int i = 0; i < ToneBands; ++i) { const double f = toneHz(i), w = f * (f > 1500 ? 2.2 : 1.0) * std::pow(10.0, 0.1 * own[(size_t) i]); a += w; b += w * std::pow(10.0, 0.1 * c[(size_t) i]); } return a > 0 && b > 0 ? juce::jlimit(-18.0f, 18.0f, float(10 * std::log10(a / b))) : 0.0f;
    }
};

// Terz-EQ, dessen Glocken sich ueberlappen: die Reglerwerte werden so geloest, dass die Summe an jeder Bandmitte stimmt.
struct ToneEq
{
    static constexpr double Q = 3.6; int bands = ToneBands; double sr = 48000; std::array<std::array<double, ToneBands>, ToneBands> inv {}; Biquad f[ToneBands][2]; float at[ToneBands] {}, set[ToneBands] {}, goal[ToneBands] {};
    static double mag(const Biquad& b, double hz, double sr) { const std::complex<double> z = std::polar(1.0, -juce::MathConstants<double>::twoPi * hz / sr); return 20 * std::log10(std::abs((b.b0 + b.b1 * z + b.b2 * z * z) / (1.0 + b.a1 * z + b.a2 * z * z)) + 1e-12); }
    void prepare(double rate)
    {
        sr = rate; bands = 0; while (bands < ToneBands && toneHz(bands) < sr * 0.42) ++bands; double m[ToneBands][ToneBands * 2] {};
        for (int j = 0; j < bands; ++j) { Biquad b; b.set(Biquad::Peak, sr, toneHz(j), Q, 6); for (int i = 0; i < bands; ++i) m[i][j] = mag(b, toneHz(i), sr) / 6; m[j][bands + j] = 1; }
        for (int c = 0; c < bands; ++c) { int p = c; for (int r = c + 1; r < bands; ++r) if (std::abs(m[r][c]) > std::abs(m[p][c])) p = r; if (p != c) std::swap(m[p], m[c]); const double k = 1 / m[c][c]; for (int j = 0; j < bands * 2; ++j) m[c][j] *= k; for (int r = 0; r < bands; ++r) if (r != c) { const double q = m[r][c]; if (q != 0) for (int j = 0; j < bands * 2; ++j) m[r][j] -= q * m[c][j]; } }
        for (int i = 0; i < bands; ++i) for (int j = 0; j < bands; ++j) inv[(size_t) i][(size_t) j] = m[i][bands + j]; reset();
    }
    void reset() { for (auto& a : f) for (auto& b : a) b.reset(); for (int i = 0; i < ToneBands; ++i) { at[i] = 0; set[i] = 1000; } }
    void aim(const Tone& c) { for (int i = 0; i < bands; ++i) { double g = 0; for (int j = 0; j < bands; ++j) g += inv[(size_t) i][(size_t) j] * c[(size_t) j]; goal[i] = juce::jlimit(-36.0f, 30.0f, float(g)); } }
    void run(float* l, float* r, int n)
    {
        for (int i = 0; i < bands; ++i)
        {
            at[i] += (goal[i] - at[i]) * 0.3f; if (std::abs(goal[i] - at[i]) < 0.003f) at[i] = goal[i]; if (std::abs(at[i]) < 0.02f && std::abs(goal[i]) < 0.02f) { for (auto& b : f[i]) b.reset(); continue; }
            if (at[i] != set[i]) { set[i] = at[i]; f[i][0].set(Biquad::Peak, sr, toneHz(i), Q, at[i]); auto& a = f[i][0]; auto& b = f[i][1]; b.b0 = a.b0; b.b1 = a.b1; b.b2 = a.b2; b.a1 = a.a1; b.a2 = a.a2; }
            f[i][0].run(l, n); if (r != nullptr) f[i][1].run(r, n);
        }
    }
};
} // namespace gk
