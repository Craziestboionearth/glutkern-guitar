// Video-Aufnahme: Kamerabild und fertiger Ton in einer Datei. Nur in der App.
// Bild und Ton tragen beide die Host-Uhr. Der Ton bekommt die Zeit, zu der die Saite angeschlagen wurde: vom Zeitpunkt am Ausgang gehen Wandler,
// Puffer und Kette ab. So passt die Hand im Bild zum Ton, egal wie gross der Puffer ist oder ob ein Bluetooth-Kopfhoerer dranhaengt.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_graphics/juce_graphics.h>
#include <atomic>
#include <deque>
#include <mutex>
#include "Kamera.h"

class GlutkernProcessor;

namespace video
{
juce::int64 hostNow() noexcept;                                 // Nanosekunden, gleiche Uhr wie CoreAudio und Kamera

// Abgriff im Audio-Thread: kein Speicher, keine Sperre, keine Datei
class Tap
{
public:
    struct Block { int n; double sr; juce::int64 host, now; };  // host 0: das Geraet liefert keine Zeit
    static constexpr int Frames = 1 << 18, Blocks = 1 << 13;
    void arm(bool); bool armed() const { return on; }           // Nachrichten-Thread. Der Speicher bleibt danach stehen, damit der Audio-Thread nie ins Leere greift
    void push(const float* l, const float* r, int n, double sr, juce::int64 host, juce::int64 now) noexcept;
    bool pull(Block&, std::vector<float>& lr); int waiting() const { return blocks.getNumReady(); }
    float peak(int c) { return top[c].exchange(0); }
    std::atomic<juce::int64> lost { 0 };
private:
    std::atomic<bool> on { false }; std::atomic<float> top[2] {}; juce::AbstractFifo audio { Frames }, blocks { Blocks }; std::vector<float> ring; std::vector<Block> list;
};

// Rechnet den Ton des Interfaces auf 48 kHz der Host-Uhr um. Damit gleicht er Uhrendrift, Aussetzer und Wechsel von Geraet oder Samplerate aus.
class Follower
{
public:
    static constexpr int Rate = kamera::Datei::Rate;
    void feed(const Tap::Block&, const float* lr, juce::int64 shiftHost, juce::int64 shiftNow);
    void anchor(juce::int64 ns, juce::int64 shiftHost, juce::int64 shiftNow);        // hier beginnt die Datei
    void end() { going = false; }
    void render(std::vector<float>& out, juce::int64 limit); void silence(std::vector<float>& out, juce::int64 until);      // haengen an, bis zum Frame limit bzw. until
    juce::int64 made() const { return k; } double drift() const { return live ? (1 / (nominal * per) - 1) * 1e6 : 0; } int cuts() const { return segments; }      // drift: Uhr des Interfaces gegen den Mac in ppm
private:
    struct Piece { double t0, t1; juce::int64 i; int n; };
    void start(double t, double sr, juce::int64 sh, juce::int64 sn); void kernel(double sr); void quiet(std::vector<float>&); double sec(juce::int64 ns) const { return double(ns - base) * 1e-9; }
    juce::int64 base = 0, first = 0, k = 0, latched = 0, latchedNow = 0, lastNow = 0; double per = 0, nominal = 0, next = 0, age = 0, origin = 0, tableFor = 0; bool live = false, timed = false, going = false, haveBase = false; int segments = 0, half = 32, fade = 0, faded = 0;
    std::deque<Piece> pieces; std::vector<float> hist, table; float last[2] {}, gain = 0;
};

class Recorder : private juce::Thread, private kamera::Empfaenger
{
public:
    explicit Recorder(GlutkernProcessor&); ~Recorder() override;
    // Nachrichten-Thread
    void open(); void shut(); bool isOpen() const { return opened; }                 // shut schliesst eine laufende Aufnahme ab und schaltet die Kamera aus
    void toggle() { if (recording()) stop(); else record(); } void record(); void stop() { wantStop = true; notify(); } void tick();
    std::vector<kamera::Geraet> cameras() const; void choose(const juce::String& id); juce::String chosen() const { return cameraId; }
    int offset() const { return offsetMs; } void setOffset(int ms); void reread();                   // Bild gegen Ton verschieben, falls eine Kamera falsch stempelt
    static juce::File folder();

    enum Problem { None, NoCamera, Denied, Restricted, CameraLost, NoPicture, DiskFull, CannotCreate, WriteFailed };
    bool recording() const { return state != Idle || wantStart; } bool rolling() const { return state == Rolling; } bool finishing() const { return state == Stopping; } bool asking() const { return waiting; } bool starting() const { return cam != nullptr && serial == 0; }
    Problem problem() const { return trouble; } juce::String detail() const { const std::lock_guard<std::mutex> l(m); return why; } juce::File file() const { const std::lock_guard<std::mutex> l(m); return target; } juce::File saved() const { const std::lock_guard<std::mutex> l(m); return done; }
    double seconds() const { return length; } int dropped() const { return skipped; } double drift() const { return ppm; }
    juce::Image picture() const { const std::lock_guard<std::mutex> l(m); return preview; } int pictures() const { return serial; } int backlog() const { const std::lock_guard<std::mutex> l(m); return (int) queue.size() + tap.waiting(); }

    void share(kamera::Empfaenger* e) { const std::lock_guard<std::mutex> l(gm); guest = e; }      // gibt jedes Bild weiter, etwa an die Talkbox, solange diese Seite die Kamera hat
    Tap tap; std::function<juce::int64()> clock { [] { return hostNow(); } }; juce::int64 needToStart = 500'000'000, needToGo = 200'000'000;      // clock und die Grenzen: offen fuer die Tests
    std::atomic<juce::int64> shiftHost { 0 }, shiftNow { 0 };                        // vom Zeitstempel des Blocks zum Anschlag
private:
    enum State { Idle, Armed, Rolling, Stopping };
    void run() override; void bild(kamera::Bild, int64_t ns) override; void verloren(const std::string&) override;
    void startCamera(); void takeAudio(); void begin(); void roll(bool leaving); void frames(); void sound(); void finish(); void fail(Problem, const juce::String& = {}); void routes(); bool create(int w, int h);
    GlutkernProcessor& p; std::unique_ptr<kamera::Kamera> cam; juce::String cameraId; bool opened = false; std::atomic<bool> waiting { false }, wantStart { false }, wantStop { false }, gone { false }, answered { false }; std::atomic<int> state { Idle }, serial { 0 }, skipped { 0 }, offsetMs { 0 }; std::atomic<Problem> trouble { None }; std::atomic<double> length { 0 }, ppm { 0 };
    std::mutex gm; kamera::Empfaenger* guest = nullptr;
    mutable std::mutex m; juce::String why, title; juce::File target, done; juce::Image preview; std::deque<std::pair<kamera::Bild, juce::int64>> queue; int ticks = 0;      // m schuetzt diese Zeile
    // Nur Schreib-Thread
    std::unique_ptr<kamera::Datei> out; Follower follow; std::vector<float> block, pend; juce::int64 pendAt = 0, askAt = 0, zero = 0, lastPic = 0, stopAt = 0, heardAt = 0, picAt = 0; juce::uint32 stopTick = 0, diskTick = 0; int written = 0; bool picsDone = false;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
};
}
