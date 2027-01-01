// Virtuelles Tuning je Preset: gespielt wird in E-Standard, klingen soll Drop D, Drop C# oder Drop C. Der Klang dazu steht in Tiefsaite.h.
#pragma once
#include <juce_core/juce_core.h>

namespace gk
{
struct Tune
{
    static constexpr int Modes = 4, Highest = 12, Unique = 4;      // Unique: bis zu diesem Bund gibt es die Toene nur auf der tiefen Saite
    int mode = 0, limit = Unique; bool chords = true;              // limit: so weit gehoert ein tiefster Ton zur tiefen Saite. chords: Ein-Finger-Powerchords auch darueber
    bool operator== (const Tune&) const = default;
    void tidy() { mode = juce::jlimit(0, Modes - 1, mode); limit = juce::jlimit(int(Unique), int(Highest), limit); }
    static const char* name(int m) { static const char* n[] { "Aus", "Drop D", "Drop C#", "Drop C" }; return n[juce::jlimit(0, Modes - 1, m)]; }
    int all() const { return mode > 0 ? 1 - mode : 0; }            // Halbtoene fuer alle Saiten
    int low() const { return mode > 0 ? -2 : 0; }                  // und fuer die tiefe noch dazu
    juce::ValueTree toTree() const { juce::ValueTree t("Tuning"); t.setProperty("art", mode, nullptr); t.setProperty("bund", limit, nullptr); t.setProperty("griffe", chords, nullptr); return t; }
    static Tune fromTree(const juce::ValueTree& t) { Tune x; if (t.isValid()) { x.mode = t["art"]; x.limit = t.getProperty("bund", int(Unique)); x.chords = t.getProperty("griffe", true); x.tidy(); } return x; }
};
}
