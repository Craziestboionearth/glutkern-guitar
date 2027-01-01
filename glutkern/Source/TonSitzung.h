// Ablauf des Tone-Match: Aufnahme laden, Stelle und Kanal waehlen, eigenen Klang beim Spielen messen, Profil anlegen.
// Gehoert zum Prozessor, damit eine Messung weiterlaeuft, wenn das Fenster zugeht.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "TonMatch.h"
#include "Strecker.h"

class GlutkernProcessor;
namespace gk { struct Block; struct MatchBlock; }

class ToneMatch
{
public:
    enum Channel { Both, Mid, Side, OnlyLeft, OnlyRight, NumChannels };        // Side: L minus R, loescht alles aus der Mitte (Gesang, Bass, Kick)
    enum class State { Empty, Loading, Ready, Failed };
    static constexpr double MinRegion = 2, Wanted = 20, Least = 4;             // Sekunden: kuerzeste Stelle, volle Messung, frueheste Auswertung

    explicit ToneMatch(GlutkernProcessor&); ~ToneMatch();
    void mix(float* l, float* r, int n);        // Audio-Thread: Vorhoeren, nach der ganzen Kette
    void tick();                                // Nachrichten-Thread

    // ---- Aufnahme
    void load(const juce::File&); State state() const { return now; } juce::String error() const { return problem; } juce::File file() const { return source; } const gk::Track* track() const { return song.get(); }
    double length() const { return song ? song->seconds() : 0; } double from() const { return a; } double to() const { return b; } void setRegion(double, double); int channel() const { return chan; } void setChannel(int);
    bool haveTarget() const { return targetOk; } bool measuring() const { return dueAt > 0 || running > 0; } bool silent() const { return empty; }        // silent: an der Stelle klingt nichts, etwa Seiten einer Mono-Datei
    void preview(bool); bool previewing() const { return play; } double position() const { return where; }

    // ---- eigener Klang
    bool listen(int slot); void finish(); void cancel(); int listeningTo() const { return slot; } double heard() const { return secs; } bool enough() const { return secs >= Least; } bool quiet() const { return slot >= 0 && still > 100; }
    bool canApply(int slot) const; juce::File apply(int slot);
    const gk::ToneProfile& stored(int slot) const;          // Profil, das im Baustein steckt
    struct View { bool target = false, own = false; gk::Tone t {}, o {}; }; View view(int slot) const;
    int misplaced(int slot) const;                          // Baustein, der den Klang hinter dem Abgleich noch stark formt, oder -1

    static bool analyse(const gk::Track&, double from, double to, int channel, gk::Tone&, const std::function<bool()>& stop);

private:
    std::shared_ptr<gk::MatchBlock> blockOf(int slot) const; bool ownFor(int s) const { return ownSlot == s; } void drop(); juce::String place() const;
    GlutkernProcessor& p; State now = State::Empty; juce::String problem; juce::File source; std::shared_ptr<gk::Track> song; double a = 0, b = 0, rate = 0, dueAt = 0; int chan = Both; gk::Tone target {}; bool targetOk = false, empty = false;
    struct Loaded { int id = 0; std::shared_ptr<gk::Track> t; juce::String problem; }; struct Measured { int id = 0; bool ok = false; gk::Tone t {}; }; juce::CriticalSection lock; Loaded loaded; Measured measured; std::atomic<int> loadId { 0 }, measureId { 0 }; int running = 0; bool keepRegion = false; juce::ThreadPool pool { 1 };
    int slot = -1, ownSlot = -1, still = 0, ticks = 0; double secs = 0; std::shared_ptr<gk::MatchBlock> tapped; gk::ToneMeter meter; gk::Tone own {}, liveOwn {}; bool liveOk = false; juce::String home; std::vector<float> buffer;
    mutable juce::File cachedFile; mutable juce::Time cachedTime; mutable gk::ToneProfile cached;
    // Verbindung zum Audio-Thread
    std::atomic<gk::Track*> deck { nullptr }; std::atomic<bool> play { false }; std::atomic<int> ra { 0 }, rb { 0 }, rc { 0 }; std::atomic<juce::uint32> beat { 0 }; std::atomic<double> where { 0 }; int head = 0; float gain = 0;
    struct Old { std::shared_ptr<gk::Track> t; juce::uint32 at; }; std::vector<Old> old;
};
