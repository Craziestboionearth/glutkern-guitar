// Automatische Sicherung: Presets, Setlists, Songs, Gitarren, MIDI-Belegung und Einstellungen landen als Zip-Datei in einem Ordner nach Wahl.
// Gesichert wird nur, wenn sich seit der letzten Sicherung etwas geaendert hat. Modelle und Boxen liegen daneben, jede Datei nur einmal.
// Zugangsdaten (TONE3000-Schluessel, Handy-Kopplung) kommen nie hinein, siehe backup::isPrivate.
#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>
#include <map>
#include <vector>

class GlutkernProcessor;

namespace backup
{
enum Part { Presets, Lists, Guitars, Midi, Settings, NumParts }; enum Kind { Auto, ByHand, Before };      // Before: Stand unmittelbar vor einem Zurueckholen
using Files = std::map<juce::String, juce::MemoryBlock>;                    // Pfad unter Musik/Glutkern, immer mit /
int partOf(const juce::String& path);                                       // -1: gehoert nicht in eine Sicherung
bool isPrivate(const juce::String& setting);                                // bleibt auf diesem Mac
Files collect(const juce::String& knobs);                                   // knobs: allgemeine Regler der App als XML, leer im Plugin
juce::String mark(const Files&);                                            // Kennung des Inhalts, ohne die allgemeinen Regler
juce::File target(const juce::File& dir, juce::Time, int kind); bool parse(const juce::File&, juce::Time&, int& kind);      // nur Dateien mit genau diesem Namensmuster gelten als eigene
bool write(const juce::File& dir, const Files&, int kind, juce::Time, juce::File& made, juce::String& problem);              // schreibt, liest zur Kontrolle zurueck und benennt erst dann um
bool read(const juce::File& zip, Files&, juce::String* markOut = nullptr);
std::vector<juce::File> spare(const std::vector<juce::File>& all, juce::Time now);      // was beim Ausduennen weg darf: 10 neueste, 30 Tage je eine, ein Jahr je Monat eine bleiben. Von Hand gemachte bleiben immer
bool sameDisk(const juce::File& dir);

struct Entry { juce::File file; juce::Time time; int kind = Auto; int presets = -1; };      // presets -1: Datei nicht lesbar
struct Change { int changed = 0, missing = 0; juce::StringArray names; };
struct Diff { juce::File file; bool ok = false; Change part[NumParts]; int models = 0; bool any(int mask, bool missingOnly) const; };      // models: fehlende Modelle und Boxen, die in der Sicherung liegen
}

// Bedienung im Nachrichten-Thread, gelesen und geschrieben wird im Hintergrund
class Backups
{
public:
    enum { Never, Hourly, Daily, Weekly };
    explicit Backups(GlutkernProcessor& pr) : p(pr) {}
    ~Backups() { stop(); }
    void stop(); void tick(); void check() { nextCheck = 0; }
    juce::File folder(); juce::String setFolder(const juce::File&);          // liefert den Grund, wenn der Ordner nicht geht. Volle Ordner bekommen einen Unterordner
    int every(); void setEvery(int); bool models(); void setModels(bool); bool running() { return folder() != juce::File() && every() != Never; }
    void now(int kind = backup::ByHand); void refresh(); void compare(const juce::File&); void restore(const juce::File&, int parts, bool missingOnly);
    struct State { bool busy = false, warning = false; juce::String note; std::vector<backup::Entry> list; backup::Diff diff; juce::uint32 revision = 0; }; State state() const;
    void wait(); juce::Time (*clock)() = &juce::Time::getCurrentTime;        // beides fuer Tests
   #ifdef GK_TESTS
    bool automatic = false, forceKnobs = false;
   #else
    bool automatic = true, forceKnobs = false;
   #endif
private:
    struct Back { bool ready = false; backup::Files files; juce::StringArray presets; int parts = 0, count = 0, failed = 0; };
    void load(); juce::String knobs() const; void say(const juce::String&, bool warning); void list(const juce::File&); void job(std::function<void()>); bool save(const juce::File& dir, const backup::Files&, int kind, bool withModels, bool force, const juce::File& spared = {}); void finish(Back&); backup::Diff diffOf(const juce::File& zip, const juce::File& dir, const juce::String& knobs) const;
    GlutkernProcessor& p; juce::CriticalSection lock; State s; Back back; std::atomic<bool> quit { false }; std::atomic<int> pending { 0 }; std::atomic<juce::int64> looked { 0 };
    bool loaded = false, withModels = true; int often = Hourly; juce::File dir; juce::uint32 nextCheck = 0; juce::ThreadPool pool { 1 };
};
