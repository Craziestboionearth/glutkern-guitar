// Songs: Preset, Szene, Tempo, Backing-Track, Drums und Notizen unter einem Namen. Jeder Song ist eine Datei in ~/Music/Glutkern/Songs.
// Setlists verweisen auf Songs ueber den Namen, siehe Setlist.h. Nur im Nachrichten-Thread benutzen; read und write sind frei davon.
#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <functional>
#include "Wechsel.h"

class GlutkernProcessor;

class Songs
{
public:
    static constexpr int NumTrack = 4, NumBeat = 8;      // Regler des Tracks und von Metronom und Drums, siehe Song.cpp
    struct Song
    {
        juce::String preset; int scene = 0; double bpm = 0;                              // preset: Pfad unter Presets. scene: hier faengt der Song an. bpm 0: Tempo bleibt
        juce::File track; std::array<float, NumTrack> t {}; double a = 0, b = 0;         // a, b: Schleife in Sekunden, b 0 = Ende
        bool drums = false; std::array<float, NumBeat> d {};                             // drums: starten mit dem Song
        std::vector<gk::Cue> cues; bool autoCue = true;                                  // Wechsel von Szene und Solo-Boost, nach Zeit geordnet. autoCue: schalten von selbst
        bool autoplay = false; juce::String notes;                                       // autoplay: laeuft beim Laden gleich los
    };

    explicit Songs(GlutkernProcessor& pr) : p(pr) {}
    static juce::File dir(); static juce::File fileOf(const juce::String& name); static juce::StringArray names();
    static bool read(const juce::File&, Song&); static bool write(const juce::File&, const Song&); static juce::String about(const Song&);      // about: Track und Drums in einer Zeile

    // ---- Verwalten
    juce::String create(const juce::String& wish);       // aus dem, was gerade eingestellt ist. Leer: ging nicht, siehe problem
    bool update();                                       // Eingestelltes in den geladenen Song uebernehmen. Startszene, Notizen und Schalter bleiben
    bool edit(const juce::String& name, const std::function<void(Song&)>&); bool rename(const juce::String& to); juce::String duplicate(); bool trash(); void setTrack(const juce::File&);
    static void presetMoved(const juce::String& from, const juce::String& to); void reread();
    bool setCues(std::vector<gk::Cue>); juce::String cueName(const gk::Cue&) const; bool cuesFit() const;      // cuesFit: der geladene Track gehoert zum Song, Wechsel lassen sich setzen
    bool differs() const;                                // Tempo, Preset, Track oder Drums stehen anders als im Song

    // ---- Spielen
    bool load(const juce::String& name);                 // alles auf einmal
    bool follow(const juce::String& name);               // aus der Setlist: Preset und Szene hat sie schon geladen
    void leave();                                        // die Setlist ist bei etwas anderem: Track und Drums des Songs enden
    void start(); void stop(); void toggle() { if (active) stop(); else start(); } bool playing() const { return active; } void tick();
    const juce::String& name() const { return cur; } const Song& song() const { return now; } juce::String trouble() const; void recall(const juce::String& name);
    gk::CuePlan plan() const;                            // was der Audio-Thread schalten soll; leer, solange Preset oder Track nicht zum Song passen
    juce::String problem; juce::uint32 revision = 0;

private:
    void capture(Song&) const; void equip(); bool take(const juce::String&);
    GlutkernProcessor& p; juce::String cur; Song now; bool active = false, withTrack = false, failed = false;
};
