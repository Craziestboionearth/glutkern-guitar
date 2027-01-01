// Poly-Oktaver: Tonhoehe aller Stimmen, Akkorde ohne Mischtoene, Einsatz, Attack, Rechenzeit, Abtastraten
#pragma once
static int polyOnly(GlutkernProcessor& p, std::initializer_list<float> real, double sr = 48000, int block = 128) { p.setGlobal(GAutoLvl, 0); p.setGlobal(GDenoise, 0); p.prepareToPlay(sr, block); empty(p); const int s = p.addBlock(TPoly, Pre, 0); int i = 0; for (float r : real) { p.setValue(knobOf(s, i), info(TPoly).k[(size_t) i].norm(r)); ++i; } p.waitBuilt(); return s; }
static AudioBuffer<float> tones(double sr, double secs, std::vector<double> f, float g) { AudioBuffer<float> b(2, int(sr * secs)); for (int i = 0; i < b.getNumSamples(); ++i) { double x = 0; for (double h : f) x += std::sin(MathConstants<double>::twoPi * h * i / sr); b.setSample(0, i, float(x) * g); b.setSample(1, i, float(x) * g); } return b; }
static double lineOf(const AudioBuffer<float>& b, double f, int from, int n, double sr) { std::complex<double> z; double w = 0; for (int i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos(MathConstants<double>::twoPi * i / n); w += h; z += h * b.getSample(0, from + i) * std::polar(1.0, -MathConstants<double>::twoPi * f * i / sr); } return 20 * std::log10(2 * std::abs(z) / w + 1e-9); }
static void polyTests()
{
    const float off = -40;
    for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int v = 0; v < 4; ++v)
    {
        const double q[] { 0.25, 0.5, 2, 4 }; GlutkernProcessor p; float k[4] { off, off, off, off }; k[v] = 0; polyOnly(p, { k[0], k[1], k[2], k[3], off, 0, 0, 12000 }, sr); double worst = 99, lo = 99;
        for (double f : { 110.0, 220.0, 330.0, 440.0 }) { auto b = tones(sr, 1.2, { f }, 0.1f); run(p, b, sr, 128); const int a = int(sr * 0.6), n = int(sr * 0.5); const double w = lineOf(b, f * q[v], a, n, sr); double o = -99; for (double h : { 0.25, 0.5, 1.0, 2.0, 3.0, 4.0 }) if (h != q[v]) o = jmax(o, lineOf(b, f * h, a, n, sr)); worst = jmin(worst, w - o); lo = jmin(lo, w); }
        check(worst > 30 && lo > -45, "Stimme " + String(q[v], 2) + "x trifft die Tonhoehe, " + String(sr / 1000, 1) + " kHz", "Abstand " + String(worst, 1) + " dB, Pegel " + String(lo, 1));
    }
    for (int v : { 1, 2, 3 })
    {   // E-Dur ueber sechs Saiten: nur die sechs versetzten Toene, dazwischen Ruhe
        const double q[] { 0.25, 0.5, 2, 4 }; const std::vector<double> ch { 82.41, 123.47, 164.81, 207.65, 246.94, 329.63 }; GlutkernProcessor p; float k[4] { off, off, off, off }; k[v] = 0; polyOnly(p, { k[0], k[1], k[2], k[3], off, 0, 0, 12000 }); auto b = tones(48000, 3, ch, 0.03f); run(p, b, 48000, 128);
        double lo = 99, all = 0, in = 0; for (double f : ch) { const double l = lineOf(b, f * q[v], 48000, 90000, 48000); lo = jmin(lo, l); in += std::pow(10.0, l / 10) / 2; } for (int i = 48000; i < 138000; ++i) all += double(b.getSample(0, i)) * b.getSample(0, i) / 90000; const double rest = 10 * std::log10(jmax(1e-12, all - in) / all);
        check(rest < -10 && lo > -60, "Akkord bleibt sauber, " + String(q[v], 1) + "x", "Nebentoene " + String(rest, 1) + " dB, schwaechster Ton " + String(lo, 1) + " dB");
    }
    {   // Einsatz nach einem Anschlag. Die schmalen Baender, die Akkorde sauber halten, kosten rund 27 ms, das Vorbild braucht etwa 57 ms
        GlutkernProcessor p; polyOnly(p, { off, off, 0, off, off, 0, 0, 12000 }); auto b = tones(48000, 1, { 220 }, 0.1f); b.clear(0, 24000); run(p, b, 48000, 128); double top = 0; for (int i = 40000; i < 48000; ++i) top = jmax(top, double(std::abs(b.getSample(0, i)))); int at = -1; for (int i = 24000; i < 48000 && at < 0; ++i) if (std::abs(b.getSample(0, i)) > top * 0.5) at = i - 24000;
        check(at > 0 && at < 48 * 30, "Oktave setzt schnell ein", String(at / 48.0, 1) + " ms bis zum halben Pegel (220 Hz), gemeldete Latenz " + String(p.getLatencySamples()));
    }
    {   // Attack blendet jeden Ton langsam ein, ohne Attack bleibt das Original unangetastet
        const auto grow = [&](float a) { GlutkernProcessor p; polyOnly(p, { off, off, off, off, 0, a, 0, 3000 }); auto b = tones(48000, 1.5, { 220 }, 0.1f); run(p, b, 48000, 128); return rmsOf(b, 4800, 2400) / jmax(1e-9f, rmsOf(b, 67200, 2400)); }; const float g0 = grow(0), g7 = grow(7); check(std::abs(g0 - 1) < 0.02f && g7 < 0.4f, "Attack blendet ein", String(g0, 2) + " / " + String(g7, 2));
        GlutkernProcessor p; polyOnly(p, { off, off, off, off, 0, 0, 0, 3000 }); auto a = pluck(48000, 1), b = a; run(p, b, 48000, 128); float d = 0; for (int i = 4800; i < 48000; ++i) d = jmax(d, std::abs(a.getSample(0, i) - b.getSample(0, i))); check(d < 1e-3f, "Nur Original ist unveraendert", String(d, 6));
    }
    { GlutkernProcessor p; polyOnly(p, { 0, 0, 0, 0, 0, 3, 5, 3000 }); auto b = pluck(48000, 6); const auto t = Time::getMillisecondCounterHiRes(); const auto r = run(p, b, 48000, 128); const double cpu = (Time::getMillisecondCounterHiRes() - t) / 60; check(cpu < 15 && std::isfinite(r.peak), "Rechenzeit mit allen Stimmen", String(cpu, 2) + " % eines Kerns"); }
    { GlutkernProcessor p; const int s = polyOnly(p, { 0, 0, 0, 0, 0, 3, 5, 3000 }); const auto f = library::presets().getChildFile("Poly.glut"); p.savePreset(f); GlutkernProcessor o; check(o.loadPreset(f) && o.chain().slot[s].type == TPoly, "Preset merkt sich den Poly-Oktaver"); }
}
