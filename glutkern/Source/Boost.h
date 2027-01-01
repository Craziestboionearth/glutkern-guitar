// Solo-Boost: hebt Pegel und Mitten an und nimmt etwas Bass weg, vor oder nach dem Amp. Ein- und Ausblenden laeuft im Audio-Thread.
#pragma once
#include "Dsp.h"

namespace gk
{
enum BoostKnob { BoostDb, BoostMid, BoostBass, BoostPlace, BoostHall, BoostFade, NumBoost };
struct BoostSet { bool on = false; float v[NumBoost] { 4, 3, -2, 1, 3, 60 }; bool before() const { return v[BoostPlace] < 0.5f; } };      // Grundwerte wie in GlutkernProcessor::layout()

struct Boost
{
    double sr = 48000; Biquad mid[2], bass[2]; juce::SmoothedValue<float> gain; float pos = 0, setMid = 0, setBass = 0;      // pos: 0 aus, 1 ganz da
    void prepare(double s) { sr = s; gain.reset(s, 0.02); pos = 0; setMid = setBass = 1000; }
    static float shape(float x) { return x * x * (3 - 2 * x); }
    float amount() const { return shape(pos); }
    void run(float* l, float* r, int n, bool on, const BoostSet& s)      // r: nullptr, solange der Weg einkanalig ist
    {
        if (! on && pos <= 0) return;
        if (pos <= 0) { for (int c = 0; c < 2; ++c) { mid[c].reset(); bass[c].reset(); } gain.setCurrentAndTargetValue(db(s.v[BoostDb])); }
        if (setMid != s.v[BoostMid] || setBass != s.v[BoostBass]) { setMid = s.v[BoostMid]; setBass = s.v[BoostBass]; for (int c = 0; c < 2; ++c) { mid[c].set(Biquad::Peak, sr, 900, 0.7, setMid); bass[c].set(Biquad::LowShelf, sr, 160, 0.707, setBass); } }
        gain.setTargetValue(db(s.v[BoostDb])); const float step = float(1 / (sr * std::max(0.005, s.v[BoostFade] * 0.001))) * (on ? 1.0f : -1.0f);
        for (int i = 0; i < n; ++i)
        {
            pos = juce::jlimit(0.0f, 1.0f, pos + step); const float w = shape(pos), g = gain.getNextValue(); l[i] += w * (bass[0].tick(mid[0].tick(l[i])) * g - l[i]);
            const float x = r ? r[i] : 0; const float y = bass[1].tick(mid[1].tick(x)) * g; if (r) r[i] += w * (y - x);
        }
    }
};
} // namespace gk
