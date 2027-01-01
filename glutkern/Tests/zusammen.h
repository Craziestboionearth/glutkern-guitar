// Alle neuen Bausteine der Runde 6 im ganzen Programm: speichern und laden, Presetwechsel ohne Knacken, Stille danach, kleine Puffer, zweiter Ausgang, kaputte Eingangswerte, bewegte Regler.
#pragma once
static void zusammenTests()
{
    const int types[] { TTalk, TSynth, TSustain, TGlitch, TSlice, TKill, TFilt, TSwell, TCrush, TTape, TCloud }; const auto nameOf = [](int t) { return String(info(t).id); };
    const auto file = [](const String& n) { return library::presets().getChildFile("Zusammen").getChildFile(n + ".glut"); };
    const auto open = [](GlutkernProcessor& p, double sr, int bl) { p.setGlobal(GAutoLvl, 0); p.setGlobal(GDenoise, 0); p.prepareToPlay(sr, bl); };
    const auto load = [&](GlutkernProcessor& p, const String& n) { const bool ok = p.loadPreset(file(n)); p.waitBuilt(); p.update(); return ok; };
    const auto jumpOf = [](const AudioBuffer<float>& b) { float j = 0; for (int i = 1; i < b.getNumSamples(); ++i) j = jmax(j, std::abs(b.getSample(0, i) - b.getSample(0, i - 1))); return j; };
    const auto sane = [](const AudioBuffer<float>& b) { float m = 0; for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) { const float x = b.getSample(c, i); if (! std::isfinite(x)) return 99.0f; m = jmax(m, std::abs(x)); } return m; };

    // Nummern der Typen: sie stecken in den MIDI-Zielen und duerfen sich nie verschieben
    check(TSynth == 27 && TSustain == 28 && TGlitch == 29 && TSlice == 30 && TKill == 31 && TFilt == 32 && TSwell == 33 && TCrush == 34 && TTape == 35 && TCloud == 36, "Typnummern stehen fest");

    { GlutkernProcessor p; open(p, 48000, 128); empty(p); p.addBlock(TEq, Pre, 0); p.savePreset(file("Trocken")); }
    Random rn(3); String bad; for (int t : types)      // jeder Regler verstellt, sichern, laden, als DAW-Zustand ebenso
    {
        GlutkernProcessor p; open(p, 48000, 128); empty(p); const int s = p.addBlock(t, Pre, 0); p.setValue(onOf(s), 1); std::vector<float> want; for (size_t k = 0; k < info(t).k.size(); ++k) { const auto& q = info(t).k[k]; p.setValue(knobOf(s, (int) k), q.norm(q.value(rn.nextFloat()))); } for (size_t k = 0; k < info(t).k.size(); ++k) want.push_back(info(t).k[k].value(p.valueNow(knobOf(s, (int) k)))); p.savePreset(file("R " + nameOf(t))); MemoryBlock st; p.getStateInformation(st);
        const auto same = [&](GlutkernProcessor& q) { int z = -1; for (int i = 0; i < NumSlots; ++i) if (q.chain().slot[i].type == t) z = i; if (z < 0) return false; for (size_t k = 0; k < want.size(); ++k) if (std::abs(info(t).k[k].value(q.valueNow(knobOf(z, (int) k))) - want[k]) > 0.002f * (info(t).k[k].hi - info(t).k[k].lo)) return false; return true; };
        GlutkernProcessor a, b; open(a, 48000, 128); if (! load(a, "R " + nameOf(t)) || ! same(a)) bad << nameOf(t) << " (Preset) "; b.setStateInformation(st.getData(), (int) st.getSize()); b.waitBuilt(); if (! same(b)) bad << nameOf(t) << " (DAW) ";
    }
    check(bad.isEmpty(), "Alle Regler der neuen Bausteine ueberstehen Preset und DAW-Projekt", bad);

    String wild, loud, late; for (int t : types) for (auto [sr, bl] : { std::pair<double, int> { 44100, 16 }, { 48000, 128 }, { 96000, 32 } })
    {
        GlutkernProcessor w; open(w, sr, bl); empty(w); const int s = w.addBlock(t, Pre, 0); w.setValue(onOf(s), 1); w.savePreset(file("W " + nameOf(t)));
        GlutkernProcessor p; open(p, sr, bl); load(p, "W " + nameOf(t)); auto x = pluck(sr, 1.0); x.applyGain(0.5f); const float in = jumpOf(x); run(p, x, sr, bl); const float top = sane(x); if (top > 1.5f) loud << nameOf(t) << " " << String(top, 2) << "  ";
        load(p, "Trocken"); AudioBuffer<float> y(2, int(0.3 * sr)); y.clear(); run(p, y, sr, bl); const float j = jumpOf(y); if (j > jmax(0.12f, 2 * in)) wild << nameOf(t) << " " << String(sr / 1000, 1) << " " << String(j, 3) << "  ";
        AudioBuffer<float> z(2, int((t == TCloud ? 20 : 4) * sr)); z.clear(); run(p, z, sr, bl, false, [&](int k) { if (k % 64 == 0) p.update(); }); if (rmsOf(z, z.getNumSamples() - int(sr / 2), int(sr / 2)) > 3e-5f) late << nameOf(t) << "  ";
    }
    check(wild.isEmpty(), "Presetwechsel aus jedem neuen Baustein ohne Knacken", wild); check(loud.isEmpty(), "Kein neuer Baustein schiesst ueber", loud); check(late.isEmpty(), "Nach dem Wechsel wird es still", late);

    {   // alle auf einmal, Regler bewegt, Eingang mit kaputten Werten, mit zweitem Ausgang
        for (int bl : { 16, 64, 512 }) { AmpRig r(GlutkernProcessor::AmpPair, bl); empty(r.p); int at = 0; for (int t : types) { const int s = r.p.addBlock(t, Pre, at++); r.p.setValue(onOf(s), t == TKill ? 0.0f : 1.0f); } r.p.addBlock(TTube, Pre, at++); r.p.addBlock(TCab, Pre, at++); r.start(); Random q(bl); auto b = r.go(48000 * 3 / bl, [&](int k) { if (k % 20 == 0) { const int s = q.nextInt(11), n = (int) info(r.p.chain().slot[s].type).k.size(); if (r.p.chain().slot[s].type >= 0) r.p.setValue(knobOf(s, q.nextInt(n)), q.nextFloat()); } });
            const float a = sane(b); check(a < 4 && a > 0, "Alle elf hintereinander, Puffer " + String(bl) + ", beide Ausgaenge", String(a, 2)); }
        GlutkernProcessor p; open(p, 48000, 64); empty(p); int at = 0; for (int t : types) { const int s = p.addBlock(t, Pre, at++); p.setValue(onOf(s), t == TKill ? 0.0f : 1.0f); } p.waitBuilt(); auto x = pluck(48000, 1); for (int i = 9000; i < 9020; ++i) { x.setSample(0, i, std::numeric_limits<float>::quiet_NaN()); x.setSample(1, i, std::numeric_limits<float>::infinity()); } run(p, x, 48000, 64); check(sane(x) < 4, "Kaputte Werte am Eingang stecken keinen an", String(sane(x), 2)); auto y = pluck(48000, 1); run(p, y, 48000, 64); check(sane(y) < 4 && rmsOf(y, 0, 48000) > 1e-4f, "und danach klingt es weiter");
    }
    {   // alte Zuordnungen: die Nummer eines Bausteinreglers bleibt, auch fuer die neuen Regler 9 bis 12
        GlutkernProcessor p; open(p, 48000, 128); empty(p); const int s = p.addBlock(TSynth, Pre, 0), d = p.addBlock(TDelay, Pre, 1); bool ok = p.targetForValue(knobOf(s, 11)) == midi::blockTarget(TSynth, 0, 12) && p.targetForValue(knobOf(d, 2)) == midi::blockTarget(TDelay, 0, 3); check(ok && midi::blockTarget(TDelay, 0, 3) == midi::BlockTarget + TDelay * 20 + 3, "MIDI-Ziele der Regler stehen fest"); }
    library::presets().getChildFile("Zusammen").deleteRecursively();
}
