// Uebungs-Coach: hoert der trockenen Gitarre zu, waehrend Metronom oder Drums laufen, und misst, wie weit jeder Anschlag vor oder hinter dem Klick liegt.
// Gemessen wird Hand gegen gehoerten Klick: die Wege des Audio-Interfaces hin und zurueck sind herausgerechnet.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>
#include "Metronom.h"

class GlutkernProcessor;

namespace coach
{
// Findet Anschlaege und ihren genauen Anfang. Laeuft im Audio-Thread: kein Speicher, keine Sperren.
class Ear
{
public:
    static constexpr int MaxHits = 16;
    void prepare(double rate);
    int listen(const float* x, int n, int (&at)[MaxHits]);           // Stellen im Block. Negativ: der Anschlag begann schon im vorigen Block
private:
    static constexpr int Size = 8192;                                 // reicht fuer 2 x Back bei 192 kHz
    double sr = 48000; float fast = 0, bed = 0, hfast = 0, hbed = 0, hx = 0, peak = 0, edge[Size] {}; int since = 1 << 28, w = 0; bool armed = true;
};

struct Note { double beat = 0; float msPerBeat = 500; int unit = 4; };    // beat: Stelle in Zaehlzeiten, nur der Bruchteil zaehlt

// Ergebnis eines Durchgangs. Abweichungen in Millisekunden, negativ = vor dem Klick
struct Result
{
    int notes = 0, used = 0, raster = 1, unit = 4;                    // used: ohne Toene, die auf keinen Schlag des Rasters gehoeren
    float bias = 0, spread = 0, tight = 0, bpm = 0; std::vector<float> dev; std::vector<char> off;      // tight: Anteil genau getroffener Toene, 0 bis 1. dev, off: je Ton
};
constexpr float TightMs = 20, OnMs = 5;                               // genau getroffen; im Schnitt genau auf dem Klick
constexpr int MinNotes = 16;                                          // so viele Toene braucht ein Durchgang fuer den Verlauf

Result analyse(const std::vector<Note>&, int choice);                 // choice: 0 Raster selbst erkennen, 1 Viertel, 2 Achtel, 3 Triolen, 4 Sechzehntel
juce::String rasterName(int perBeat, int unit);

struct Run { juce::int64 time = 0; float seconds = 0, bpm = 0, bias = 0, spread = 0, tight = 0; int notes = 0; };
struct Bucket { juce::int64 from = 0; int notes = 0, runs = 0; float seconds = 0, bias = 0, spread = 0, tight = 0; };      // Tag oder Woche, nach Toenen gewichtet
std::vector<Bucket> buckets(const std::vector<Run>&, bool weeks, int count, juce::int64 now, float bpmFrom = 0, float bpmTo = 1000);      // letzter Eintrag: heute oder diese Woche

class Coach
{
public:
    explicit Coach(GlutkernProcessor&); ~Coach();
    // ---- Audio-Thread
    void listen(const float* x, int n, bool counts);                  // vor der Kette. counts false: gerade nicht werten (Tuner, stumm, Wiedergabe eines Takes)
    void after(const gk::Metronome&, bool running, int unit, int n);   // nach dem Metronom, derselbe Block
    // ---- Nachrichten-Thread
    void prepare(double rate); void tick(double now); void tick() { tick(juce::Time::getMillisecondCounterHiRes() * 0.001); }
    const Result& result() const { return res; } bool live() const { return active; } juce::uint32 changes() const { return serial; }      // Ergebnis des laufenden oder des letzten Durchgangs
    bool saves() const; bool keeping() const { return keep; } void setKeeping(bool); bool keepForTest = false;      // saves: im Plugin nie, dort ist die Latenz unbekannt
    double deviceMs() const { return latency; } bool deviceKnown() const { return latency >= 0; } void setDeviceMs(double ms) { latency = ms; }      // -1: unbekannt
    const std::vector<Run>& runs(); void removeLast(); void clear();
    juce::RangedAudioParameter* param(int i) const { return p[i].get(); } enum { Raster, Adjust }; float value(int i) const { return p[i]->convertFrom0to1(p[i]->getValue()); } void set(int i, float v) { p[i]->setValue(p[i]->convertTo0to1(v)); }
    static juce::File file(); void reread(bool settingsToo);          // nach dem Zurueckholen einer Sicherung
    static juce::String joined(const juce::String& mine, const juce::String& theirs);      // mine und dazu die Durchgaenge aus theirs, die dort fehlen
private:
    void finish(); void remember(); void load();
    GlutkernProcessor& pr; std::unique_ptr<juce::RangedAudioParameter> p[2]; juce::String remembered;
    std::vector<Note> notes; Result res; bool active = false, keep = true; double firstAt = 0, lastAt = 0, stoppedAt = 0, polled = -10; juce::uint32 serial = 0; int choice = 0;
    std::vector<Run> list; juce::Time loaded; juce::int64 loadedSize = -1;
    // Verbindung der Threads
    std::atomic<double> latency { -1 }; std::atomic<bool> running { false }; static constexpr int Room = 256; juce::AbstractFifo fifo { Room }; Note box[Room];
    // nur Audio-Thread
    Ear ear; double sr = 48000; int hits[Ear::MaxHits] {}, count = 0; juce::int64 ran = 0;
};
} // namespace coach
