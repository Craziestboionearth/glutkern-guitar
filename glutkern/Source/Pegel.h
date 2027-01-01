// Ausgleichswerte fuer gleich laute Presets, getrennt von den Presets in Musik/Glutkern/pegel.txt. Presets und Verlauf bleiben unberuehrt.
// Schluessel ist der Klang einer Szene, nicht der Dateiname: Umbenennen und Kopieren brauchen keine neue Messung, jede Aenderung am Klang schon.
#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include <map>
#include <mutex>
#include "Patch.h"

namespace pegel
{
constexpr int Stand = 1;            // erhoehen, wenn Bausteine anders laut klingen oder sich die Messung aendert: dann wird alles neu gemessen
constexpr float Ziel = -19.2f;      // so laut (LUFS) soll jede Szene mit dem Bezugssignal sein. Der Wert haelt die mittlere Lautstaerke der Bibliothek dort, wo sie vorher war.

using Finder = std::function<juce::File(const juce::String& file, int type)>;
juce::int64 key(const gk::Patch&, int scene, bool eco, float inDb, const Finder&);      // Szenen-Pegel, Gates und Volume-Pedale zaehlen nicht

class Buch
{
public:
    bool find(juce::int64 key, float& trim);
    void put(juce::int64 key, float trim);
    void save(const std::vector<juce::int64>* used = nullptr);      // fuehrt mit dem zusammen, was andere Instanzen geschrieben haben. used: wird die Datei gross, bleibt nur das
    static juce::File file();
private:
    void refresh(); std::mutex m; std::map<juce::int64, float> all; juce::File seen; juce::int64 stamp = -1, size = -1; bool changed = false;
};
}
