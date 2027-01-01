// Pedalboards als Bausteine: eine Reihe von Effekten mit ihren Reglern, die sich in jedes Preset einsetzen laesst.
// Jedes liegt als eigene Datei in Musik/Glutkern/Pedalboards. Presets merken sich nicht, woher ein Effekt kam: ein geaendertes Pedalboard aendert kein Preset.
#pragma once
#include "Patch.h"

struct Board
{
    juce::String name; gk::Patch sound;      // alles in Pre, Werte in Szene 1
    const std::vector<int>& row() const { return sound.chain.lane[gk::Pre]; } int size() const { return (int) row().size(); }

    static juce::File dir(); static juce::File fileOf(const juce::String& name); static juce::StringArray names();
    static bool read(const juce::File&, Board&);
    juce::String save(const juce::String& name);      // liefert den tatsaechlichen Namen oder nichts. Ersetzt ein gleichnamiges
    static juce::String legal(const juce::String& name); static bool rename(const juce::String& from, const juce::String& to); static bool trash(const juce::String& name);
};
