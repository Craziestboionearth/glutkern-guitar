// Netzbrummen im Rauschfilter: kuenstliches Brummen mit wandernder Netzfrequenz unter bekanntem Spiel. Gemessen wird, was vom Brummen uebrig bleibt.
#pragma once
#include "../Source/Brummen.h"
namespace brummen
{
struct Net
{
    double sr, base, th = 0, a[60], ph[60], f; Random r { 3 };
    Net(double s, double b, double level) : sr(s), base(b), f(b + 0.03) { double e = 0; for (int h = 0; h < 60; ++h) { a[h] = (h % 2 ? 0.45 : 1.0) * std::pow(h + 1.0, -0.7) * (0.3 + r.nextDouble()); ph[h] = r.nextDouble(); e += a[h] * a[h] / 2; } for (auto& x : a) x *= std::pow(10.0, level / 20) / std::sqrt(e); }
    float next(double t) { th += (f + 0.012 * std::sin(t * 0.35)) / sr; double s = 0; for (int h = 0; h < 60; ++h) if ((h + 1) * base < 0.45 * sr) s += a[h] * std::cos(MathConstants<double>::twoPi * (std::fmod((h + 1) * th, 1.0) + ph[h])); return float(s); }
};
static float hiss(Random& r, double level) { double u = 0; for (int j = 0; j < 4; ++j) u += r.nextFloat() - 0.5; return float(u * 1.73 * std::pow(10.0, level / 20)); }
// Akkorde, die 3 bis 'end' Sekunden lang alle 'every' Sekunden angeschlagen werden und frei ausklingen
static std::vector<float> chords(double sr, double secs, double end, double every, double level, std::vector<double> notes, double bend = 5e-5)
{
    std::vector<float> x(size_t(sr * secs)); for (size_t i = size_t(sr * 3); i < x.size(); ++i) { const double t = double(i) / sr - 3, q = t < end - 3 ? std::fmod(t, every) : t - std::floor((end - 3) / every - 1e-9) * every; double s = 0; for (double f : notes) for (int h = 1; h < 12; ++h) s += std::sin(MathConstants<double>::twoPi * std::fmod(f * h * std::sqrt(1 + bend * h * h) * q, 1.0) + h) / h * std::exp(-q * (0.5 + 0.15 * h)); x[i] = float(s * level * jmin(1.0, q * 400)); } return x;
}
static double level(const std::vector<float>& x, double a, double b, double sr) { double s = 0; const size_t i = size_t(a * sr), j = std::min(x.size(), size_t(b * sr)); for (size_t k = i; k < j; ++k) s += double(x[k]) * x[k]; return 10 * std::log10(s / double(std::max<size_t>(1, j - i)) + 1e-20); }
static void go(Hum& h, std::vector<float>& y, int block, bool on = true) { for (size_t i = 0; i < y.size(); i += (size_t) block) h.process(y.data() + i, int(jmin(y.size() - i, (size_t) block)), on); }

static void run()
{
    ScopedNoDenormals quiet;
    struct Case { double sr, base; int block; double hum; const char* what; std::vector<double> notes; double every; };
    for (const Case& c : { Case { 48000, 50, 64, -55, "E-Akkord", { 82.41, 123.47, 164.81, 207.65, 246.94, 329.63 }, 4 }, { 44100, 60, 128, -45, "A-Akkord", { 110, 164.81, 220, 277.18, 329.63 }, 4 }, { 96000, 50, 32, -50, "Einzelton A", { 110 }, 3 }, { 48000, 60, 333, -65, "schnelle Powerchords", { 98, 146.83, 196 }, 0.4 }, { 48000, 50, 1024, -35, "starkes Brummen", { 146.83, 220, 293.66 }, 2 } })
    {
        Net n(c.sr, c.base, c.hum); Random r(5); auto play = chords(c.sr, 15, 13, c.every, 0.08, c.notes); std::vector<float> hum(play.size()), in(play.size()); for (size_t i = 0; i < in.size(); ++i) { hum[i] = n.next(double(i) / c.sr); in[i] = play[i] + hum[i] + hiss(r, -85); }
        Hum h; h.prepare(c.sr); auto y = in; go(h, y, c.block); std::vector<float> rest(y.size()); for (size_t i = 0; i < y.size(); ++i) rest[i] = y[i] - (in[i] - hum[i]);
        const double before = c.hum, pause = level(rest, 2.4, 3, c.sr), all = level(rest, 3, 15, c.sr); double worst = -200; for (double t = 3; t < 15; t += 0.5) worst = jmax(worst, level(rest, t, t + 0.5, c.sr)); const String i = String(c.what) + ", " + String(c.base, 0) + " Hz, " + String(c.sr / 1000, 1) + " kHz";
        check(int(h.shownHz.load()) == int(c.base) && pause < before - 18, "Lernt das Brummen in der Pause: " + i, String(before - pause, 1) + " dB weniger"); check(all < before - 10 && worst < before + 1, "Auch beim Spielen weniger Brummen: " + i, "im Mittel " + String(before - all, 1) + ", schlechteste halbe Sekunde " + String(before - worst, 1) + " dB weniger");
    }
    // Ohne Brummen darf nie etwas geschehen, auch nicht bei Toenen, deren Obertoene auf dem Raster liegen (A: fuenfter Oberton 550 Hz)
    int touched = 0, runs = 0; String who; for (double f0 : { 82.41, 98.0, 100.0, 110.0, 120.0, 146.83, 150.0, 196.0, 220.0, 246.94, 300.0, 440.0 }) for (double lv : { 0.1, 0.01, 0.002 }) for (double bend : { 0.0, 5e-5 })
    { if (std::fmod(f0, 50.0) == 0 || std::fmod(f0, 60.0) == 0) if (bend == 0) continue; auto x = chords(48000, 10, 4, 1, lv, { f0 }, bend); Random r(9); for (auto& v : x) v += hiss(r, -90); auto y = x; Hum h; h.prepare(48000); go(h, y, 64); ++runs; if (y != x) { ++touched; who << f0 << " "; } } check(touched == 0, "Ohne Brummen bleibt jeder Ton bitgenau", String(runs) + " Toene" + (who.isEmpty() ? String() : ", veraendert: " + who));
    { std::vector<float> x(48000 * 4); for (size_t i = 0; i < x.size(); ++i) for (int h = 1; h < 6; ++h) x[i] += float(0.04 * std::sin(MathConstants<double>::twoPi * 100 * h * double(i) / 48000)); auto y = x; Hum h; h.prepare(48000); go(h, y, 64); check(y == x, "Lauter Dauerton gilt nicht als Brummen"); }
    // Lautstaerkeregler zu, dann wieder auf; Umpolen durch einen anderen Tonabnehmer
    { Net n(48000, 50, -50); Random r(2); std::vector<float> x(48000 * 14), base(x.size()); double g = 1; for (size_t i = 0; i < x.size(); ++i) { const double t = double(i) / 48000, want = t < 4 ? 1 : t < 6 ? 0.003 : t < 10 ? 1 : -1; g += (want - g) * 0.002; base[i] = hiss(r, -90); x[i] = float(n.next(t) * g) + base[i]; } Hum h; h.prepare(48000); go(h, x, 128); for (size_t i = 0; i < x.size(); ++i) x[i] -= base[i];
      check(level(x, 5, 6, 48000) < -65, "Gitarre zugedreht: es kommt kein Brummen dazu", String(level(x, 5, 6, 48000), 1) + " dB"); check(level(x, 8.5, 10, 48000) < -65, "Wieder aufgedreht: Brummen wieder weg", String(level(x, 8.5, 10, 48000), 1) + " dB"); check(level(x, 12, 14, 48000) < -65, "Anderer Tonabnehmer: neu gelernt", String(level(x, 12, 14, 48000), 1) + " dB"); }
    // Schalten ohne Knacken, neu lernen, ausgeschaltet bitgenau
    { Net n(48000, 50, -50); std::vector<float> x(48000 * 7); for (size_t i = 0; i < x.size(); ++i) x[i] = n.next(double(i) / 48000); auto y = x; Hum h; h.prepare(48000); float in = 0, out = 0; for (size_t i = 0; i < y.size(); i += 64) { if (i == 48000 * 3) h.on = false; if (i == 48000 * 4) h.on = true; h.process(y.data() + i, 64, true); } for (size_t i = 1; i < x.size(); ++i) { in = jmax(in, std::abs(x[i] - x[i - 1])); out = jmax(out, std::abs(y[i] - y[i - 1])); }
      check(out < in * 1.5f, "Schalten knackt nicht", String(out / in, 2)); check(std::equal(x.begin() + 48000 * 3 + 9600, x.begin() + 48000 * 4, y.begin() + 48000 * 3 + 9600), "Ausgeschaltet bitgenau"); check(level(y, 2.4, 3, 48000) < -70 && level(y, 6.4, 7, 48000) < -70, "Nach dem Einschalten wieder gelernt", String(level(y, 6.4, 7, 48000), 1) + " dB"); }
    // Im ganzen Programm: gleicher Klang wie ohne Brummen, wenn auch verzerrt wird
    { double err[2] {}; for (int with : { 0, 1 }) { std::vector<AudioBuffer<float>> o; for (int noisy : { 0, 1 }) { GlutkernProcessor p; p.engine.hum.on = with == 1; p.setGlobal(GAutoLvl, 0); p.prepareToPlay(48000, 128); while (true) { int s = 0; while (s < NumSlots && p.chain().slot[s].type < 0) ++s; if (s == NumSlots) break; p.removeBlock(s); } p.addBlock(TTube, Pre, 0); p.waitBuilt(); p.update(); Net n(48000, 50, -48); const auto play = chords(48000, 10, 8, 2, 0.02, { 110, 164.81, 220 }); AudioBuffer<float> b(2, (int) play.size()); for (int i = 0; i < b.getNumSamples(); ++i) { const float v = play[(size_t) i] + (noisy ? n.next(i / 48000.0) : 0.0f); b.setSample(0, i, v); b.setSample(1, i, v); } ::run(p, b, 48000, 128); o.push_back(b); } double e = 0, s = 0; for (int i = 48000 * 3; i < 48000 * 8; ++i) { const double a = o[0].getSample(0, i), d = o[1].getSample(0, i) - a; e += d * d; s += a * a; } err[with] = 10 * std::log10(e / s + 1e-20); }
      check(err[1] < err[0] - 10, "Hinter dem Amp: weniger Stoerung beim Spielen", "Stoerung gegen Ton " + String(err[0], 1) + " dB ohne, " + String(err[1], 1) + " dB mit"); }
    // Rechenzeit: Mittel und der laengste Block mit 64 Samples, je Block der beste von fuenf Laeufen
    { Net n(48000, 50, -50); const auto play = chords(48000, 8, 7, 1, 0.05, { 98, 146.83 }); std::vector<float> x(play); for (size_t i = 0; i < x.size(); ++i) x[i] += n.next(double(i) / 48000); std::vector<double> best(x.size() / 64, 1e9); for (int k = 0; k < 5; ++k) { auto y = x; Hum h; h.prepare(48000); for (size_t b = 0; b < best.size(); ++b) { const double t = Time::getMillisecondCounterHiRes(); h.process(y.data() + b * 64, 64, true); best[b] = jmin(best[b], Time::getMillisecondCounterHiRes() - t); } } double all = 0, top = 0; for (double v : best) { all += v; top = jmax(top, v); }
      const double len = 64 / 48.0; check(all / double(best.size()) / len < 0.03 && top / len < 0.25, "Rechenzeit", String(100 * all / double(best.size()) / len, 2) + " %, laengster Block " + String(100 * top / len, 1) + " %"); }
    // NAM-Amp mit anderer Abtastrate und kleinem Puffer: vierzigmal starten, bei Stille darf nichts knallen
    { const auto model = library::audioFiles(library::models(), "*.nam"); float top = 0; bool fine = ! model.isEmpty(); for (int k = 0; fine && k < 40; ++k) { const double sr = k % 2 ? 44100 : 96000; GlutkernProcessor p; p.setGlobal(GAutoLvl, 0); p.prepareToPlay(sr, k % 4 < 2 ? 32 : 16); empty(p); p.addBlock(TNam, Pre, 0, model[k % jmin(4, model.size())]); p.addBlock(TFreeze, Pre, 1); p.waitBuilt(); p.update(); AudioBuffer<float> b(2, int(sr * 0.2)); b.clear(); const auto r = ::run(p, b, sr, k % 4 < 2 ? 32 : 16); fine = r.finite; top = jmax(top, r.peak); } check(fine && top < 0.02f, "NAM startet bei 96 und 44,1 kHz mit kleinem Puffer ohne Knall", String(Decibels::gainToDecibels(top), 1) + " dB"); }
}
static void bild(const File& out, const String& l)
{
    GlutkernProcessor p; lang::set(lang::indexOf(l)); p.setGlobal(GGate, 1); p.prepareToPlay(48000, 128); std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); auto& v = dynamic_cast<GlutkernEditor*>(e.get())->view(); p.waitBuilt(); v.tick(); out.deleteFile(); FileOutputStream f(out); PNGImageFormat().writeImageToStream(v.createComponentSnapshot(v.getLocalBounds(), true, 1.5f), f);
}
}
