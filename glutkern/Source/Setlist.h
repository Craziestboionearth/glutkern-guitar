// Setlists fuer Auftritte: Presets und Szenen in fester Reihenfolge. Jede Liste ist eine Datei in ~/Music/Glutkern/Setlists. Nur im Nachrichten-Thread benutzen.
#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include <vector>

class GlutkernProcessor;

class Setlists
{
public:
    // Ein Schritt ist ein Tritt auf den Schalter: ein Preset in einer bestimmten Szene. Mehrere Schritte koennen zu einem Song gehoeren.
    // preset: Pfad unter Presets. bpm 0: Tempo aus dem Preset. part: gehoert zum Song darueber
    // song: Preset, Szene und Tempo kommen aus dieser Datei, siehe Song.h. own: trotzdem eigene Szene und eigenes Tempo. lost: Datei fehlt. extra: Track und Drums, nur zur Anzeige
    struct Step { juce::String title, preset; int scene = 0; double bpm = 0; bool part = false; juce::String song; bool own = false, lost = false; juce::String extra; };
    struct Info { bool there = false; juce::uint32 scenes = 0; juce::String names[8]; int scene = 0; double bpm = 0; juce::int64 stamp = -1; };
    struct Now { juce::String list, title, part, next; int index = -1, count = 0; };      // fuer Anzeigen: Songtitel, Abschnitt im Song, naechster Schritt

    explicit Setlists(GlutkernProcessor&);
    static juce::File dir(); static juce::File fileOf(const juce::String& name); static bool read(const juce::File&, std::vector<Step>&);      // read: ohne die offene Liste anzufassen, auch im Hintergrund

    // ---- Listen
    static juce::StringArray names();
    bool open(const juce::String& name); juce::String create(const juce::String& wish); bool rename(const juce::String& to); juce::String duplicate(); bool trash();
    const juce::String& name() const { return title; } const std::vector<Step>& steps() const { return list; } int size() const { return (int) list.size(); }
    void refresh();                                   // hat eine andere Glutkern-Instanz die Datei geaendert, neu lesen

    // ---- Bearbeiten: jede Aenderung wird sofort gesichert, der laufende Schritt wandert mit
    int add(Step, int before = -1); bool addSong(const juce::String&); static void songMoved(const juce::String& from, const juce::String& to); void songsChanged(); bool addPreset(const juce::File&); bool addCurrent(); void expandScenes(int); void remove(int); void move(int from, int gap); void change(int, const Step&); bool useCurrent(int);
    static void presetMoved(const juce::String& from, const juce::String& to);        // in allen Listen nachziehen

    // ---- Spielen
    bool go(int); void next(int d); void song(int d); void start() { go(0); } void stop() { at = -1; problem.clear(); ++revision; }
    bool running() const { return at >= 0; } int index() const { return at; } Now now() const;
    bool follows() const { return running() && follow; } bool follow = true; void setFollow(bool);     // Preset-Schalter blaettern in der laufenden Setlist

    // ---- Anzeige
    const Info& info(const juce::String& preset) const; juce::String trouble(int) const; juce::String sceneName(const Step&) const; juce::String label(int) const; int songStart(int) const; int songNumber(int) const; juce::String songOf(int) const; double tempoOf(int) const;
    void forget() { cache.clear(); ++revision; }      // ein Preset wurde gesichert: Szenen und Namen neu lesen
    juce::String problem; juce::uint32 revision = 0;

    // ---- Projekt und App-Zustand
    void recall(const juce::String& name, int index);

private:
    static bool resolve(std::vector<Step>&); bool sound(int); int songFrom(int) const;
    static bool write(const juce::File&, const std::vector<Step>&); void save(); static juce::File presetFile(const juce::String&);
    GlutkernProcessor& p; juce::String title; std::vector<Step> list; juce::int64 stamp = 0; int at = -1; bool ownTempo = false; mutable std::map<juce::String, Info> cache;
};
