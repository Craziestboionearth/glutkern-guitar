// Gitarre als MIDI-Keyboard, Teil 2: ein eigener MIDI-Anschluss "Glutkern Gitarre", den GarageBand, Logic und andere wie ein angestecktes Keyboard sehen. Nur in der App.
// Der Audio-Thread erkennt die Noten (NotenOhr.h) und legt sie ab, ein eigener Thread verschickt sie. Gehoert zur Buehne, nicht zum Preset: alles liegt in einstellungen.xml.
#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include "Harmonizer.h"
#include "NotenOhr.h"

namespace midiout
{
#ifdef GK_TESTS
constexpr const char* PortName = "Glutkern Test";      // verwechselt sich nicht mit der laufenden App
#else
constexpr const char* PortName = "Glutkern Gitarre";
#endif
class Keyboard : private juce::Thread
{
public:
    Keyboard() : Thread("Glutkern MIDI-Ausgabe") {} ~Keyboard() override { stop(); }
    std::atomic<bool> chords { true }, bend { true }; std::atomic<float> touch { 1 }; std::atomic<int> octave { 0 };      // octave: -2 bis 2
    void load(bool start); void save() const; void reread();                 // load: start schaltet ein, wenn es zuletzt an war
    bool setOn(bool); bool isOn() const { return on; } juce::String error;      // false: der Anschluss liess sich nicht anlegen, error sagt es
    juce::String waiting(bool tunerMutes) const;      // warum gerade keine Toene kommen, leer: alles gut. Nur Nachrichten-Thread
    void guardInput();               // guardInput: Glutkern darf seinem eigenen Anschluss nicht zuhoeren, sonst loesen gespielte Toene Fussschalter-Funktionen aus
    // Audio-Thread. quiet: der Tuner schaltet gerade stumm, nichts spielen
    void prepare(double sr); void listen(const float* di, int n, bool quiet);
    bool playing(int key) const { return (shown[key >> 6].load() >> (key & 63) & 1) != 0; }      // klingende Tasten, schon mit Oktave, fuer die Anzeige
    std::function<void(const juce::MidiMessage&)> tap;      // nur Tests: bekommt dasselbe wie der Anschluss
    bool dry = false;      // nur Tests: kein Anschluss, sonst spielen offene Programme wie GarageBand die Testtoene mit
private:
    void stop(); void run() override; void send(const juce::MidiMessage&); void key(int note, int velocity); void release(); void allOff();
    std::unique_ptr<juce::MidiOutput> port; std::atomic<bool> on { false }, lost { false }; std::atomic<juce::uint32> alive { 0 }, heard { 0 };      // alive: letzter Audioblock, heard: zuletzt Gitarre gehoert
    gk::NoteEar ear; bool was = false; juce::AbstractFifo fifo { 512 }; gk::NoteEar::Event events[512] {}; int sent[128]; bool bent = false; std::atomic<juce::uint64> shown[2] {};      // sent: welche Taste fuer den Ton gedrueckt wurde oder -1, damit ein Oktavwechsel nichts haengen laesst
};
}
