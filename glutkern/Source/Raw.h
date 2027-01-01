// Raw-Aufnahme: die trockene Gitarre auf die Platte schreiben, spaeter durch den aktuellen Sound schicken und exportieren.
// Regel fuer alles hier: der Audio-Thread belegt keinen Speicher, wartet auf niemanden und fasst keine Datei an.
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <vector>
#include "Rueckblick.h"

class GlutkernProcessor;

namespace raw
{
// WAV mit 32 Bit Gleitkomma. Der Kopf stimmt nach jedem Anhaengen: ein Absturz kostet nur, was noch nicht geschrieben war.
class WavFile
{
public:
    static constexpr int HeadSize = 94;
    ~WavFile() { close(); }
    bool create(const juce::File&, int channels, int rate);     // scheitert, wenn es die Datei schon gibt
    bool append(const float* interleaved, int frames);          // false: Platte voll oder weg, das Geschriebene bleibt gueltig
    bool truncate(juce::int64 frames);
    bool writeHead();
    void sync(); void close();
    bool isOpen() const { return fd >= 0; }
    juce::int64 frames() const { return bytes / (4 * chans); }
    int error() const { return err; }
    juce::int64 bytes = 0;                                      // offen fuer den Test mit Dateien ueber 4 GB
    int fd = -1;
private:
    int chans = 1, sr = 48000, err = 0;
};
bool isBeingRecorded(const juce::File&);                        // auch von einer anderen Instanz oder einem anderen Programm

// Liest einen Take stueckweise, mono und in der gewuenschten Samplerate. Jede Stelle ist direkt anspringbar.
class TakeSource
{
public:
    bool open(const juce::File&, double outRate); bool open(std::unique_ptr<juce::AudioFormatReader>, double outRate);
    bool read(juce::int64 pos, float* d, int n);                // hinter dem Ende: Stille
    juce::int64 length() const { return outLen; }
    static constexpr double EdgeSeconds = 0.002;                // kurze Blende an Anfang und Ende, damit nichts knackt
private:
    static constexpr int Phases = 2048;
    std::unique_ptr<juce::AudioFormatReader> in; double step = 1; juce::int64 outLen = 0; int taps = 0, edge = 1; std::vector<float> table, mono; juce::AudioBuffer<float> buf;
};

class Recorder : private juce::Thread
{
public:
    Recorder() : Thread("Glutkern Raw Aufnahme") {}
    ~Recorder() override { stallForTest = false; stop(); waitDone(-1); }      // so lange es dauert: der Schreiber benutzt alles hier noch
    // Nachrichten-Thread
    bool start(const juce::File& folder, int channels, double rate, std::unique_ptr<juce::XmlElement> note);
    void stop(); bool waitDone(int ms) { return waitForThreadToExit(ms); }   // nie gewaltsam beenden: das koennte Daten kosten
    bool recording() const { return armed; } bool busy() const { return isThreadRunning(); }
    double seconds() const { return double(total.load()) / juce::jmax(1.0, rate); }
    double lostSeconds() const { return double(lost.load()) / juce::jmax(1.0, rate); }
    float peak() const { return top; }
    juce::File file() const { const juce::ScopedLock l(lock); return target; }
    enum Problem { None, CannotCreate, WriteFailed }; Problem problem() const { return trouble; }
    double savedSeconds() const { return double(saved.load()) / juce::jmax(1.0, rate); }
    // Audio-Thread. channel: 0 links, 1 rechts, 2 beide
    void capture(const float* l, const float* r, int channel, int n) noexcept;

