// Auftritts-Check: prueft vor dem Gig Interface, Fussschalter, Stream Deck, Setlist und Pegel. Liest nur, aendert nie Presets, Setlists oder Einstellungen.
// Hier steht, was geprueft wird und wie es bewertet wird; die Seite dazu ist AuftrittView.h.
#pragma once
#include "PluginProcessor.h"

namespace auftritt
{
enum Grade { Good, Open, Hint, Bad, Busy };      // Open: laesst sich nicht feststellen. Busy: laeuft noch. Good bis Bad: das Schlimmere ist groesser
struct Line { Grade grade = Busy; juce::String text; juce::StringArray more; };
juce::String fill(const juce::String& text, std::initializer_list<juce::String> parts);      // setzt %1, %2 ... ein

// ---- Audiogeraet und MIDI-Eingaenge, so wie die App sie gerade offen hat
struct Port { juce::String name; bool there = false, on = false; };      // there: jetzt verbunden. on: in Glutkern eingeschaltet
struct Device
{
    bool app = false, open = false, muted = false, builtIn = false, builtOut = false, running = false;      // app false: Plugin, dort gehoert das Interface der DAW. running: es kommen Audiobloecke
    juce::String in, out; double rate = 0, ms = 0; int buffer = 0, ins = 0, outs = 0, dropouts = 0;       // ms: hin und zurueck, laut Treiber und Kette. dropouts: seit das Geraet offen ist
    std::vector<Port> ports; bool deck = false;                                                           // deck: das Stream-Deck-Plugin haelt die Verbindung
};
Device device(GlutkernProcessor&); void settings();                       // settings: oeffnet die Audio-Einstellungen der App
bool builtIn(const juce::String& device, bool input);                     // AuftrittGeraet.cpp
bool isDeck(const juce::String& port); bool isFoot(const juce::String& port);

Line judgeInterface(const Device&, int newDropouts);
struct Pressed { bool any = false, unknown = false; };                    // any: ein Druck mit Belegung kam an. unknown: einer ohne
Line judgeFeet(const Device&, int maps, Pressed); Line judgeDeck(const Device&, Pressed);
juce::String meaning(const GlutkernProcessor&, int kind, int num, int chan);      // was dieser Schalter im jetzigen Preset ausloest, leer: nichts

// ---- MIDI-Geraete mithoeren (nur App): nur so ist bekannt, von welchem Geraet ein Druck kam
struct Ear : juce::MidiInputCallback
{
    ~Ear() override { listen(false); } bool listen(bool); void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage&) override;
    struct Heard { juce::String device; midi::Last m; }; std::vector<Heard> take(); bool on = false; private: juce::CriticalSection lock; std::vector<Heard> list;
};
bool decode(const juce::MidiMessage&, midi::Last&);

// ---- Setlist: laeuft im Hintergrund, liest jedes Preset, Modell, jeden Impuls und Track einmal
struct Scan { Line set, loud; };
Scan scan(GlutkernProcessor&, const juce::String& list, const std::function<bool()>& stop);
struct Loud { int step = 0; juce::String name; float db = 0; bool known = false; }; Line judgeLoudness(const std::vector<Loud>&, bool measuring);      // measuring: Auto-Pegel ist an, Fehlendes wird nachgemessen

// ---- Pegel: ein paar Sekunden zuhoeren
class Meter
{
public:
    static constexpr double Need = 4, Patience = 25; static constexpr float Quiet = -50, Low = -30, High = -3, Clip = -0.1f, Hard = 3;      // Sekunden, dBFS. Hard: so weit darf der Begrenzer eingreifen
    void feed(double seconds, float in, float chain, float out);           // Spitzen: Eingang am Interface, Kette hinter dem Begrenzer, alles zusammen
    bool done() const { return heard >= Need || waited >= Patience; } float progress() const { return float(juce::jlimit(0.0, 1.0, heard / Need)); } Line line(bool silent) const;      // silent: Stumm oder Tuner schaltet den Ausgang ab
    double heard = 0, waited = 0; float in = 0, over = 0, out = 0, nowIn = 0, nowOut = 0;
};
Line join(const Line&, const Line&); Line verdict(const Line*, int n);
}
