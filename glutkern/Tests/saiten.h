// Alle Saiten auf einmal stimmen. Aufruf: saiten <Modelle>
// saitendatei <Modelle> <Ordner>: WAV-Dateien durch das Stimmgeraet schicken, je Datei eine Zeile. Namen wie x_40.45.50.55.59.64_abc.wav legen die Stimmung fest
// saitenbild <Modelle> <Zielordner> [Sprache]
#pragma once
namespace saitentest
{
using V = std::vector<float>;
// Nachgebildete Saiten: gespreizte Obertoene, Klang je nach Tonabnehmerplatz, hohe Toene klingen schneller aus
static V strum(double sr, const std::vector<int>& notes, const std::vector<double>& cents, int seed, double secs = 2, const std::vector<int>& missing = {}, float level = 0.05f)
{
    Random r(seed); V x((size_t) (sr * secs)); const double place = 0.12 + 0.12 * r.nextDouble();
    for (size_t s = 0; s < notes.size(); ++s)
    {
        if (std::find(missing.begin(), missing.end(), (int) s) != missing.end()) continue;
        const double f0 = 440 * std::pow(2.0, (notes[s] - 69 + cents[s] / 100) / 12), stiff = 3e-5 + 1e-4 * r.nextDouble(), vol = std::pow(10.0, (r.nextDouble() * 10 - 5) / 20), t0 = 0.1 + s * 0.012;
        for (int h = 1; h < 24; ++h) { const double f = f0 * h * std::sqrt((1 + stiff * h * h) / (1 + stiff)); if (f > sr * 0.4 || f > 6000) break; const double a = vol * std::abs(std::sin(MathConstants<double>::pi * h * place)) / h, ph = r.nextDouble() * 6.283, d = 0.5 + 0.25 * h + f / 2500; const size_t i0 = size_t(t0 * sr); std::complex<double> z = std::polar(level * a, ph), step = std::polar(std::exp(-d / sr), 6.283185307179586 * f / sr); for (size_t i = i0; i < x.size(); ++i, z *= step) x[i] += float(z.imag() * jmin(1.0, double(i - i0) / sr * 400)); }
    }
    for (auto& v : x) v += (r.nextFloat() - 0.5f) * level * 0.004f; return x;
}
struct Rig { gk::Tuner t; gk::StringTuner s; double due = 0; double sr; explicit Rig(double r) : sr(r) { t.sr = r; } void play(const V& x) { const int b = 256; for (size_t i = 0; i < x.size(); i += b) { t.push(x.data() + i, (int) jmin((size_t) b, x.size() - i)); due += b / sr; if (due >= 1.0 / 30) { due -= 1.0 / 30; s.tick(t); } } } };
static String text(const gk::StringTuner& s) { String o; o << (s.strummed ? "alle" : "einzeln"); for (auto& q : s.shown) o << " " << (q.heard ? String(q.cents, 1) : String("-")); return o; }

static void lauf()
{
    const std::vector<int> std6 { 40, 45, 50, 55, 59, 64 }; Random r(3);
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        int seen = 0, all = 0, wrong = 0, played = 0; double worst = 0; for (int k = 0; k < 12; ++k) { std::vector<double> c(6); for (auto& v : c) v = k < 3 ? 0 : (r.nextDouble() * 2 - 1) * (k < 8 ? 15 : 60); Rig g(sr); g.play(strum(sr, std6, c, 10 + k)); played += g.s.strummed; for (size_t i = 0; i < 6; ++i) { ++all; if (! g.s.strummed || ! g.s.shown[i].heard) continue; ++seen; const double e = std::abs(g.s.shown[i].cents - c[i]); if (e > 3) ++wrong; else worst = jmax(worst, e); } }
        check(played == 12 && seen >= all * 9 / 10 && wrong <= 1, "Durchgeschlagen bei " + String(sr / 1000, 1) + " kHz", String(seen) + " von " + String(all) + " Saiten erkannt, " + String(wrong) + " falsch, sonst hoechstens " + String(worst, 1) + " Cent daneben");
    }
    { Rig g(48000); std::vector<double> c { 0, 0, -22, 0, 0, 0 }; g.play(strum(48000, std6, c, 77)); const auto& q = g.s.shown; check(g.s.strummed && q[2].heard && std::abs(q[2].cents + 22) < 2 && std::abs(q[0].cents) < 3 && std::abs(q[1].cents) < 3 && std::abs(q[3].cents) < 3, "Nur die D-Saite liegt daneben", text(g.s)); }
    { Rig g(48000); double at = 0; const auto x = strum(48000, std6, { 5, 0, 0, 0, 0, 0 }, 5); for (size_t i = 0; i + 256 <= x.size() && at == 0; i += 256) { g.play(V(x.begin() + (long) i, x.begin() + (long) i + 256)); if (g.s.strummed) for (auto& q : g.s.shown) if (q.heard) at = double(i) / 48000 - 0.1; } check(at > 0 && at < 1.0, "Anzeige kommt kurz nach dem Anschlag", String(at, 2) + " s"); }
    for (int s = 0; s < 6; ++s) { Rig g(48000); std::vector<int> gone; for (int i = 0; i < 6; ++i) if (i != s) gone.push_back(i); g.play(strum(48000, std6, std::vector<double>(6, 4), 40 + s, 2, gone)); const auto n = g.t.analyse(); check(! g.s.strummed && n.note == std6[(size_t) s], "Einzelne Saite " + String(6 - s) + " bleibt beim normalen Stimmgeraet", text(g.s)); }
    { Rig g(48000); auto x = strum(48000, std6, { 0, 9, 0, 0, 0, 0 }, 8); g.play(x); const bool a = g.s.strummed; g.play(strum(48000, std6, { 0, 9, 0, 0, 0, 0 }, 9, 2, { 0, 2, 3, 4, 5 })); check(a && ! g.s.strummed, "Danach eine Saite einzeln: zurueck zur Nadel"); g.play(x); check(g.s.strummed, "Und wieder alle"); const auto was = text(g.s); const auto old = g.s.shown; g.play(V(48000 * 3)); bool same = g.s.strummed && g.s.shown.size() == old.size(); for (size_t i = 0; same && i < old.size(); ++i) same = g.s.shown[i].heard == old[i].heard && std::abs(g.s.shown[i].cents - old[i].cents) < 1.5f; check(same, "Das Ergebnis bleibt nach dem Verklingen stehen", was); g.play(V(48000 * 10)); check(! g.s.strummed, "und verschwindet nach zwoelf Sekunden"); }
    { int false_ = 0; for (int k = 0; k < 10; ++k) { Rig g(48000); g.play(strum(48000, std6, { 0, 0, 0, 0, 0, 0 }, 60 + k, 2, { k % 4 })); if (g.s.strummed && g.s.shown[size_t(k % 4)].heard) ++false_; } check(false_ == 0, "Nicht gespielte tiefe Saite gilt nicht als gehoert", String(false_) + " von 10"); }
    { Rig g(48000); V z(48000 * 3); Random q(1); for (auto& v : z) v = (q.nextFloat() - 0.5f) * 0.02f; g.play(z); check(! g.s.strummed, "Rauschen loest nichts aus"); }
    for (auto& t : gitarre::tunings()) { int seen = 0, wrong = 0; const int n = (int) t.notes.size(); for (int k = 0; k < 6; ++k) { std::vector<double> c((size_t) n); for (auto& v : c) v = (r.nextDouble() * 2 - 1) * (k < 3 ? 4 : 20); Rig g(48000); g.s.use(t.notes); g.play(strum(48000, t.notes, c, 100 + k)); for (int i = 0; i < n && g.s.strummed; ++i) if (g.s.shown[(size_t) i].heard) { ++seen; if (std::abs(g.s.shown[(size_t) i].cents - c[(size_t) i]) > 4) ++wrong; } } check(seen >= 6 * n * 7 / 10 && wrong <= jmax(1, 6 * n / 20), String(n) + " Saiten, " + t.name, String(seen) + " von " + String(6 * n) + ", falsch " + String(wrong)); }
    { gk::Strings s; const auto x = strum(4000, std6, { 0, 5, 0, 0, 0, 0 }, 5, 1.4); const auto t0 = Time::getMillisecondCounterHiRes(); for (int k = 0; k < 20; ++k) s.analyse(x.data() + 700, 4800, 4000, std6); const double ms = (Time::getMillisecondCounterHiRes() - t0) / 20; check(ms < 40, "Rechenzeit je Messung in der Oberflaeche", String(ms, 1) + " ms, sechsmal je Sekunde"); }

