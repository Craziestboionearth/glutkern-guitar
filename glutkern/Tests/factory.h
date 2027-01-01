// Factory-Fuzz: Stille bleibt still, leise Toene fallen zugedreht weg, laute Toene uebersteuern, Direktanteil, Abtastraten und Blockgroessen
#pragma once
static AudioBuffer<float> factoryRun(double sr, int block, float fuzz, float direct, double f, float g)
{
    GlutkernProcessor p; p.setGlobal(GAutoLvl, 0); p.setGlobal(GDenoise, 0); p.prepareToPlay(sr, block); empty(p); const int s = p.addBlock(TFuzz, Pre, 0); const float v[] { fuzz, 5, 0, 0, 3, 0, direct, 5 }; for (int i = 0; i < 8; ++i) p.setValue(knobOf(s, i), info(TFuzz).k[(size_t) i].norm(v[i])); p.waitBuilt(); auto b = tones(sr, 2, { f }, g); run(p, b, sr, block); return b;
}
static void factoryTests()
{
    const auto lv = [](const AudioBuffer<float>& b) { const int n = b.getNumSamples(); return Decibels::gainToDecibels(rmsOf(b, n / 2, n / 2), -140.0f); };
    check(lv(factoryRun(48000, 128, 10, 0, 220, 0)) < -90, "Stille bleibt still");
    const float loud = lv(factoryRun(48000, 128, 10, 0, 220, 0.3f)), mid = lv(factoryRun(48000, 128, 10, 0, 220, 0.03f)); check(std::abs(loud - mid) < 2, "Aufgedreht: laut und leise gleich laut", String(loud, 1) + " " + String(mid, 1));
    const float a = lv(factoryRun(48000, 128, 0, 0, 220, 0.3f)), q = lv(factoryRun(48000, 128, 0, 0, 220, 0.005f)); check(a - q > 12, "Zugedreht: leise Toene reissen ab", String(a, 1) + " " + String(q, 1));
    const float d = lv(factoryRun(48000, 128, 10, 100, 220, 0.1f)); check(std::abs(d - (-23.0f)) < 1, "Direkt 100 %: unverzerrt", String(d, 1));
    for (double sr : { 44100.0, 96000.0 }) { const float x = lv(factoryRun(sr, 128, 10, 0, 220, 0.3f)); check(std::abs(x - loud) < 1, "Gleich laut bei " + String(sr, 0) + " Hz", String(x, 1)); }
    for (int bs : { 1, 37, 1024 }) { const float x = lv(factoryRun(48000, bs, 10, 0, 220, 0.3f)); check(std::abs(x - loud) < 0.3f, "Gleich bei Blockgroesse " + String(bs), String(x, 1)); }
    { const auto b = factoryRun(48000, 128, 10, 0, 80, 1.0f); bool ok = true; for (int i = 0; i < b.getNumSamples(); ++i) ok = ok && std::isfinite(b.getSample(0, i)) && std::abs(b.getSample(0, i)) < 4; check(ok, "Volle Aussteuerung bleibt in Grenzen"); }
}
