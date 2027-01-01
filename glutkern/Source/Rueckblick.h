// Riff-Rueckblick: haelt die zuletzt gespielten Minuten der trockenen Gitarre im Arbeitsspeicher. Auf die Platte kommt nur, was gesichert wird.
// Laengere Spielpausen werden uebersprungen, sie verdraengen also nichts.
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <memory>
#include <vector>

class GlutkernProcessor;

namespace raw
{
// Ringspeicher. write() laeuft im Audio-Thread: belegt keinen Speicher und wartet auf niemanden. Alles andere gehoert dem Nachrichten-Thread.
class Memory
{
public:
    void prepare(double rate, double seconds);                  // gleiche Samplerate: der Inhalt bleibt. 0 Sekunden: aus und Speicher frei
    void write(const float* l, const float* r, int channel, int n) noexcept;
    bool on() const { return active; } bool resting() const { return rest; }     // resting: Spielpause, es wird nichts festgehalten
    double sampleRate() const { return rate; } double capacity() const { return rate > 0 ? double(room) / rate : 0; }
    juce::int64 total() const { return count; }                 // so viele Samples wurden bisher festgehalten
    juce::int64 oldest() const { return oldest(count); }
    std::vector<float> copy(juce::int64& from) const;           // from: Zaehlerstand des ersten Samples
    static constexpr double HoldSeconds = 3;                    // so viel Stille bleibt nach jedem Ton stehen
private:
    juce::int64 oldest(juce::int64 end) const { return juce::jmax(first, end - room); } juce::int64 first = 0;      // first: aelter ist nichts da
    std::unique_ptr<std::atomic<float>[]> ring; juce::int64 size = 0, room = 0; double rate = 0;     // size = room + Reserve, damit copy() dem Schreiber nie in die Quere kommt
    std::atomic<juce::int64> count { 0 }; std::atomic<bool> active { false }, inside { false }, rest { true };
    juce::int64 at = 0, quiet = 0; int frameLen = 0; float framePeak = 0, floor = 1;                 // nur Audio-Thread
};

// Ab dieser Stelle gilt: gespielt um diese Zeit, mit diesem Sound
struct Mark { juce::int64 at = 0, time = 0; juce::String sound; std::shared_ptr<const juce::MemoryBlock> state; };
struct Phrase { juce::int64 a = 0, b = 0; };                    // eine zusammenhaengend gespielte Stelle

// Eingefrorener Stand zum Anhoeren und Ausschneiden, aus dem Speicher oder aus einem Take
struct Clip
{
    std::vector<float> x; double rate = 48000; juce::int64 from = 0; std::vector<Mark> marks; juce::File take;      // from: Zaehlerstand von x[0], bei einem Take 0
    std::vector<float> peaks; std::vector<Phrase> phrases; static constexpr int PeakLen = 256;
    void analyse(); juce::int64 length() const { return (juce::int64) x.size(); } double seconds() const { return double(x.size()) / rate; }
    const Mark* markAt(juce::int64 i) const; const Mark* soundOf(juce::int64 a, juce::int64 b) const;     // soundOf: der Sound, der in diesem Stueck am laengsten lief
    juce::int64 timeAt(juce::int64 i) const; float peak(juce::int64 a, juce::int64 b) const;
    std::unique_ptr<juce::AudioFormatReader> reader(const std::shared_ptr<const Clip>& self, juce::int64 a, juce::int64 b) const;
};

class Lookback
{
public:
    explicit Lookback(GlutkernProcessor& pr) : p(pr) {}
    ~Lookback();
    void prepare(double rate); int minutes() const; void setMinutes(int);      // im Plugin ab Werk aus: dort haelt sonst jede Instanz ihren eigenen Speicher
    std::shared_ptr<const Clip> freeze() const; static std::shared_ptr<const Clip> open(const juce::File& take); static constexpr double MaxTake = 20 * 60;
    void save(std::shared_ptr<const Clip>, juce::int64 a, juce::int64 b, const juce::File& folder);       // schreibt im Hintergrund einen neuen Take
    bool saving() const { return pending > 0; }
    struct Result { bool done = false, ok = false; juce::File file; }; Result poll();                     // Ergebnis eines fertigen Sicherns, je Aufruf eines
    Memory memory;
private:
    void watch(); juce::int64 soundKey() const; void mark(juce::int64 at, juce::int64 time);
    GlutkernProcessor& p; std::vector<Mark> marks; juce::int64 seen = 0, key = 0, checked = 0; bool rested = true; double lastRate = 0;
    std::atomic<int> pending { 0 }; juce::CriticalSection lock; std::vector<Result> results; juce::ThreadPool pool { 1 };
};
} // namespace raw