    // ---- In der Oberflaeche
    { settings::set("live", "fenster"); lang::set(0); LiveRig q; auto& p = q.p; const auto send = [&](const V& x) { for (size_t i = 0; i + 128 <= x.size(); i += 128) { AudioBuffer<float> b(2, 128); for (int k = 0; k < 128; ++k) for (int c = 0; c < 2; ++c) b.setSample(c, k, x[i + (size_t) k]); MidiBuffer m; p.processBlock(b, m); if (i / 128 % 12 == 0) { p.update(); q.ed->step(); } } };
      const auto x = strum(48000, std6, { 0, 0, 0, -18, 0, 0 }, 21); send(x); check(! p.strings.strummed, "Bei geschlossenem Tuner wird nicht gemessen"); p.engine.tuning = true; send(V(4800)); send(x); check(p.strings.strummed && std::abs(p.strings.shown[3].cents + 18) < 2, "Tuner offen: alle Saiten im Fenster", text(p.strings)); p.showLive = true; q.go(0.1); check(q.ed->liveView() != nullptr && p.strings.strummed, "Live-Ansicht zeigt dasselbe Ergebnis"); p.showLive = false; p.engine.tuning = false; q.go(0.2); check(! p.strings.strummed, "Tuner zu: Anzeige geleert");
      gitarre::Guitar g = gitarre::Guitar::fresh("Drop"); g.tuning = { 38, 45, 50, 55, 59, 64 }; p.guitars.all.push_back(g); p.guitars.save(g); p.guitars.use(g.id); check(p.stringTuning()[0] == 38, "Stimmung kommt aus dem Gitarren-Profil"); p.engine.tuning = true; q.go(0.1); check(q.ed->view().tuner.tune.getButtonText() == "Drop D", "und steht auf der Taste", q.ed->view().tuner.tune.getButtonText()); p.chooseStrings("35 40 45 50 55 59 64"); check(p.stringTuning().size() == 7 && settings::get("stimmung") == "35 40 45 50 55 59 64", "Von Hand gewaehlte Stimmung geht vor und wird gemerkt"); p.chooseStrings({}); check(p.stringTuning()[0] == 38, "Zurueck zum Profil"); }
}
static void dateien(const File& dir, bool all)
{
    AudioFormatManager m; m.registerBasicFormats(); for (auto& f : library::audioFiles(dir, "*.wav")) { std::unique_ptr<AudioFormatReader> rd(m.createReaderFor(f)); if (! rd) continue; AudioBuffer<float> b(1, (int) rd->lengthInSamples); rd->read(&b, 0, b.getNumSamples(), 0, true, false); Rig g(rd->sampleRate); std::vector<int> t; for (auto& n : StringArray::fromTokens(f.getFileNameWithoutExtension().fromFirstOccurrenceOf("_", false, false).upToFirstOccurrenceOf("_", false, false), ".", {})) if (n.getIntValue() > 20) t.push_back(n.getIntValue()); if (! t.empty()) g.s.use(t);
        if (! all) { g.play(V(b.getReadPointer(0), b.getReadPointer(0) + b.getNumSamples())); std::cout << f.getFileName() << "|" << text(g.s) << "\n"; } else { int seen = -1; for (int i = 0; i + 256 <= b.getNumSamples(); i += 256) { g.play(V(b.getReadPointer(0, i), b.getReadPointer(0, i) + 256)); if (g.s.changes != seen) { seen = g.s.changes; std::cout << f.getFileName() << " " << String(i / rd->sampleRate, 2) << " s " << text(g.s) << "\n"; } } } }
}
static void bilder(const File& dir, const String& language)
{
    dir.createDirectory(); settings::set("sprache", language); settings::set("live", "fenster"); for (const bool big : { false, true })
    {
        settings::set("tuner", big ? "gross" : "kompakt"); LiveRig q; lang::set(lang::indexOf(language)); auto& p = q.p; const auto save = [&](Component& c, const String& n) { auto im = c.createComponentSnapshot(c.getLocalBounds(), true, 1.0f); const auto f = dir.getChildFile(n + "-" + language + ".png"); f.deleteFile(); FileOutputStream o(f); PNGImageFormat().writeImageToStream(im, o); };
        const auto send = [&](const V& x) { for (size_t i = 0; i + 128 <= x.size(); i += 128) { AudioBuffer<float> b(2, 128); for (int k = 0; k < 128; ++k) for (int c = 0; c < 2; ++c) b.setSample(c, k, x[i + (size_t) k]); MidiBuffer m; p.processBlock(b, m); if (i / 128 % 12 == 0) { p.update(); q.ed->step(); } } };
        const String s = big ? "gross" : "kompakt"; p.engine.tuning = true; q.go(0.3); save(*q.e, s + "-leer"); send(strum(48000, { 40, 45, 50, 55, 59, 64 }, { 1, -9, 0, 24, 0, -1 }, 21, 2, { 4 })); save(*q.e, s + "-alle"); q.go(1, 111); save(*q.e, s + "-einzeln");
        if (big) { send(V(4800)); send(strum(48000, { 40, 45, 50, 55, 59, 64 }, { 1, -9, 0, 24, 0, -1 }, 21, 2)); p.showLive = true; q.go(0.1); q.v().setBounds(0, 0, 1512, 982); save(q.v(), "live-alle"); p.chooseStrings("30 35 40 45 50 55 59 64"); send(V(4800)); send(strum(48000, { 30, 35, 40, 45, 50, 55, 59, 64 }, { 3, -9, 0, 24, 0, -1, 5, 0 }, 22, 2)); save(q.v(), "live-acht"); p.showLive = false; q.go(0.1); save(*q.e, "gross-acht"); }
    }
}
} // namespace saitentest
