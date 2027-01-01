// Liest Presets, Baenke und MIDI-Belegung aus BIAS X. Die Originale werden nur gelesen.
#pragma once
#include "Patch.h"

namespace bias
{
juce::File root();                                              // ~/Documents/PositiveGrid/BIAS_X
bool present();
bool convert(const juce::File& dataJson, gk::Patch&, const juce::String& id = {});   // eine einzelne Preset-Datei
juce::String mark(const juce::ValueTree&);                      // Fingerabdruck des Klangs
bool untouched(const juce::File& preset);  // Preset noch genau so, wie es uebernommen wurde?
struct Item { juce::File source; juce::String bank, name, uuid; bool favourite = false; int order = 0; };
std::vector<Item> scan();                                       // alle Presets in Bank-Reihenfolge
juce::File target(const Item&);                                 // Ablage in der eigenen Bibliothek
}