    double bufferSeconds = 8; std::atomic<bool> stallForTest { false };
private:
    void run() override; bool drain(WavFile&);
    struct Gap { juce::int64 at, len; };
    std::atomic<bool> armed { false }, inside { false }, finishing { false }; std::atomic<juce::int64> total { 0 }, lost { 0 }, saved { 0 }; std::atomic<float> top { 0 }; std::atomic<Problem> trouble { None };
    juce::AbstractFifo fifo { 1 }, gapFifo { 64 }; Gap gaps[64] {}; std::vector<float> ring, chunk; int chans = 1; double rate = 48000;
    juce::int64 pushed = 0, gapLen = 0, taken = 0;              // die ersten beiden gehoeren dem Audio-Thread, taken dem Schreiber
    juce::CriticalSection lock; juce::File target, dir; std::unique_ptr<juce::XmlElement> note;
};

// Spielt einen Take anstelle des Live-Eingangs. Ein Hintergrund-Thread liest voraus, der Audio-Thread blendet um.
class Player : private juce::Thread
{
public:
    Player() : Thread("Glutkern Raw Wiedergabe") {}
    ~Player() override { want = false; signalThreadShouldExit(); notify(); stopThread(5000); }
    void play(const juce::File&, double atSeconds); void play(std::shared_ptr<const Clip>, juce::int64 a, juce::int64 b, double atSeconds); void stop()      // ein Stueck aus dem Rueckblick, ohne Umweg ueber die Platte
    { want = false; }
    void prepare(double rate);                                  // Audio steht
    bool playing() const { const int g = gen; return want && endGen != g && failGen != g; }
    int failures() const { return failGen; }
    double position() const { return posSec; } int starved() const { return holes; }
    std::atomic<bool> loop { false };
    void replace(float* l, int n, bool offline) noexcept;       // Audio-Thread
private:
    static constexpr int Len = 512, Count = 256;
    struct Slot { int gen = 0, n = 0; bool last = false; juce::int64 at = 0; float x[Len] {}; };
    void run() override; bool front(int g) noexcept;
    std::vector<Slot> slots; juce::AbstractFifo fifo { Count }; std::atomic<int> gen { 0 }, endGen { -1 }, failGen { -1 }, holes { 0 }; std::atomic<bool> want { false }; std::atomic<double> rate { 48000 }, posSec { 0 };
    juce::CriticalSection lock; juce::File file; std::shared_ptr<const Clip> clip; juce::int64 clipA = 0, clipB = 0; double startAt = 0;
    int playGen = -1, idx = 0; Slot* cur = nullptr; float take = 0, live = 1;   // Audio-Thread
};

// Rechnet einen Take mit einer eigenen, unsichtbaren Glutkern-Instanz durch den aktuellen Sound. Der Live-Klang laeuft ungestoert weiter.
class Exporter : private juce::Thread
{
public:
    Exporter(); ~Exporter() override;
    bool start(std::unique_ptr<GlutkernProcessor> ready, const juce::File& take, const juce::File& dest, double rate, int block);
    void cancel() { signalThreadShouldExit(); }
    void poll();                                                // Nachrichten-Thread: raeumt auf
    bool running() const { return clone != nullptr; } float progress() const { return done; }
    enum Result { None, Ok, Cancelled, CannotRead, CannotWrite }; Result result() const { return res; } juce::File file() const { return out; }
    double speed() const { return factor; }                     // wie viel schneller als Echtzeit
private:
    void run() override; Result render();
    std::unique_ptr<GlutkernProcessor> clone; juce::File in, out; double sr = 48000; int bl = 512; std::atomic<float> done { 0 }; std::atomic<Result> res { None }; std::atomic<double> factor { 0 };
};

struct Take { juce::File file; juce::String name; juce::Time date; double seconds = 0, rate = 0; int channels = 1; double lost = 0; bool hasSound = false; juce::String sound; };

// Alles zusammen, wie es Oberflaeche und MIDI benutzen (Nachrichten-Thread)
class Studio
{
public:
    explicit Studio(GlutkernProcessor& pr) : past(pr), p(pr) {}
    static juce::File folder(); static void setFolder(const juce::File&); static juce::File defaultFolder();
    void toggleRecord() { if (rec.recording()) stopRecord(); else startRecord(); }
    bool startRecord(); void stopRecord();
    void togglePlay() { if (player.playing()) stopPlay(); else play(); }
    bool play(); void stopPlay(); void seek(double seconds); double position() const;
    void select(const juce::File&); juce::File selected() const { return current; }
    std::vector<Take> takes(); Take info(const juce::File&);
    enum Outcome { Done, Failed, NameTaken, InUse };
    Outcome rename(const juce::File&, const juce::String& name); Outcome remove(const juce::File&);
    bool restoreSound(const juce::File&);
    bool exportTake(const juce::File&);
    // Riff-Rueckblick, siehe Rueckblick.h
    Lookback past; void keep();                           // keep: alles, was der Speicher noch hat, als Take sichern
    bool playClip(std::shared_ptr<const Clip>, juce::int64 a, juce::int64 b, double atSeconds = 0); bool clipPlaying() const { return clipOn && player.playing(); }
    void saveClip(std::shared_ptr<const Clip> c, juce::int64 a, juce::int64 b) { past.save(std::move(c), a, b, folder()); }
    void poll();                                                // alle paar Millisekunden aus dem Timer des Prozessors
    // Audio
    void prepare(double rate); void capture(const float* l, const float* r, int channel, int n) noexcept { rec.capture(l, r, channel, n); past.memory.write(l, r, channel, n); } void replace(float* l, int n, bool offline) noexcept { player.replace(l, n, offline); }

    Recorder rec; Player player; Exporter exporter; bool show = false; int changes = 0; juce::String restoredName, message; bool warning = false; juce::File exported; juce::uint32 startedAt = 0; void say(const juce::String& m, bool w) { message = m; warning = w; if (w) exported = juce::File(); }
    std::function<bool(const juce::File&)> toTrash = [](const juce::File& f) { return f.moveToTrash(); };   // im Test ersetzt
private:
    static juce::File noteOf(const juce::File& f) { return f.withFileExtension("glutraw"); }
    GlutkernProcessor& p; juce::File current; double from = 0, rate = 0; bool wasBusy = false, wasExport = false, clipOn = false; juce::int64 kept = -1; int badGen = 0; std::map<juce::String, std::pair<juce::int64, Take>> cache;
};
} // namespace raw
