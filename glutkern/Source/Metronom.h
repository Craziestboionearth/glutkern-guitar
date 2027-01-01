// Metronom: samplegenau, ohne Drift. Kennt nur Zeit und Klang, keine Oberflaeche. Im Audio-Thread ohne Speicher und Sperren.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <functional>
#include <vector>

namespace gk
{
struct Metronome
{
    static constexpr int MaxBeats = 16, Sounds = 4; enum Accent { Normal, Strong, Off };
    struct Meter { int beats = 4, unit = 4; };                               // BPM zaehlt immer Viertel, wie in jeder DAW
    struct Set { Meter meter; int perQuarter = 1, sound = 0; float gain = 0.5f; double bpm = 120; bool train = false; double step = 5, target = 160; int bars = 4, quietBelow = -99; bool click = true, hold = false; };   // quietBelow: Takte davor laufen stumm mit. click: hoerbar, sonst nur die Uhr. hold: Tempo gerade nicht steigern
    struct Host { bool on = false; double beatInBar = 0; Meter meter; int bar = 0; bool barKnown = false; };      // Stelle im Takt der DAW, in Zaehlzeiten

    // Wer auf derselben Uhr mitspielt (das Schlagzeug): bekommt jeden Schlag mit seiner genauen Stelle
    struct Follower { virtual ~Follower() = default; virtual void reset() = 0; virtual void scale(double beatLength) = 0; virtual void nudge(double samples) = 0; virtual void place(int beat, int bar, double zero, double beatLength, bool beatFollows) = 0; virtual void beat(double zero, int beat, int bar, double beatLength) = 0; virtual void upTo(int n) = 0; }; Follower* follower = nullptr;
    double beatLength() const { return spb; } double lengthNow() const { return zero > 0 && gone > 0 ? gone : spb; } double beatNow() const { return spb > 0 ? count - zero / lengthNow() : 0; }      // Stelle und Laenge des Schlags, der gerade laeuft. Der naechste kann im Tempotrainer schon kuerzer sein
     double untilBar() const { return count == 0 && sub == 0 ? zero : zero + (beats - count) * spb; } double totalBeats() const { return double(bars) * beats + count - (spb > 0 ? zero / spb : 0); }     // ab dem Ende des letzten Blocks

    std::atomic<int> beat { 0 }, hits { 0 }, bar { 0 }; std::atomic<double> tempo { 120 }; std::atomic<int> accent[MaxBeats] {}; std::atomic<int> beats { 4 };   // Anzeige und Betonung
    struct Click { juce::int64 at; int beat, sub, level; }; std::function<void(const Click&)> probe; juce::int64 clock = 0;      // nur fuer Tests; clock: Samples vor diesem Block

    static double unitBeats(const Meter& m) { return 4.0 / m.unit; }          // Viertel je Zaehlzeit
    static int ticks(const Meter& m, int perQuarter) { return m.unit == 8 ? (perQuarter == 3 ? 3 : perQuarter == 4 ? 2 : 1) : perQuarter; }
    static double trained(const Set& s, int bar) { if (! s.train || s.step <= 0) return s.bpm; const double d = s.step * std::max(0, bar / std::max(1, s.bars)); return s.target >= s.bpm ? std::min(s.target, s.bpm + d) : std::max(s.target, s.bpm - d); }

    void prepare(double rate)
    {
        sr = rate; for (int s = 0; s < Sounds; ++s) for (int lv = 0; lv < 3; ++lv) wave[s][lv] = make(s, lv); for (auto& v : voice) v = {}; gain.reset(sr, 0.02); gain.setCurrentAndTargetValue(0.5f); spb = 0;
    }
    void start(int firstBar) { bars = firstBar; count = 0; sub = 0; zero = 0; spb = gone = 0; fresh = true; if (follower) follower->reset(); }
    bool ringing() const { for (auto& v : voice) if (v.w) return true; return false; }
    int barNumber() const { return bars; }

