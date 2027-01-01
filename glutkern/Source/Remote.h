#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Looper.h"
#include "LoopFiles.h"
#include "Dsp.h"
#include <sys/socket.h>
#include <sys/time.h>

// Verbindung zum Stream-Deck-Plugin. Das Plugin lauscht nur auf diesem Rechner (127.0.0.1), jede laufende Glutkern-Instanz meldet sich dort an:
// zeilenweise JSON, Zustand des Loopers hin, Befehle zurueck. Ohne Plugin kostet das einen abgelehnten Verbindungsversuch pro Sekunde.
class Remote : private juce::Thread
{
public:
    static constexpr int defaultPort = 47811;
    Remote(gk::Looper& l, LoopFiles& f, const gk::Tuner& t, const std::atomic<bool>& on) : Thread("Glutkern Stream Deck"), looper(l), files(f), tuner(t), tuning(on) {}
    ~Remote() override { stop(); }
    void start(const juce::String& hostName, int p = defaultPort) { if (isThreadRunning()) return; host = hostName; port = p; startThread(Priority::low); }
    void stop() { signalThreadShouldExit(); notify(); stopThread(2000); }

    std::atomic<juce::uint32> alive { 0 };           // zaehlt Audiobloecke: steht er still, laeuft kein Audio
    std::atomic<float> level { 0 };                  // Loop-Pegel in dB, zur Anzeige
    std::atomic<int> levelSteps { 0 };               // gewuenschte Aenderung in Schritten, holt der Nachrichten-Thread ab
    enum Wish { Snap = 1, Save = 2, Load = 4, BoostDown = 8, BoostUp = 16 }; std::atomic<int> wishes { 0 };   // was nur der Nachrichten-Thread darf, holt er hier ab
    std::atomic<bool> connected { false };
    // Auftritts-Check: bis zu diesem Zeitpunkt loesen Tasten nichts aus, sondern werden nur gemerkt
    std::atomic<juce::uint32> quietUntil { 0 }; juce::StringArray takeKeys() { const juce::ScopedLock l(shownLock); juce::StringArray r; r.swapWith(keys); return r; }
    void show(const juce::var& v) { const juce::ScopedLock l(shownLock); shown = v; }      // Preset, Szene und mehr fuer die Infoleiste, gebaut im Nachrichten-Thread. Danach nicht mehr aendern

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            juce::StreamingSocket s; if (s.connect("127.0.0.1", port, 250)) { connected = true; talk(s); connected = false; }
            wait(1000);
        }
    }
    void talk(juce::StreamingSocket& s)
    {
        // Ohne das beendet ein Schreibversuch auf eine geschlossene Verbindung den ganzen Host (SIGPIPE)
        const int one = 1; if (setsockopt(s.getRawSocketHandle(), SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one)) != 0) return;
        const timeval tv { 1, 0 }; setsockopt(s.getRawSocketHandle(), SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        juce::String last; juce::uint32 sent = 0, seen = alive, seenAt = juce::Time::getMillisecondCounter(); std::string in; char buf[1024];
        while (! threadShouldExit())
        {
            const auto now = juce::Time::getMillisecondCounter(); if (alive != seen) { seen = alive; seenAt = now; }
            const double sr = juce::jmax(1.0, looper.sr); auto* o = new juce::DynamicObject(); const juce::var v(o);
            o->setProperty("host", host); o->setProperty("state", looper.state.load()); o->setProperty("len", juce::roundToInt(looper.lenA / sr * 1000)); o->setProperty("pos", juce::roundToInt(looper.posA / sr * 1000));
            o->setProperty("undo", looper.canUndo.load()); o->setProperty("audio", now - seenAt < 500); o->setProperty("level", juce::roundToInt(level * 10) / 10.0);
            // Ab "ver" 2. Aeltere Plugins uebergehen diese Felder, neuere erkennen daran, was diese App kann.
            o->setProperty("ver", 2); o->setProperty("undos", looper.undos.load()); o->setProperty("redos", looper.redos.load()); o->setProperty("half", looper.half.load()); o->setProperty("rev", looper.reverse.load()); o->setProperty("armed", looper.armed.load()); o->setProperty("wait", looper.closing.load());
            o->setProperty("out", looper.ending.load()); o->setProperty("snap", looper.snap.load()); o->setProperty("fade", juce::roundToInt(looper.fadeSecs * 10) / 10.0); o->setProperty("busy", files.busy.load()); o->setProperty("saved", files.saved()); o->setProperty("files", files.any.load()); o->setProperty("fail", files.fails.load());
            { const juce::ScopedLock l(shownLock); if (shown.isObject()) o->setProperty("app", shown); }      // fuer die Glutkern-Anzeige in der Infoleiste
            if (tuning) { const auto r = tuner.analyse(); auto* t = new juce::DynamicObject(); t->setProperty("note", r.note); t->setProperty("cents", juce::roundToInt(r.cents)); o->setProperty("tuner", juce::var(t)); }
            const auto line = juce::JSON::toString(v, true) + "\n";
            if (line != last || now - sent > 1000) { const auto n = (int) line.getNumBytesAsUTF8(); if (s.write(line.toRawUTF8(), n) != n) return; last = line; sent = now; }
            const int ready = s.waitUntilReady(true, 50); if (ready < 0) return; if (ready == 0) continue;
            const int n = s.read(buf, sizeof(buf), false); if (n <= 0) return; in.append(buf, (size_t) n); if (in.size() > 65536) return;
            for (size_t e; (e = in.find('\n')) != std::string::npos; in.erase(0, e + 1)) handle(juce::JSON::parse(juce::String::fromUTF8(in.data(), (int) e)));
        }
    }
    void handle(const juce::var& m)
    {
        const auto c = m["cmd"].toString(); using L = gk::Looper;
        if (const auto q = quietUntil.load(); q != 0 && int(q - juce::Time::getMillisecondCounter()) > 0 && c != "boost_up") { const juce::ScopedLock l(shownLock); if (c.isNotEmpty() && keys.size() < 64) keys.add(c); return; }      // Loslassen gilt immer, sonst haengt der Boost
        for (const auto& [name, cmd] : { std::pair { "main", L::Main }, { "dub", L::Dub }, { "play", L::Play }, { "stop", L::Stop }, { "undo", L::Undo }, { "clear", L::Clear },
            { "redo", L::Redo }, { "half", L::Half }, { "reverse", L::Reverse }, { "fade", L::Fade }, { "end", L::End }, { "arm", L::Arm } }) if (c == name) looper.cmd = cmd;
        for (const auto& [name, w] : { std::pair { "snap", Snap }, { "save", Save }, { "load", Load }, { "boost_down", BoostDown }, { "boost_up", BoostUp } }) if (c == name) wishes |= w;
        if (c == "level") levelSteps += juce::jlimit(-10, 10, (int) m["steps"]);
    }
    gk::Looper& looper; LoopFiles& files; const gk::Tuner& tuner; const std::atomic<bool>& tuning; juce::CriticalSection shownLock; juce::var shown; juce::StringArray keys; juce::String host; int port = defaultPort;
};
