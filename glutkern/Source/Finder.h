// Sound-Finder: zwei gleich laute Varianten hoeren, die bessere waehlen, bis der Klang passt. Amp und Box kommen aus einer Karte (FinderKarte.h),
// danach verschieben sich Zerre, Klangfarbe, Hall und Echo. Der geladene Sound bleibt dabei unberuehrt (GlutkernProcessor::hearFound).
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Patch.h"
#include "Suche.h"

class GlutkernProcessor;

class SoundFinder
{
public:
    enum Stage { Idle, Amp, Box, Fine, Done };
    enum Free { FreeAmp = 1, FreeGain = 2, FreeTone = 4, FreeRoom = 8, FreeAll = 15 };      // was sich aendern darf. FreeAmp: Amp und Box
    enum Side { A, B, Own, None };                                                          // Own: am Ende der Sound von vorher
    static constexpr int MostAmp = 7, MostBox = 4, MostFine = 14, LeastFine = 6;

    explicit SoundFinder(GlutkernProcessor&); ~SoundFinder(); void tick();                  // Nachrichten-Thread
    int possible(bool scratch) const;                                                       // welche Freiheiten der jetzige Sound hergibt
    bool start(bool scratch, int free); void reset();                                       // reset: Suche verwerfen, eigener Sound zurueck
    bool active() const { return at.stage != Idle; } Stage stage() const { return at.stage; } bool ready() const { return at.stage != Idle && loaded == wanted; } bool stale() const;      // stale: der geladene Sound ist inzwischen ein anderer
    int asked() const { return int(past.size()); } int mostLeft() const; bool stageUsed(Stage) const; bool fromScratch() const { return scratch; }

    void hear(Side); Side hearing() const; void pause(); void flip();                       // pause: eigener Sound klingt wieder, die Suche bleibt stehen. flip: die andere Seite
    void answer(int); void take(); bool canGoBack() const { return ! past.empty(); } void back(); void finish(); void more();      // answer: suche::Answer. take: die klingende Seite ist besser
    juce::StringArray changes() const;                                                      // was am Fund anders ist
    void quit() { ++job; } void adopt();                                                                           // Fund in den geladenen Sound uebernehmen, Rueckgaengig holt den alten zurueck. Keine Datei wird geschrieben
    const gk::Patch& found() const { return sound[A]; }

    struct Axis { const char* name; int free; std::vector<std::pair<int, float>> knob; int block = -1; };      // knob: gk::Val und Schritt je Einheit. block: geht mit an und aus
    static bool pool(int type, int voice);                                                  // Akustik- und Bassstimmen bleiben aussen vor

private:
    struct Option { int amp = -1, box = -1; suche::Point x {}; bool operator==(const Option&) const = default; };
    struct State { Stage stage = Idle; suche::Guess guess; std::vector<int> tried; int round = 0; Option best, a, b; };
    void enter(Stage); void next(); void prepare(); void place(const Option&, gk::Patch&) const; void axes(); void limits(suche::Point&, suche::Point&) const; const std::vector<int>& voices(Stage) const; std::vector<suche::Point> spots(Stage) const; int slotOf(int type) const;
    GlutkernProcessor& p; State at; std::vector<State> past; bool scratch = false; int free = FreeAll, scene = 0; gk::Patch base, own; gk::Patch sound[2]; std::vector<Axis> axis; std::vector<int> amps, boxes; Side side = None, wish = None; juce::uint32 lastRound = 0;
    struct Batch { int id = 0, session = 0; float ref = 0; gk::Patch a, b, base, own; }; juce::CriticalSection lock; std::unique_ptr<Batch> made; std::atomic<int> job { 0 }; int wanted = 0, loaded = 0, session = 0; float ref = 0; struct Known { int session = 0; float trim[gk::NumScenes] {}, ref = 0; } known; juce::ThreadPool pool_ { 1 };      // known: nur im Rechen-Thread, Lautheit des Ausgangspunkts. ref: Ausgleich des eigenen Sounds
};