    // Rechnet n Samples und mischt sie dazu. barLine wird mit der Stelle jedes Taktbeginns gerufen; gibt es false zurueck, bleibt der Schlag und alles danach still.
    template <typename F> void process(float* l, float* r, int n, const Set& s, const Host& host, F&& barLine)
    {
        const Meter m = host.on ? host.meter : s.meter; const int num = juce::jlimit(1, MaxBeats, m.beats); beats = num; bool sound = true;
        const auto length = [&](int b) { return sr * 60 / juce::jlimit(20.0, 400.0, host.on ? s.bpm : trained(s, b)) * unitBeats(m); };
        const auto stretch = [&](double to) { if (spb > 0 && to != spb) { zero *= to / spb; gone *= to / spb; } spb = to; if (follower) follower->scale(to); };       // Tempowechsel mitten im Schlag: die Stelle im Schlag bleibt
        if (count >= num) count = 0; stretch(s.hold && spb > 0 && ! host.on ? spb : length(bars)); const int K = ticks(m, s.perQuarter); if (K != perBeat) { perBeat = K; sub = fresh ? 0 : juce::jlimit(0, K, int(std::ceil(-zero / spb * K - 1.0e-6))); }
        if (host.on)
        {
            double want = host.beatInBar, have = count - zero / spb, d = want - have; d -= num * std::round(d / num);
            if (! fresh && std::abs(d) * spb < 0.002 * sr) { zero -= d * spb; if (follower) follower->nudge(-d * spb); }     // laeuft schon mit: nur nachziehen, damit kein Schlag doppelt kommt
            else { want = std::fmod(want + 1.0e-7, double(num)); count = int(want); const double f = want - count; zero = -f * spb; sub = int(std::ceil(f * K - 1.0e-5)); if (follower) follower->place(count, bars, zero, spb, sub == 0); }
        }
        fresh = false; gain.setTargetValue(s.gain);
        for (;;)
        {
            if (sub >= perBeat) { gone = spb; zero += spb; sub = 0; if (++count >= num) { count = 0; ++bars; } if (count == 0 && ! host.on && ! s.hold) spb = length(bars); }
            const double at = zero + sub * spb / perBeat; const int i = std::max(0, int(std::ceil(at - 1.0e-6))); if (i >= n) break;
            if (sub == 0 && count == 0 && ! barLine(i, bars)) sound = false;
            const bool heard = sound && bars >= s.quietBelow; if (sub == 0 && heard) { beat = count; ++hits; } if (sub == 0 && follower) follower->beat(at, count, bars, spb);
            const int a = accent[count]; if (heard && s.click && (bars < 0 || a != Off)) { const int lv = sub > 0 ? 2 : a == Strong || (bars < 0 && count == 0) ? 0 : 1; trigger(wave[juce::jlimit(0, Sounds - 1, s.sound)][lv], i); if (probe) probe({ clock + i, count, sub, lv }); }
            ++sub;
        }
        if (follower) follower->upTo(n); zero -= n; tempo = 60 * sr * unitBeats(m) / spb; bar = bars; ring(l, r, n);
    }
    void ring(float* l, float* r, int n)      // nur ausklingen lassen
    {
        for (int i = 0; i < n; ++i) { const float g = gain.getNextValue(); float x = 0; for (auto& v : voice) if (v.w && i >= v.wait) { x += (*v.w)[(size_t) v.at]; if (++v.at >= (int) v.w->size()) v.w = nullptr; } l[i] += x * g; r[i] += x * g; } for (auto& v : voice) v.wait = 0;
    }

private:
    struct Voice { const std::vector<float>* w = nullptr; int at = 0, wait = 0; }; Voice voice[6]; int turn = 0; std::vector<float> wave[Sounds][3];
    void trigger(const std::vector<float>& w, int i) { voice[turn] = { &w, 0, i }; turn = (turn + 1) % (int) std::size(voice); }
    std::vector<float> make(int s, int lv) const      // lv: 0 betont, 1 normal, 2 Unterteilung
    {
        const float amp = lv == 0 ? 1.0f : lv == 1 ? 0.72f : 0.38f; const double up = lv == 0 ? 1.5 : 1.0; std::vector<float> w(size_t(sr * (s == 3 ? 0.055 : 0.045))); juce::Random rn(11); double ph = 0, ph2 = 0, hp = 0;
        for (size_t i = 0; i < w.size(); ++i)
        {
            const double t = double(i) / sr, tail = std::min(1.0, double(w.size() - i) / (sr * 0.004)), rise = std::min(1.0, t / 0.0004); double x = 0; const auto turnBy = [&](double& p, double f) { p += f / sr; return std::sin(juce::MathConstants<double>::twoPi * p); };
            if (s == 0) x = turnBy(ph, 1150 * up) * std::exp(-t * 110) + 0.35 * turnBy(ph2, 3100 * up) * std::exp(-t * 320);           // Klick
            else if (s == 1) x = turnBy(ph, 620 * up * (1 + 0.35 * std::exp(-t * 500))) * std::exp(-t * 150) + 0.5 * turnBy(ph2, 1690 * up) * std::exp(-t * 230);   // Holz
            else if (s == 2) x = turnBy(ph, 880 * (lv == 0 ? 2 : 1)) * 0.7;                                                            // Piep
            else { const double v = rn.nextDouble() * 2 - 1; hp += 0.45 * (v - hp); x = (v - hp) * std::exp(-t * (lv == 0 ? 60 : 130)) * (lv == 0 ? 1.0 : 0.8); }   // Hi-Hat
            w[i] = float(x * rise * tail) * amp * 0.8f;
        }
        return w;
    }
    double sr = 48000, spb = 0, zero = 0, gone = 0; int count = 0, sub = 0, perBeat = 0, bars = 0; bool fresh = true; juce::SmoothedValue<float> gain;    // zero: Beginn des laufenden Schlags, gemessen ab Blockanfang
};
} // namespace gk
