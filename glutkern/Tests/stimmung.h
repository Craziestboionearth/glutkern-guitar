// Virtuelles Tuning: aus ist bitgleich, Tonhoehen, Presets, Rueckgaengig, Gitarrenprofil, Tuner, zweiter Ausgang, Abtastraten, Speicher, Bedienung, Bilder, Hoerproben
#pragma once
#include "../Source/StimmungView.h"
namespace tuning
{
struct Ton { int note; double at, len; float g = 0.12f; };
static AudioBuffer<float> strings(double sr, double secs, const std::vector<Ton>& notes)      // gezupfte Saiten mit leichter Steifigkeit, trocken
{
    AudioBuffer<float> b(2, int(sr * secs)); b.clear(); for (auto& n : notes) { const double f = 440 * std::pow(2.0, (n.note - 69) / 12.0); const int a = int(n.at * sr), e = jmin(b.getNumSamples(), int((n.at + n.len) * sr)); for (int h = 1; h < 24 && f * h < sr * 0.4; ++h) { const double w = MathConstants<double>::twoPi * f * h * std::sqrt(1 + 6e-5 * h * h) / sr, amp = n.g * std::sin(MathConstants<double>::pi * h * 0.17) / h, dec = 1.2 + 0.35 * h; for (int i = a; i < e; ++i) { const double t = (i - a) / sr; b.addSample(0, i, float(amp * std::exp(-dec * t) * std::sin(w * (i - a)) * jmin(1.0, t / 0.001, (e - i) / (0.004 * sr)))); } } } b.copyFrom(1, 0, b, 0, 0, b.getNumSamples()); return b;
}
static double level(const AudioBuffer<float>& b, double sr, double from, double secs, int note, double cents = 0) { const double f = 440 * std::pow(2.0, (note - 69 + cents / 100) / 12.0); const int a = int(from * sr), N = int(secs * sr); double c = 0, s = 0, w = 0; for (int i = 0; i < N; ++i) { const double h = 0.5 - 0.5 * std::cos(MathConstants<double>::twoPi * i / N), x = b.getSample(0, a + i) * h, q = MathConstants<double>::twoPi * f * i / sr; c += x * std::cos(q); s += x * std::sin(q); w += h; } return Decibels::gainToDecibels(2 * std::sqrt(c * c + s * s) / w, -120.0); }
static double centsOff(const AudioBuffer<float>& b, double sr, double from, double secs, int note) { double best = -200, at = 0; for (double c = -60; c <= 60; c += 1) if (const double l = level(b, sr, from, secs, note, c); l > best) { best = l; at = c; } return at; }
static float diff(const AudioBuffer<float>& a, const AudioBuffer<float>& b, int from = 0) { float d = 0; for (int i = from; i < a.getNumSamples(); ++i) d = jmax(d, std::abs(a.getSample(0, i) - b.getSample(0, i))); return d; }
static void rig(GlutkernProcessor& p, double sr = 48000, int block = 128) { p.setGlobal(GAutoLvl, 0); p.setGlobal(GDenoise, 0); p.setGlobal(GGate, 0); p.prepareToPlay(sr, block); empty(p); p.waitBuilt(); p.update(); }
static Tune mode(int m, int limit = 4) { Tune t; t.mode = m; t.limit = limit; return t; }
static std::vector<Ton> riff() { return { { 40, 0.1, 0.5 }, { 45, 0.7, 0.5 }, { 43, 1.3, 0.5 }, { 52, 1.9, 0.5 }, { 40, 2.5, 0.6 }, { 47, 2.5, 0.6 }, { 52, 2.5, 0.6 } }; }
static thread_local bool watch = false; static std::atomic<int> grabbed { 0 }; static void counted(uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if (watch) ++grabbed; }

static void tests(const File& root)
{
    const double sr = 48000; const auto db = [](double x) { return String(x, 1) + " dB"; }; const auto in = strings(sr, 3.2, riff()); const auto play = [&](GlutkernProcessor& p, AudioBuffer<float> b, double rate = 48000, int block = 128) { run(p, b, rate, block); return b; };
    {   // aus
        GlutkernProcessor p, q; rig(p); rig(q); q.setTune(mode(0, 9)); q.update(); const auto a = play(p, in), b = play(q, in); check(p.tune() == Tune() && diff(a, b) == 0, "Aus: bitgleich"); check(! q.engine.low.active && ! q.engine.shift.active, "Aus rechnet nichts mit"); const int lat = p.getLatencySamples(); q.setTune(mode(1)); q.update(); check(q.getLatencySamples() == lat, "Die gemeldete Latenz bleibt gleich", String(lat));
        play(q, in); q.setTune(mode(0)); q.update(); auto z = strings(sr, 0.5, {}); play(q, z); play(p, in); play(p, z); check(! q.engine.low.active, "eine halbe Sekunde nach dem Ausschalten ruht es", String(q.engine.low.g, 6) + " " + String(q.engine.low.idle) + " " + String(q.engine.lowDrop.load())); { const auto x = play(p, in), y = play(q, in); check(! q.engine.low.active && ! q.engine.shift.active && diff(x, y) < 1.0e-7f, "Wieder ausgeschaltet: rechnet nicht mehr mit, Signal wie vorher", String(diff(x, y), 10)); }
    }
    for (int m = 1; m < Tune::Modes; ++m)
    {
        GlutkernProcessor p, q; rig(p); rig(q); p.setTune(mode(m)); p.update(); const auto o = play(p, in), dry = play(q, in); const int all = 1 - m, low = all - 2; const String n = Tune::name(m); struct { double at; int note, by; } w[] { { 0.25, 40, low }, { 0.85, 45, all }, { 1.45, 43, low }, { 2.05, 52, all } };
        for (auto& x : w) { const double got = level(o, sr, x.at, 0.3, x.note + x.by), was = level(dry, sr, x.at, 0.3, x.note), left = level(o, sr, x.at, 0.3, x.note); const double c = centsOff(o, sr, x.at, 0.3, x.note + x.by); check(got > was - 2.5 && (x.by == 0 || left < was - 25) && std::abs(c) <= 4, n + ": " + gitarre::noteName(x.note) + " klingt als " + gitarre::noteName(x.note + x.by), db(got - was) + ", alter Ton " + db(left - was) + ", " + String(c) + " Cent"); }
        if (m == 1) { float d = 0; for (int i = int(0.85 * sr); i < int(1.15 * sr); ++i) d = jmax(d, std::abs(o.getSample(0, i) - dry.getSample(0, i))); check(d == 0, "Drop D: die A-Saite bleibt bitgleich", String(d, 8)); }
        const auto r = [&] { auto b = in; return run(p, b, sr, 128); }(); check(r.finite && r.peak < 1, n + ": Signal bleibt heil", String(r.peak, 2)); int k = 0; for (int s = 0; s < 6; ++s) k += p.soundingNote(s) == gitarre::tunings()[size_t(m == 1 ? 3 : m == 2 ? 4 : 5)].notes[(size_t) s]; check(k == 6, n + ": Anzeige stimmt mit der bekannten Stimmung ueberein");
    }
    {   // mit Transponieren: beides zaehlt einmal
        GlutkernProcessor p; rig(p); p.setTranspose(-1); p.setTune(mode(1)); p.update(); const auto o = play(p, in); check(level(o, sr, 0.25, 0.3, 37) > level(in, sr, 0.25, 0.3, 40) - 2.5 && level(o, sr, 0.85, 0.3, 44) > level(in, sr, 0.85, 0.3, 45) - 2.5, "Transponieren -1 und Drop D: E wird C#, A wird G#"); check(p.soundingNote(0) == 37 && p.soundingNote(1) == 44, "und so steht es da");
    }
    {   // Presets, Rueckgaengig, Projekt, Verlauf
        GlutkernProcessor p; rig(p); p.addBlock(TEq, Pre, 0); const auto A = library::presets().getChildFile("Tuning A.glut"), B = library::presets().getChildFile("Tuning B.glut"); p.savePreset(A); check(! A.loadFileAsString().contains("<Tuning"), "Preset ohne Tuning sieht aus wie frueher"); Tune t = mode(3, 7); t.chords = false; p.setTune(t); check(p.dirty, "Tuning aendert das Preset"); p.savePreset(B); check(B.loadFileAsString().contains("<Tuning") && ! p.dirty, "Tuning steht im Preset");
        p.loadPreset(A); check(p.tune() == Tune(), "Preset ohne Tuning schaltet es aus"); p.loadPreset(B); check(p.tune() == t && ! p.dirty, "Preset bringt sein Tuning mit"); p.setTune(mode(1)); p.undo(); check(p.tune() == t, "Rueckgaengig"); p.redo(); check(p.tune().mode == 1, "Wiederholen"); p.loadPreset(B); MemoryBlock mb; p.getStateInformation(mb); GlutkernProcessor q; q.setStateInformation(mb.getData(), int(mb.getSize())); check(q.tune() == t, "Projekt merkt es sich"); p.newPreset(); check(p.tune().mode == 0, "Neues Preset faengt ohne an");
        Patch x, y; x.tune = t; check(! history::same(x, y) && history::differences(x, y).size() == 1, "Verlauf erkennt den Unterschied"); auto v = x.toTree(); v.getChildWithName("Tuning").setProperty("art", 99, nullptr); v.getChildWithName("Tuning").setProperty("bund", -5, nullptr); const auto z = Patch::fromTree(v); check(z.tune.mode == 3 && z.tune.limit == 4, "Unsinnige Werte werden begrenzt");
    }
    {   // Gitarre, die schon tiefer gestimmt ist
        GlutkernProcessor p; rig(p); auto g = gitarre::Guitar::fresh("Drop-D-Gitarre"); g.tuning[0] = 38; g.sync(); const String id = g.id; p.guitars.all.push_back(g); p.guitars.save(p.guitars.all.back()); p.guitars.use(id); p.setTune(mode(1)); p.update(); GlutkernProcessor q; rig(q); q.guitars.use(id); q.update(); check(p.tuneResting() && p.tune().mode == 1 && diff(play(p, in), play(q, in)) == 0, "Echte Drop-D-Gitarre: nichts wird doppelt verschoben"); check(p.soundingNote(1) == 45, "und die Anzeige rechnet nichts dazu");
        p.guitars.find(id)->tuning[0] = 40; p.update(); check(! p.tuneResting(), "Profil in E-Standard: Tuning laeuft"); p.guitars.remove(id);
    }
    {   // Tuner
        GlutkernProcessor p; rig(p); p.setTune(mode(3)); p.update(); auto b = strings(sr, 0.6, { { 40, 0, 0.6 } }); run(p, b, sr, 128); check(p.engine.tuner.analyse().note == 40, "Tuner zeigt die echte Gitarre");
    }
    {   // zweiter Ausgang
        using P = GlutkernProcessor; AmpRig r(P::AmpPair, 128); check(ampFour(r.p), "Vier Ausgaenge"); ampPatch(r.p, 0); for (int s = 0; s < NumSlots; ++s) if (r.p.chain().slot[s].type >= 0) r.p.setValue(onOf(s), 0); r.p.setTune(mode(3)); r.start(); const auto o = r.go(300); check(o.getMagnitude(0, 0, o.getNumSamples()) > 0.01f && ampDiff(o, 0, o, 2) == 0, "Zweiter Ausgang klingt im selben Tuning");
    }
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 }) for (int block : { 32, 480, 2048 })
    {
        if (block != 480 && rate != 48000.0) continue; GlutkernProcessor p; rig(p, rate, block); p.setTune(mode(1)); p.update(); const auto x = strings(rate, 3.2, riff()), o = play(p, x, rate, block); const double c = centsOff(o, rate, 0.25, 0.3, 38), d = level(o, rate, 0.25, 0.3, 38) - level(x, rate, 0.25, 0.3, 40), a = level(o, rate, 0.85, 0.3, 45) - level(x, rate, 0.85, 0.3, 45); check(std::abs(c) <= 4 && d > -2.5 && std::abs(a) < 0.1, String(rate, 0) + " Hz, " + String(block) + " Samples", String(c) + " Cent, " + db(d) + ", A-Saite " + db(a));
    }
    {   // Umschalten beim Spielen
        GlutkernProcessor p, q; rig(p); rig(q); auto b = strings(sr, 6, { { 40, 0, 6 }, { 47, 0, 6 } }), z = b; const float ref = run(q, z, sr, 128).jump; int k0 = 0; const auto r = run(p, b, sr, 128, false, [&](int k) { if (k % 90 == 60) { p.setTune(mode(++k0 % Tune::Modes)); p.update(); } }); check(r.finite && r.jump < ref * 2.5f, "Umschalten im Klang ohne Sprung", String(r.jump, 4) + " / " + String(ref, 4));
    }
    {   // Speicher im Audio-Thread
        GlutkernProcessor p; rig(p); p.setTune(mode(3)); p.update(); auto b = in; run(p, b, sr, 128); b = in; malloc_logger = counted; const int before = grabbed; { AudioBuffer<float> s(2, 128); MidiBuffer m; for (int i = 0; i + 128 <= b.getNumSamples(); i += 128) { for (int c = 0; c < 2; ++c) s.copyFrom(c, 0, b, c, i, 128); watch = true; p.processBlock(s, m); watch = false; } } const int got = grabbed - before; watch = true; { void* volatile q = ::operator new(4000); ::operator delete(q); } watch = false; malloc_logger = nullptr; check(got == 0 && grabbed > before, "Keine Speicherbelegung im Audio-Thread", String(got));
    }
    {   // Bedienung
        GlutkernProcessor p; rig(p); p.setTune(mode(2)); p.perform(action::TuneToggle); check(p.tune().mode == 0, "Funktion schaltet aus"); p.perform(action::TuneToggle); check(p.tune().mode == 2, "und wieder auf das letzte Tuning"); p.assign(action::TuneToggle, midi::CC, 84); cc(p, 84, 127); cc(p, 84, 0); check(p.tune().mode == 0, "MIDI schaltet um");
        std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); auto& v = dynamic_cast<GlutkernEditor*>(e.get())->view(); v.chain.tuning.onClick(); check(v.tune->isVisible(), "Knopf klappt das Feld auf"); v.tune->modes[1]->onClick(); check(p.tune().mode == 1, "Drop D gewaehlt"); v.tune->par->setValueNotifyingHost(v.tune->par->convertTo0to1(9)); v.tune->tick(); check(p.tune().limit == 9, "Bund eingestellt"); p.setTune(mode(1, 5)); v.tune->tick(); check(p.tune().limit == 5 && v.tune->par->get() == 5, "Regler folgt dem Preset"); v.tune->chords.onClick(); check(! p.tune().chords, "Powerchord-Regel aus"); v.tune->close.onClick(); check(! v.tune->isVisible(), "Schliessen"); v.header.openTune(); check(v.tune->isVisible(), "Auch aus dem Menue");
    }
    juce::ignoreUnused(root);
}
static void pictures(const File& dir, const String& l)
{
    dir.createDirectory(); settings::set("sprache", l); GlutkernProcessor p; lang::set(lang::indexOf(l)); p.prepareToPlay(48000, 128); empty(p); p.addBlock(TDrive, Pre, 0); p.addBlock(TTube, Pre, 1); p.addBlock(TCab, Pre, 2); p.addBlock(TDelay, Pre, 3); p.waitBuilt(); p.presetName = "Drop-Riff"; std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); auto* ed = dynamic_cast<GlutkernEditor*>(e.get()); auto& v = ed->view();
    const auto snap = [&](const String& n) { p.update(); for (int k = 0; k < 4; ++k) ed->step(); auto im = e->createComponentSnapshot(e->getLocalBounds(), true, 1.5f); const auto f = dir.getChildFile(n + "-" + l + ".png"); f.deleteFile(); FileOutputStream o(f); PNGImageFormat().writeImageToStream(im, o); };
    snap("1-aus"); v.chain.tuning.onClick(); p.setTune(mode(1)); snap("2-drop-d"); p.setTune(mode(3, 7)); snap("3-drop-c"); auto g = gitarre::Guitar::fresh("Drop D"); g.tuning[0] = 38; g.sync(); const String id = g.id; p.guitars.all.push_back(g); p.guitars.use(id, false); snap("4-ruht");
}
// Hoerprobe: argv 3 Eingang.wav, 4 Ausgang.wav, 5 Tuning 0..3, 6 Preset oder "-"
static void render(int argc, char** argv)
{
    AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> r(fm.createReaderFor(File(String::fromUTF8(argv[3])))); if (! r) { std::cout << "nicht lesbar\n"; return; } const double sr = r->sampleRate; AudioBuffer<float> b(2, int(r->lengthInSamples)); r->read(&b, 0, b.getNumSamples(), 0, true, true); if (r->numChannels < 2) b.copyFrom(1, 0, b, 0, 0, b.getNumSamples());
    GlutkernProcessor p; rig(p, sr); if (argc > 6 && String(argv[6]) != "-") { std::cout << "Preset " << int(p.loadPreset(File(String::fromUTF8(argv[6])))) << "\n"; p.waitBuilt(); p.update(); } p.setTune(mode(String(argv[5]).getIntValue())); p.update(); AudioBuffer<float> z(2, int(sr / 2)); z.clear(); run(p, z, sr, 128); const auto q = run(p, b, sr, 128); std::cout << "Spitze " << q.peak << " Last " << q.load << " %\n"; const File f(String::fromUTF8(argv[4])); f.deleteFile(); std::unique_ptr<OutputStream> o(f.createOutputStream()); WavAudioFormat w; std::unique_ptr<AudioFormatWriter> wr(w.createWriterFor(o.get(), sr, 2, 24, {}, 0)); if (wr) { o.release(); wr->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()); }
}
}
