// Uebungsbereich: Metronom, Schlagzeug und Backing-Track. Alles kommt erst nach der ganzen Gitarrenkette dazu und gelangt deshalb nie in Amp, Looper oder Tuner.
// Eigene Einstellungen in uebung.xml, unabhaengig von Presets und vom Projekt der DAW.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Metronom.h"
#include "Drums.h"
#include "Strecker.h"

class Practice
{
public:
    enum Param { MLevel, MMeter, MDivide, MSound, MTrain, MStep, MBars, MTarget, CountIn, DGroove, DKit, DCymbal, DLevel, DFill, DStart, TLevel, TSpeed, TShift, TLoop, NumParams };   // ab TLevel: je Track gemerkt
    enum class State { Empty, Loading, Ready, Failed };
    static constexpr int MaxMinutes = 30, MaxRecent = 12; static constexpr double MinLoop = 0.25;   // Sekunden

    Practice(); ~Practice();
    // ---- Audio-Thread
    void process(float* l, float* r, int n, double bpm, bool followHost, juce::AudioPlayHead*, const gk::LoopClock& = {});
    double loopBar() const { return drumsLead ? click.beatLength() * click.beats : 0; } double untilBar() const { return click.untilBar(); } bool clicking() const { return ticking; } int unit() const { return unitNow; }      // Taktlaenge in Samples, solange das Schlagzeug frei laeuft und dem Looper den Takt gibt; sonst 0
    double cueAt(int n) const;                 // vor process: Stelle im Track in der Mitte des naechsten Blocks, in Sekunden; -1, solange er steht
    // ---- Nachrichten-Thread
    void prepare(double sampleRate);           // Audio steht dabei; der Host darf das aus jedem Thread rufen
    void tick();                               // regelmaessig: raeumt auf und sichert Aenderungen
    void save(); void reread();

    void setMetronome(bool); bool metronomeOn() const { return metro; }
    int beats() const { return click.beats; } int accent(int b) const { return click.accent[b]; } void setAccent(int b, int a) { click.accent[b] = a; }
    gk::Metronome click;

    void setDrums(bool); bool drumsOn() const { return beatOn; } void nextGroove(int by = 1); void fill() { drums.fillWanted = true; }
    int loopBars() const { return loopShown; } double loopTempo() const { return loopBpm; } void setLoopBars(int bars) { loopFixed = bars; }      // Takte des laufenden Loops, 0: keiner. setLoopBars(0): selbst erkennen
    gk::Drums drums;

    void open(const juce::File&); void recall(); void close(); void play(); void pause(); void toggle(); void restart(); void seek(double seconds);
    bool playing() const { return wanted || waiting; } bool counting() const { return countRunning; }      // playing: auch waehrend Einzaehler und Laden
    State state() const { return now; } juce::String error() const { return problem; } juce::File file() const { return current; }
    double position() const { return where; } double length() const { return shownTrack ? shownTrack->seconds() : 0.0; } const gk::Track* track() const { return shownTrack.get(); }
    double loopA() const { return a; } double loopB() const { return b > 0 ? b : length(); } void setLoop(double from, double to); bool wholeTrack() const { return a <= 0 && b <= 0; }
    void load(const juce::File&, const std::array<float, 4>& regler, double from, double to); void withoutTrack();      // Songs: Track mit seinen Reglern ab TLevel; bewusst keiner
    void begin(bool withDrums);                // von vorn. Track und Drums setzen im selben Sample ein, wenn noetig nach dem Laden
    double loopEnd() const { return b; } void keepMeter();      // loopEnd: 0 = bis zum Ende. keepMeter: Groove und Taktart gemeinsam gesetzt, nichts angleichen
    juce::Array<juce::File> recent() const; void forgetRecent();
    static const char* extensions() { return "wav;aif;aiff;mp3;flac;m4a;aac"; }

    juce::RangedAudioParameter* param(int i) const { return p[(size_t) i].get(); } float value(int i) const { return p[(size_t) i]->convertFrom0to1(p[(size_t) i]->getValue()); } void set(int i, float v) { p[(size_t) i]->setValue(p[(size_t) i]->convertTo0to1(v)); }
    std::function<void(juce::int64)> probeStart;    // nur fuer Tests: Sample, an dem der Track nach dem Einzaehlen einsetzt

    static std::shared_ptr<gk::Track> read(const juce::File&, double sampleRate, juce::String& problem, const std::function<bool()>& stop);   // laeuft im Hintergrund

private:
    struct Entry { juce::String path; float v[NumParams] {}; double a = 0, b = 0; };
    void restore(); juce::String text() const; void keep(); Entry* entry(const juce::File&); void apply(const Entry&); void request(); void pushLoop();
    void part(float* l, float* r, int n, gk::Metronome::Set&, const gk::Metronome::Host&); void loadKit(); void tempoFromLoop(const gk::LoopClock&, int n, double bpm, gk::Metronome::Set&, gk::Metronome::Host&); void render(float* l, float* r, int from, int n);

    std::unique_ptr<juce::RangedAudioParameter> p[NumParams]; std::vector<Entry> list; juce::File current; State now = State::Empty; juce::String problem, saved; double a = 0, b = 0, rateSeen = 0; std::atomic<double> sr { 0 }; int ticks = 0;
    std::shared_ptr<gk::Track> shownTrack; std::vector<std::shared_ptr<gk::Track>> alive;      // haelt jeden Track fest, bis der Audio-Thread ihn sicher nicht mehr benutzt
    struct Result { int id = 0; std::shared_ptr<gk::Track> t; juce::String problem; }; juce::CriticalSection resultLock; Result result; std::atomic<int> job { 0 }; double resume = 0; juce::ThreadPool pool { 1 };

    void fitLoop(); void readyDrums(); void launch(bool withDrums); void latch(); bool none = false, waiting = false, waitingDrums = false;      // none: absichtlich kein Track. waiting: startet, sobald er geladen ist
    std::atomic<int> both { 0 }; std::atomic<bool> fromTop { false }; bool beatNow = false, wantNow = false;      // both ungerade: Track und Drums werden gerade zusammen geschaltet. beatNow, wantNow: nur Audio-Thread

    std::vector<std::shared_ptr<const gk::DrumKit>> kits; int kitSeen = -1, grooveSeen = -1, meterSeen = -1; double kitRate = 0;      // geladene Sets bleiben, solange noch Schlaege daraus klingen koennen

    // Verbindung zum Audio-Thread
    std::atomic<bool> beatOn { false }, drumsLead { false }; std::atomic<int> loopShown { 0 }, loopFixed { 0 }; std::atomic<double> loopBpm { 0 };
    std::atomic<bool> metro { false }, wanted { false }, countRunning { false }, prepared { false }; std::atomic<gk::Track*> nextTrack { nullptr }, usedTrack { nullptr }; std::atomic<bool> swap { false }; std::atomic<double> jump { -1 }, where { 0 }; std::atomic<int> loopA2 { 0 }, loopB2 { 0 }, loopTurn { 0 };
    // nur Audio-Thread
    gk::Track* cur = nullptr; gk::Deck deck[2]; int act = 0, blend = 0, blendLen = 480; bool ticking = false; int unitNow = 4; bool metroWas = false, drumWas = false, loopWas = false, wantedWas = false, rolling = false; gk::Loop loop, lastLoop, oldLoop; juce::int64 clock = 0; juce::SmoothedValue<float> level, gate; double pendingJump = -1;
    static constexpr int Chunk = 256; float mix[2][Chunk] {}; int loopLen = 0, loopCount = 0, loopTurns = 0; double loopAt = 0;
};
