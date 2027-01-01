// Gitarre als MIDI-Keyboard, Teil 1: aus dem laufenden Signal werden Noten mit Anschlagstaerke und Tonhoehenbeugung. Kommt ohne JUCE aus, holt im Betrieb keinen Speicher.
// Die Teilton-Stimmen der Synth-Gitarre taugen dafuer nicht: dort klingt ein Irrtum wie ein Oberton, hier waere er eine falsche Taste. ChordEar sucht deshalb ganze Obertonreihen.
// Vor diesem Kopf muss PitchEar bekannt sein (Harmonizer.h), die einstimmige Erkennung.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace gk
{
// Mehrstimmig: alle 4 ms ein Spektrum der letzten 96 ms, neuere Abtastwerte zaehlen mehr. Der staerkste Ton wird samt Obertoenen abgezogen, dann der naechste gesucht.
// Oktaven ueber einem gefundenen Ton gelten als dessen Oberton, sie lassen sich nicht sicher trennen.
struct ChordEar
{
    static constexpr int N = 1024, MaxPeaks = 48, MaxNotes = 6, Partials = 20; struct Peak { float hz, amp, rest; }; struct Found { float hz, score, amp; int note; };
    int D = 8, dc = 0, hc = 0, w = 0, len = 576, hop = 24, peaks = 0, found = 0; double fs = 6000, c[3][5] {}, s[3][2] {}; float ring[N] {}, win[N] {}, re[N] {}, im[N] {}, cs[N / 2] {}, sn[N / 2] {}, mag[N / 2] {}, top = 0; Peak pk[MaxPeaks] {}; Found got[MaxNotes] {};
    // An 82 nachgebildeten Griffen mit bekannten Toenen eingestellt, von Einzelton bis sechsstimmig
    static constexpr float Cut = 0.392f, Miss = 0.161f, Share = 0.476f, Take = 2.15f, Power = 0.335f, Over = 1.9f, Base = 100, Edge = 0.753f;

    void prepare(double sr)
    {
        D = std::max(1, int(std::lround(sr / 6000))); fs = sr / D; const double pi = 3.141592653589793;
        for (int k = 0; k < 3; ++k) { static const double q[] { 0.5176, 0.7071, 1.9319 }; const double om = 2 * pi * 2100 / sr, co = std::cos(om), al = std::sin(om) / (2 * q[k]), a0 = 1 + al; c[k][0] = c[k][2] = (1 - co) / 2 / a0; c[k][1] = (1 - co) / a0; c[k][3] = -2 * co / a0; c[k][4] = (1 - al) / a0; }
        len = std::min(int(N), int(fs * 0.096)); hop = int(fs * 0.004); const int up = int(len * 0.7); double sum = 0; std::fill(win, win + N, 0.0f); for (int i = 0; i < len; ++i) { const double x = i < up ? 0.5 - 0.5 * std::cos(pi * (i + 0.5) / up) : 0.5 + 0.5 * std::cos(pi * (i - up + 0.5) / (len - up)); win[i] = float(x); sum += x; } for (int i = 0; i < len; ++i) win[i] *= float(2 / sum);
        for (int i = 0; i < N / 2; ++i) { cs[i] = float(std::cos(2 * pi * i / N)); sn[i] = float(-std::sin(2 * pi * i / N)); } reset();
    }
    void reset() { std::fill(ring, ring + N, 0.0f); for (auto& a : s) a[0] = a[1] = 0; dc = hc = w = peaks = found = 0; top = 0; }
    float seconds() const { return float(hop / fs); }
    bool push(float in)      // true: got[0..found) ist neu
    {
        double y = in + 1e-20; for (int k = 0; k < 3; ++k) { const double o = c[k][0] * y + s[k][0]; s[k][0] = c[k][1] * y - c[k][3] * o + s[k][1]; s[k][1] = c[k][2] * y - c[k][4] * o; y = o; }
        if (++dc < D) return false; dc = 0; ring[w] = float(y); w = (w + 1) & (N - 1); if (++hc < hop) return false; hc = 0; analyse(); return true;
    }
    void fft()
    {
        for (int i = 1, j = 0; i < N; ++i) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j |= b; if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
        for (int l = 2; l <= N; l <<= 1) { const int st = N / l, h = l / 2; for (int i = 0; i < N; i += l) for (int k = 0; k < h; ++k) { const float a = cs[k * st], b = sn[k * st], x = re[i + k + h], y = im[i + k + h], tr = x * a - y * b, ti = x * b + y * a; re[i + k + h] = re[i + k] - tr; im[i + k + h] = im[i + k] - ti; re[i + k] += tr; im[i + k] += ti; } }
    }
    void analyse()
    {
        for (int i = 0; i < N; ++i) { re[i] = i < len ? ring[(w - len + i) & (N - 1)] * win[i] : 0.0f; im[i] = 0; } fft(); const float bin = float(fs / N); const int hi = int(1900 / bin); top = 0; for (int i = 0; i <= hi + 1; ++i) { mag[i] = std::sqrt(re[i] * re[i] + im[i] * im[i]); if (i > 10) top = std::max(top, mag[i]); }
        peaks = found = 0; if (top < 1.2e-3f) return;      // Brummen und Rauschen spielen nicht mit
        for (int i = int(70 / bin); i < hi && peaks < MaxPeaks; ++i) if (mag[i] > mag[i - 1] && mag[i] >= mag[i + 1] && mag[i] > top * 0.012f && mag[i] > 4e-4f) { const float a = std::log(mag[i - 1] + 1e-9f), b = std::log(mag[i]), d = std::log(mag[i + 1] + 1e-9f); pk[peaks++] = { (float(i) + 0.5f * (a - d) / std::min(-1e-6f, a - 2 * b + d)) * bin, mag[i], mag[i] }; }
        choose();
    }
    static float cents(float a, float b) { return 1200 * std::abs(std::log2(a / b)); }
    int near(float hz, float tol) const { int b = -1; for (int i = 0; i < peaks; ++i) if (std::abs(pk[i].hz - hz) < hz * 0.05f) if (const float d = cents(pk[i].hz, hz); d < tol) { tol = d; b = i; } return b; }
    // Wie gut passt f als Grundton zu dem, was noch uebrig ist? Schon vergebene Teiltoene zaehlen ein wenig mit: zwei Saiten teilen sich viele
    float rate(float f, int* at, float* fine) const
    {
        float sum = 0, num = 0, den = 0; int miss = 0; std::fill(at, at + Partials + 2, -1);
        for (int h = 1; h <= Partials; ++h) { const float x = f * float(h) * std::sqrt(1 + 6e-5f * float(h * h)); if (x > 1850) break; const int i = near(x, std::max(28.0f, 4328 / x)); if (i < 0) { if (h < 6) ++miss; continue; } at[h] = i; sum += (f + 27) / (f * float(h) + Base) * std::pow(std::max(pk[i].rest, Share * Share * pk[i].amp), Power); const float g = (pk[i].rest + 1e-7f) * float(h); num += g * pk[i].hz / float(h); den += g; }
        if (fine) *fine = den > 0 ? num / den : f; return at[1] < 0 && (at[2] < 0 || at[3] < 0) ? 0.0f : sum * (1 - Miss * float(miss));
    }
    void choose()
    {
        float first = 0; int at[Partials + 2], tries = 0;
        for (int turn = 0; found < MaxNotes && turn < 12; ++turn)
        {
            float best = 0, f = 0; for (int i = 0; i < peaks; ++i) for (int d = 1; d <= 3; ++d) { const float x = pk[i].hz / float(d); if (x < 72 || x > 1450 || pk[i].rest < 0.25f * pk[i].amp) continue; if (const float v = rate(x, at, nullptr); v > best) { best = v; f = x; } }
            if (best <= 0) return; if (found == 0) first = best; float need = Cut; for (int i = 0; i < found; ++i) { const float q = f / got[i].hz, n = std::round(q); if (n > 1.5f && n < 9 && std::abs(q / n - 1) < 0.02f) need = std::max(need, n == 2 || n == 4 || n == 8 ? 9.0f : Cut * Over); }
            if (best < need * first) { if (++tries > 4) return; bool any = false; for (int i = 0; i < peaks; ++i) if (std::abs(pk[i].hz / f - 1) < 0.02f && pk[i].rest > 0) { pk[i].rest = 0; any = true; } if (! any) return; continue; }
            float fine = f, amp = 0, e[Partials + 2] {}; rate(f, at, &fine); int H = 0; for (int h = 1; h <= Partials && f * float(h) <= 1850; ++h) { e[h] = at[h] >= 0 ? pk[at[h]].rest : 0; H = h; }
            for (int h = 1; h <= H; ++h) if (at[h] >= 0) { const float l = h > 1 ? e[h - 1] : e[h], r = h < H ? e[h + 1] : e[h], take = std::min(e[h], Take * std::max(0.25f * (l + 2 * e[h] + r), Edge * std::max(l, r))); auto& q = pk[at[h]]; q.rest -= take; if (q.rest < 0.12f * q.amp) q.rest = 0; amp += take * take; }
            const int n = int(std::lround(69 + 12 * std::log2(fine / 440))); bool twice = false; for (int i = 0; i < found; ++i) twice |= got[i].note == n || (std::abs(got[i].note - n) < 2 && amp < 0.03f * got[i].amp * got[i].amp); if (! twice) got[found++] = { fine, best, std::sqrt(amp), n }; else for (int h = 1; h <= H; ++h) if (at[h] >= 0) pk[at[h]].rest = 0;      // twice: auch die Flanke eines viel lauteren Tons gleich daneben
        }
    }
};

struct NoteEar
{
    static constexpr int Lowest = 28, Highest = 89, Most = 6, Spread = 2;      // Spread: Beugebereich in Halbtoenen, wie ihn jedes Instrument ab Werk erwartet
    struct Event { enum Kind { On, Off, Bend }; int kind, note, value; };      // value: Anschlagstaerke 1..127 oder Beugung 0..16383, Mitte 8192
    struct Settings { bool chords = true, bend = true; float touch = 1; };     // touch: 0 alle Toene gleich stark, 1 wie gespielt
    struct Key { bool on = false, early = false; int seen = 0, gone = 0, age = 0; float amp = 0, before = 0, hz = 0; double ended = -9; };
    ChordEar many; PitchEar one; Key key[128]; Event out[64] {}; int count = 0, bend = 8192; double sr = 48000, time = 0, hit = -9, judged = -9; float peak = 0, slow = 0, kp = 0, ks = 0, hold = 0, kh = 0, last = -1, steady = 0; double heard = -9, began = -9; int mono = -1, calm = 0; bool chords = true;
    void prepare(double s) { sr = s; many.prepare(s); one.prepare(s); kp = std::exp(-1 / float(s * 0.030)); ks = 1 - std::exp(-1 / float(s * 0.030)); kh = std::exp(-1 / float(s * 0.25)); reset(); }
    void reset() { many.reset(); one.reset(); for (auto& k : key) k = {}; count = 0; bend = 8192; time = 0; hit = judged = heard = began = -9; peak = slow = hold = 0; last = -1; mono = -1; calm = 0; }
    static float pitch(float hz) { return 69 + 12 * std::log2(hz / 440); }
    void say(int kind, int note, int value) { if (count < 64) out[count++] = { kind, note, value }; }
    void off(int n) { if (key[n].on) { say(Event::Off, n, 0); key[n].on = false; key[n].ended = time; } }
    void on(int n, const Settings& s) { off(n); auto& k = key[n]; k.on = true; k.early = false; k.age = k.gone = 0; const float d = 20 * std::log10(std::max(1e-5f, strength())), v = std::clamp(100 + (d + 18) * 2.2f, 20.0f, 127.0f); say(Event::On, n, std::clamp(int(100 + (v - 100) * s.touch + 0.5f), 1, 127)); }
    float strength() const { return std::max(peak, time - hit < 0.12 ? loud : 0.0f); } float loud = 0, lone = -1;      // loud: Spitze seit dem letzten Anschlag
    void silence() { for (int n = 0; n < 128; ++n) { off(n); key[n] = {}; } mono = -1; straight(); }          // alles aus, out[] danach abholen
    void straight() { if (bend != 8192) say(Event::Bend, 0, bend = 8192); }
    int sounding(int* n) const { int c = 0; for (int i = 0; i < 128; ++i) if (key[i].on && c < Most) n[c++] = i; return c; }
    static int aim(float d) { const float a = std::abs(d), k = a < 0.12f ? 0.0f : a < 0.24f ? (a - 0.12f) * 2 : a; return std::clamp(8192 + int(std::lround((d < 0 ? -k : k) / Spread * 8192)), 0, 16383); }      // leichte Verstimmung bleibt gerade
    void wheel(float d) { const int to = aim(d); if (std::abs(to - bend) > 40 || (to == 8192 && bend != 8192)) say(Event::Bend, 0, bend = to); }

    // true: out[0..count) enthaelt Nachrichten. Vor dem naechsten Aufruf abholen und count auf 0 setzen
    bool push(float x, const Settings& s)
    {
        if (s.chords != chords) { silence(); chords = s.chords; } const float a = std::abs(x); time += 1 / sr; peak = std::max(a, peak * kp); slow += (peak - slow) * ks; hold = std::max(a, hold * kh);
        if (peak > 1.6f * slow && peak > 4.0e-3f && time - hit > 0.050) { hit = time; loud = 0; for (auto& k : key) k.before = k.amp; } if (time - hit < 0.1) loud = std::max(loud, a);
        if (chords) { if (one.push(x)) { calm = std::abs(one.note - lone) < 0.25f ? calm + 1 : 0; lone = one.note; heard = time; quick(s); } if (many.push(x)) chord(s); } else { const bool fresh = one.push(x); line(s, fresh); } return count > 0;
    }

    // Klingt nach dem Anschlag nur ein Ton, weiss das die einstimmige Erkennung viel frueher. Ein Akkord wartet, bis das Spektrum steht
    void quick(const Settings& s)
    {
        const double since = time - hit; const int n = int(std::lround(lone)); if (since < 0.012 || since > Wait || calm < 3 || n < 38 || n > Highest || key[n].on || std::abs(lone - float(n)) > 0.4f) return; for (auto& k : key) if (k.on && k.age * many.seconds() < since) return;
        for (int i = 0; i < 128; ++i) if (key[i].on && std::abs(i - n) < 4) off(i); on(n, s); key[n].early = true; straight();
    }
    double Fade = 0.090, Wait = 0.065; float Lead = 0.016f, Rest = 0.028f;      // an nachgebildeten Griffen und echten Aufnahmen abgewogen: kuerzer heisst mehr falsche Tasten
    void chord(const Settings& s)
    {
        const float dt = many.seconds(); const auto fr = [dt](float sec) { return int(sec / dt + 0.5f); }; const double since = time - hit; const bool dead = peak < 0.12f * hold || peak < 1.5e-3f;      // mit der Hand abgestoppt
        bool there[128] {}; if (! dead) for (int i = 0; i < many.found; ++i) { const auto& q = many.got[i]; if (q.note < Lowest || q.note > Highest) continue; there[q.note] = true; key[q.note].hz = q.hz; key[q.note].amp = q.amp; }
        int live = 0, only = -1; for (int n = Lowest; n <= Highest; ++n) if (key[n].on) { ++live; only = n; }
        // Ein einzelner Ton, der stetig wandert, wird gezogen: die Taste bleibt, das Beugerad geht mit
        if (s.bend && live == 1 && many.found == 1 && ! dead) { const float p = pitch(many.got[0].hz), d = p - float(only); if (std::abs(p - last) < 0.45f && std::abs(d) < Spread + 0.3f && (since > 0.06 || std::abs(d) < 0.5f)) { there[many.got[0].note] = false; there[only] = true; key[only].amp = many.got[0].amp; } }
        last = many.found > 0 ? pitch(many.got[0].hz) : -1;
        for (int n = Lowest; n <= Highest; ++n)
        {
            auto& k = key[n]; if (there[n]) { ++k.seen; k.gone = 0; } else { ++k.gone; if (k.gone > 1) k.seen = 0; } if (! k.on) continue; ++k.age;
            if (dead || (k.gone > fr(0.020f) && (! k.early || k.age > fr(0.060f)))) { off(n); continue; }
            if (since > 0.040 && since < 0.050 && judged < hit && there[n] && k.age > fr(0.060f) && k.amp > 1.35f * k.before) on(n, s);      // dieselbe Saite noch einmal
        }
        if (since > 0.046) judged = time;
        for (int i = 0; i < many.found && ! dead; ++i)
        {
            const int n = many.got[i].note; if (n < Lowest || n > Highest || ! there[n] || key[n].on) continue; const bool lead = i == 0 && many.found < 3;
            if (since < Wait || key[n].seen < fr(since < 0.15 ? (lead ? Lead : Rest) : lead ? 0.020f : 0.045f)) continue;      // kurz nach dem Anschlag mischen sich alte und neue Toene
            bool rest = false; for (int d : { 0, 12, 19, 24, 28, 31 }) rest |= n - d >= 0 && time - key[n - d].ended < Fade; if (rest) continue;      // Nachhall eines eben beendeten Tons im Fenster, samt Obertoenen
            int busy = 0; for (auto& k : key) busy += k.on; if (busy < Most) on(n, s);
        }
        live = 0; for (int n = Lowest; n <= Highest; ++n) if (key[n].on) { ++live; only = n; } if (live != 1) { if (live > 1) straight(); return; }
        if (s.bend && there[only] && many.found == 1 && key[only].age > fr(0.030f)) wheel(pitch(many.got[0].hz) - float(only)); else if (key[only].age == 0) straight();
    }

    void line(const Settings& s, bool fresh)      // unter C1 muss es lauter sein: dort liegt das Netzbrummen
    {
        if (mono >= 0 && (peak < 0.12f * hold || peak < 1.5e-3f || time - heard > 0.045)) { off(mono); mono = -1; } if (! fresh) return;
        const float p = one.note; heard = time; calm = std::abs(p - last) < 0.25f ? calm + 1 : 0; const bool jump = std::abs(p - last) > 0.6f; last = p; if (jump) return; const int n = int(std::lround(p)); if (n < Lowest || n > Highest) return; const float d = p - float(mono);
        const bool away = mono >= 0 && (s.bend ? std::abs(d) > Spread + 0.3f || (std::abs(d) > 0.6f && std::abs(p - steady) > 0.6f) : std::abs(d) > 0.65f);      // steady: Tonhoehe vor kurzem. Ein Sprung ist ein neuer Ton, ein Gleiten ein Bending
        if (mono < 0 || away) { if (calm < 2 || peak < (n < 36 ? 8e-3f : 3e-3f)) return; if (mono >= 0) off(mono); straight(); on(mono = n, s); began = time; steady = p; return; }
        if (hit > began && time - hit > 0.012 && hit - began > 0.050) { off(mono); on(mono, s); began = time; } steady += (p - steady) * 0.25f; if (s.bend && time - began > 0.030) wheel(d);
    }
};
} // namespace gk
