// Zweiter Ausgang ohne Boxensimulation. Massstab: derselbe Sound in einer zweiten Instanz, in der die Boxen ausgeschaltet sind.
#pragma once
#include "../Source/Ausgang.h"
struct AmpRig
{
    GlutkernProcessor p; int64 at = 0; int block; Random rn { 5 };
    AmpRig(int mode, int bl, bool allow = true) : block(bl) { p.ampForTest = allow; p.setGlobal(GAutoLvl, 0); p.setGlobal(GDenoise, 0); if (allow) p.setAmpOut(mode, false); }
    void start(double sr = 48000) { p.prepareToPlay(sr, block); p.waitBuilt(); p.update(); p.prepareToPlay(sr, block); at = 0; rn = Random(5); }
    AudioBuffer<float> go(int blocks, const std::function<void(int)>& each = {})
    {
        AudioBuffer<float> all(p.getTotalNumOutputChannels(), blocks * block), b(all.getNumChannels(), block); MidiBuffer m;
        for (int k = 0; k < blocks; ++k) { if (each) each(k); for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < block; ++i) b.setSample(c, i, 7.0f); for (int i = 0; i < block; ++i, ++at) { const double t = double(at) / 48000, q = std::fmod(t, 0.4); const float x = float(0.2 * std::exp(-q * 5) * (std::sin(6.283185307 * 110 * t) + 0.5 * std::sin(6.283185307 * 1310 * t)) + 0.001 * (rn.nextFloat() - 0.5f)); b.setSample(0, i, x); b.setSample(1, i, x); } p.processBlock(b, m); for (int c = 0; c < b.getNumChannels(); ++c) all.copyFrom(c, k * block, b, c, 0, block); }
        return all;
    }
};
static float ampDiff(const AudioBuffer<float>& a, int ca, const AudioBuffer<float>& b, int cb) { float d = 0; for (int i = 0; i < jmin(a.getNumSamples(), b.getNumSamples()); ++i) d = jmax(d, std::abs(a.getSample(ca, i) - b.getSample(cb, i))); return d; }
static bool ampFour(GlutkernProcessor& p) { AudioProcessor::BusesLayout l; l.inputBuses.add(AudioChannelSet::stereo()); l.outputBuses.add(AudioChannelSet::canonicalChannelSet(4)); return p.setBusesLayout(l); }
static void ampPatch(GlutkernProcessor& p, int kind)
{
    while (true) { int s = 0; while (s < NumSlots && p.chain().slot[s].type < 0) ++s; if (s == NumSlots) break; p.removeBlock(s); }
    const auto add = [&](int t, int l) { const int s = p.addBlock(t, l, 99); p.setValue(onOf(s), 1); return s; };
    if (kind == 0) { add(TTube, Pre); add(TCab, Pre); }
    else if (kind == 1) { add(TDrive, Pre); add(TTube, Pre); add(TCab, Pre); add(TEq, Pre); add(TChorus, Pre); add(TDelay, Pre); add(TReverb, Pre); }
    else if (kind == 2) { add(TTube, Pre); add(TCab, Pre); p.setSplit(true); const auto& c = p.chain(); for (int s : c.lane[LaneB]) if (c.slot[s].type == TTube) p.setValue(knobOf(s, 0), 0.8f); p.setValue(DelayB, 9); add(TDelay, LaneA); add(TReverb, Post); add(TPhaser, Post); }
    else if (kind == 3) { add(TTube, Pre); p.setSplit(true); add(TCab, Post); add(TDelay, Post); }
    else if (kind == 4) { add(TTube, Pre); add(TCab, Pre); p.setSplit(true); for (int s = 0; s < NumSlots; ++s) if (p.chain().slot[s].type == TCab && p.chain().laneOf(s) == LaneB) { p.removeBlock(s); break; } p.setValue(SplitMode, 1); add(TReverb, Post); }
    else if (kind == 5) { add(TCab, Pre); add(TTube, Pre); add(TCab, Pre); add(TDelay, Pre); }      // die erste Box formt den Sound vor dem Amp und bleibt
}
static void ampCabs(GlutkernProcessor& p, int kind) { bool first = true; for (int l = 0; l < NumLanes; ++l) for (int s : std::vector<int>(p.chain().lane[l])) if (p.chain().slot[s].type == TCab) { if (! (kind == 5 && first)) p.setValue(onOf(s), 0); first = false; } }
static void ausgangTests(const File& models)
{
    using P = GlutkernProcessor; const char* names[] { "Amp und Box", "Box, dann Effekte", "zwei Wege", "Box hinter zwei Wegen", "nur Weg A mit Box, Tief/hoch", "Box vor dem Amp" };
    for (int kind = 0; kind < 6; ++kind) for (int block : { 64, 333 })
    {
        const int N = 96000 / block; AmpRig off(P::AmpOff, block, false), on(P::AmpPair, block), bare(P::AmpOff, block, false), side(P::AmpSides, block); check(ampFour(on.p), "Vier Ausgaenge gehen"); for (auto* r : { &off, &on, &bare, &side }) { ampPatch(r->p, kind); r->p.prepareToPlay(48000, block); } ampCabs(bare.p, kind); for (auto* r : { &off, &on, &bare, &side }) r->start();
        const int kindOdd = block == 64 ? 1 : 0; const auto loops = [&](AmpRig& r) { return [&r, N, kindOdd](int k)      // mit Solo-Boost vor und nach dem Amp
        { if (k == N / 8 || k == N / 4 || k == N / 2) r.p.engine.looper.cmd = Looper::Main; if (k == N * 5 / 8) r.p.engine.looper.cmd = Looper::Main; if (k == N * 3 / 4) r.p.engine.looper.cmd = Looper::Undo; if (k == N * 13 / 16) r.p.engine.looper.cmd = Looper::Reverse; if (k == N / 16) r.p.setGlobal(GBoostPlace, float(kindOdd)); if (k == N / 16 || k == N * 9 / 16) r.p.setGlobal(GBoost, 1); if (k == N * 3 / 8) r.p.setGlobal(GBoost, 0); }; };
        const auto a = off.go(N, loops(off)), b = on.go(N, loops(on)), c = bare.go(N, loops(bare)), d = side.go(N, loops(side)); const String w = String(names[kind]) + ", Block " + String(block); check(off.p.engine.looper.state == Looper::Playing, "Looper spielt: " + w);
        const float same = jmax(ampDiff(a, 0, b, 0), ampDiff(a, 1, b, 1)), dry = jmax(ampDiff(c, 0, b, 2), ampDiff(c, 1, b, 3)); check(same == 0.0f, "Ausgang 1 und 2 bitgleich: " + w, String(same, 8)); check(dry < 1.0e-5f, "Ausgang 3 und 4 wie ohne Box, auch im Loop: " + w, String(dry, 8)); check(on.p.engine.twinOk, "Beide Looper laufen gleich: " + w);
        float ml = 0, mr = 0, apart = ampDiff(a, 0, c, 0); for (int i = 0; i < d.getNumSamples(); ++i) { ml = jmax(ml, std::abs(d.getSample(0, i) - 0.5f * (a.getSample(0, i) + a.getSample(1, i)))); mr = jmax(mr, std::abs(d.getSample(1, i) - 0.5f * (c.getSample(0, i) + c.getSample(1, i)))); } check(ml < 1.0e-6f && mr < 1.0e-5f, "Links mit, rechts ohne Box: " + w, String(ml, 8) + " " + String(mr, 8)); check(apart > 0.01f, "Mit und ohne Box klingt verschieden: " + w, String(apart, 4));
        std::cout << "     Pegel mit Box " << String(Decibels::gainToDecibels(a.getRMSLevel(0, 0, N * block / 8)), 1) << " dB, ohne " << String(Decibels::gainToDecibels(c.getRMSLevel(0, 0, N * block / 8)), 1) << " dB, Spitze ohne " << String(c.getMagnitude(0, 0, N * block / 8), 2) << "\n";
    }
    {   // Vorgaben: in einer DAW nicht erreichbar, Ausgaenge 3 und 4 ohne Einschalten still
        GlutkernProcessor p; p.setAmpOut(P::AmpSides, false); check(p.ampOut() == P::AmpOff && ! ampFour(p), "Im Plugin gibt es ihn nicht"); AmpRig r(P::AmpOff, 128); ampFour(r.p); r.start(); auto b = r.go(200); check(b.getMagnitude(2, 0, b.getNumSamples()) == 0 && b.getMagnitude(3, 0, b.getNumSamples()) == 0, "Ausgeschaltet bleiben 3 und 4 still");
        r.p.setAmpOut(P::AmpPair, false); r.p.waitBuilt(); b = r.go(400); check(b.getMagnitude(2, 0, b.getNumSamples()) > 0.01f, "Einschalten im Betrieb"); r.p.engine.muted = true; r.go(40); b = r.go(40); check(b.getMagnitude(2, 0, b.getNumSamples()) == 0, "Stumm gilt fuer beide"); r.p.engine.muted = false;
        r.p.ampLevel->setValue(r.p.ampLevel->convertTo0to1(-40)); r.go(60); b = r.go(100); check(b.getMagnitude(2, 0, b.getNumSamples()) < 0.02f && b.getMagnitude(0, 0, b.getNumSamples()) > 0.02f, "Eigener Pegel"); r.p.setAmpOut(P::AmpOff, false); r.p.waitBuilt(); r.go(60); b = r.go(60); check(b.getMagnitude(2, 0, b.getNumSamples()) == 0, "Ausschalten im Betrieb");
    }
    {   // Loop lief schon vor dem Einschalten: er kommt trotzdem
        AmpRig r(P::AmpOff, 128); ampFour(r.p); r.start(); r.go(400, [&](int k) { if (k == 20 || k == 200) r.p.engine.looper.cmd = Looper::Main; }); r.p.setAmpOut(P::AmpPair, false); r.p.waitBuilt(); r.p.setGlobal(GInGain, -24); r.go(100); auto b = r.go(200); check(! r.p.engine.twinOk && b.getMagnitude(2, 0, b.getNumSamples()) > 0.02f, "Vorhandener Loop kommt am zweiten Ausgang"); r.p.engine.looper.cmd = Looper::Clear; r.go(4); check(r.p.engine.twinOk, "Nach dem Loeschen laufen beide wieder gleich");
    }
    {   // Presets, Szenen, Morph, Umschalten: nie kaputte Werte, der erste Ausgang bleibt bitgleich
        const auto was = library::root(); library::setRoot(models.getParentDirectory()); auto fs = library::presets().findChildFiles(File::findFiles, true, "*.glut"); fs.sort(); int n = 0, bad = 0; double most = 0; String where; const int step = jmax(1, fs.size() / 40);
        AmpRig a(P::AmpOff, 128, false), b(P::AmpPair, 128); ampFour(b.p); a.start(); b.start(); float worst = 0, loud = 0;
        for (int i = 0; i < fs.size(); i += step) { for (auto* r : { &a, &b }) { r->p.loadPreset(fs[i]); r->p.waitBuilt(); r->p.update(); r->start(); } const auto x = a.go(150), y = b.go(150); worst = jmax(worst, ampDiff(x, 0, y, 0), ampDiff(x, 1, y, 1)); for (int k = 0; k < y.getNumSamples(); ++k) if (! std::isfinite(y.getSample(2, k)) || ! std::isfinite(y.getSample(3, k))) ++bad; loud = jmax(loud, y.getMagnitude(2, 0, y.getNumSamples())); most = jmax(most, double(b.p.load) / jmax(1.0e-6, double(a.p.load))); if (ampDiff(x, 0, y, 0) > 0 && where.isEmpty()) where = fs[i].getFileName(); ++n; }
        check(n > 0 && bad == 0 && loud <= 1.0f, "Presets am zweiten Ausgang sauber", String(n) + " Presets, Spitze " + String(loud, 3)); check(worst == 0.0f, "Presets am ersten Ausgang bitgleich", String(worst, 8) + " " + where); library::setRoot(was);
    }
    {   // Preset wechseln im Betrieb: keine Sprünge, Nachklang am zweiten Ausgang
        AmpRig r(P::AmpPair, 128); ampFour(r.p); ampPatch(r.p, 1); r.start(); r.go(300); ampPatch(r.p, 0); bool fin = true; for (int k = 0; k < 6; ++k) { r.p.setScene(k % 3); const auto b = r.go(60); for (int c = 0; c < 4; ++c) for (int i = 0; i < b.getNumSamples(); ++i) fin = fin && std::isfinite(b.getSample(c, i)); r.p.update(); } check(fin, "Umbau im Betrieb");
    }
    {   // Presetwechsel: Hall und Delay der alten Sounds klingen auch ohne Box aus, bei mehreren Wechseln kurz nacheinander
        for (int fast : { 0, 1 }) { AmpRig on(P::AmpPair, 128), bare(P::AmpOff, 128, false); ampFour(on.p); File f[2][3]; const int kinds[] { 1, 2, 0 };
            for (int r = 0; r < 2; ++r) { auto& p = r ? bare.p : on.p; for (int k = 0; k < 3; ++k) { ampPatch(p, kinds[k]); if (r) ampCabs(p, kinds[k]); f[r][k] = library::presets().getChildFile("Nachklang " + String(r) + String(k) + ".glut"); p.savePreset(f[r][k]); } p.loadPreset(f[r][0]); }
            on.start(); bare.start(); float worst = 0, tail = 0; for (int k = 0; k < 4; ++k) { const int blocks = fast && k < 3 ? 30 : 300; const auto x = on.go(blocks), y = bare.go(blocks); worst = jmax(worst, ampDiff(x, 2, y, 0), ampDiff(x, 3, y, 1)); if (k < 3) for (int r = 0; r < 2; ++r) { auto& p = r ? bare.p : on.p; p.loadPreset(f[r][(k + 1) % 3]); p.waitBuilt(); p.update(); } tail = jmax(tail, y.getMagnitude(0, 0, y.getNumSamples())); }
            check(worst < 1.0e-5f && tail > 0.01f, String("Nachklang am zweiten Ausgang wie ohne Box, ") + (fast ? "schnelle Wechsel" : "ruhige Wechsel"), String(worst, 8)); }
    }
    {   // Mehrlast
        for (int kind : { 0, 1, 2 }) { double t[2] {}; for (int m = 0; m < 2; ++m) { AmpRig r(m ? P::AmpPair : P::AmpOff, 128); ampFour(r.p); ampPatch(r.p, kind); r.start(); r.go(200); const auto t0 = Time::getMillisecondCounterHiRes(); r.go(1500); t[m] = (Time::getMillisecondCounterHiRes() - t0) / (1500 * 128 / 48.0) * 100; } std::cout << "     Last " << names[kind] << ": " << String(t[0], 2) << " % ohne, " << String(t[1], 2) << " % mit zweitem Ausgang\n"; }
    }
}
// Bilder: GlutkernTests ausgangbild <Modelle> <Zielordner> <Sprache>
static void ausgangBild(const File& dir, const String& la)
{
    settings::set("sprache", la); lang::set(lang::indexOf(la)); GlutkernProcessor p; p.ampForTest = true; p.prepareToPlay(48000, 128); p.waitBuilt(); std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); auto* ed = dynamic_cast<GlutkernEditor*>(e.get()); auto& v = ed->view(); dir.createDirectory(); check(moreLabels(v.header).contains(T("Zweiter Ausgang …")), "Im Menue Mehr: " + la);
    for (int m = 0; m < 3; ++m) { p.setAmpOut(m, false); v.header.openOut(); v.outPage->count = 0; for (int i = 0; i < 12; ++i) { p.update(); ed->step(); } check(v.outPage->isVisible(), "Seite geht auf: " + la); const auto f = dir.getChildFile("ausgang-" + la + "-" + String(m) + ".png"); f.deleteFile(); FileOutputStream o(f); PNGImageFormat().writeImageToStream(e->createComponentSnapshot(e->getLocalBounds(), true, 1.0f), o); }
    v.header.openSets(); ed->step(); ed->step(); check(! v.outPage->isVisible() && v.sets->isVisible(), "Andere Seite loest sie ab: " + la);
}
