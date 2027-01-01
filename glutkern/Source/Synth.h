// Synth-Gitarre: Flaeche, Orgel, Streicher, Blaeser, Klavier, E-Piano und Glocken, gespielt von der Gitarre, auch in Akkorden. Eine schmale Filterbank zerlegt das Gitarrensignal in Teiltoene.
// Jeder Teilton, der nicht nur Oberton eines tieferen ist, bekommt eine eigene Synthesizer-Stimme und fuehrt deren Tonhoehe und Lautstaerke. Noten werden dabei nicht
// geraten: Bendings und Vibrato gehen mit, und ein Irrtum klingt wie ein Oberton statt wie ein falscher Ton. Die einstimmigen Klaenge stehen in Solo.h, SynthGuitar ganz unten waehlt aus.
// Kommt ohne JUCE aus. Wird aus Blocks.h eingebunden.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>
#include "Solo.h"

namespace gk
{
// Teiltoene im laufenden Signal, etwa alle 1,3 ms neu
struct PartialEar
{
    static constexpr int Max = 72, Hop = 8, MaxPeaks = 20; struct Peak { float hz = 0, amp = 0, weight = 1, width = 0, body = 0; };
    int N = 0, D = 8, dc = 0, hc = 0, count = 0; double fs = 6000; float top = 0; Peak peak[MaxPeaks];
    alignas(16) float f[Max], pr[Max], pi[Max], g[Max], z[6][Max], lr[Max], li[Max], er[Max], ei[Max], ar[Max], ai[Max], mag[Max], hz[Max], width[Max]; double c[3][5] {}, s[3][2] {};

    void prepare(double sr)
    {
        D = std::max(1, int(std::lround(sr / 6000))); fs = sr / D; const double pi2 = 6.283185307179586;
        for (int k = 0; k < 3; ++k) { static const double q[] { 0.5176, 0.7071, 1.9319 }; const double w = pi2 * 1900 / sr, co = std::cos(w), al = std::sin(w) / (2 * q[k]), a0 = 1 + al; c[k][0] = c[k][2] = (1 - co) / 2 / a0; c[k][1] = (1 - co) / a0; c[k][3] = -2 * co / a0; c[k][4] = (1 - al) / a0; }
        N = 0; double x = 62; while (N < Max && x < 1500)
        {
            const double b = 24.7 * (4.37e-3 * x + 1) * (0.34 + 0.20 * x * x / (x * x + 90000)), r = std::exp(-pi2 * b / fs), w = pi2 * x / fs; f[N] = float(x); width[N] = float(b); pr[N] = float(r * std::cos(w)); pi[N] = float(r * std::sin(w)); g[N] = float(1 - r);
            er[N] = float(std::cos(w * Hop)); ei[N] = float(-std::sin(w * Hop)); x += b * 0.62; ++N;
        }
        reset();
    }
    void reset() { for (auto& a : z) std::fill(a, a + Max, 0.0f); std::fill(lr, lr + Max, 0.0f); std::fill(li, li + Max, 0.0f); std::fill(ar, ar + Max, 0.0f); std::fill(ai, ai + Max, 0.0f); std::fill(mag, mag + Max, 0.0f); std::fill(hz, hz + Max, 0.0f); for (auto& a : s) a[0] = a[1] = 0; dc = hc = count = 0; top = 0; }
    // true: peak[] ist neu
    bool push(float in)
    {
        double y = in + 1e-20; for (int k = 0; k < 3; ++k) { const double o = c[k][0] * y + s[k][0]; s[k][0] = c[k][1] * y - c[k][3] * o + s[k][1]; s[k][1] = c[k][2] * y - c[k][4] * o; y = o; }
        if (++dc < D) return false; dc = 0; const float x = float(y); const int n = N;
        for (int k = 0; k < n; ++k)
        {
            const float a = pr[k], b = pi[k], q = g[k], r1 = z[0][k] * a - z[1][k] * b + q * x, i1 = z[0][k] * b + z[1][k] * a, r2 = z[2][k] * a - z[3][k] * b + q * r1, i2 = z[2][k] * b + z[3][k] * a + q * i1, r3 = z[4][k] * a - z[5][k] * b + q * r2, i3 = z[4][k] * b + z[5][k] * a + q * i2;
            z[0][k] = r1; z[1][k] = i1; z[2][k] = r2; z[3][k] = i2; z[4][k] = r3; z[5][k] = i3;
        }
        if (++hc < Hop) return false; hc = 0; find(); return true;
    }
    void find()
    {
        // Tonhoehe aus der Drehung von Mal zu Mal, gemittelt ueber rund 20 ms: so heben sich die Schwebungen mit den Nachbartoenen auf
        const float per = float(fs / (6.283185307 * Hop)), kr = 1 - std::exp(-float(Hop / fs) / 0.020f); float hi = 0;
        for (int k = 0; k < N; ++k)
        {
            const float r = z[4][k], i = z[5][k], a = r * lr[k] + i * li[k], b = i * lr[k] - r * li[k], u = a * er[k] - b * ei[k], v = a * ei[k] + b * er[k]; lr[k] = r; li[k] = i; ar[k] += (u - ar[k]) * kr; ai[k] += (v - ai[k]) * kr;
            mag[k] = 2 * std::sqrt(r * r + i * i); hz[k] = f[k] + (mag[k] > 1e-6f ? std::atan2(ai[k], ar[k]) * per : 0.0f); hi = std::max(hi, mag[k]);
        }
        top = std::max(hi, top * 0.9966f); count = 0; const float least = std::max(4.0e-4f, top * 0.035f);
        for (int k = 1; k < N - 1 && count < MaxPeaks; ++k)
        {
            if (mag[k] < least || mag[k] <= mag[k - 1] || mag[k] < mag[k + 1]) continue; const int o = mag[k - 1] > mag[k + 1] ? k - 1 : k + 1;      // ein echter Teilton zieht auch das Nachbarband auf seine Tonhoehe
            if (std::abs(hz[k] - f[k]) > width[k] * 1.1f || std::abs(hz[o] - hz[k]) > width[k] * 0.45f) continue; const float d = (hz[k] - f[k]) / width[k]; peak[count++] = { hz[k], mag[k] * std::pow(1 + d * d, 1.5f), 1, width[k], mag[k] };
        }
        // Am Steg ist der Grundton oft viel leiser als seine Obertoene. Er traegt die Stimme trotzdem: body ist seine Lautstaerke samt Obertoenen.
        // Obertoene tieferer Toene treten zurueck. Ganz weg sind sie nur, wenn sie schwach sind: sonst fehlten im Akkord die hohen Oktaven.
        for (int i = 1; i < count; ++i) for (int j = 0; j < i; ++j)
        {
            if (peak[j].hz < 1.8f * peak[i].width && peak[i].amp < 6 * peak[j].amp) { peak[i].weight = 0; break; }      // so dicht liegen die Obertoene hier, dass die Baender sie nicht mehr trennen
            const float q = peak[i].hz / peak[j].hz, n = std::round(q); if (n < 2 || n > 12 || std::abs(q / n - 1) > 0.015f) continue; const float r = peak[i].amp / peak[j].amp; if (r > 40) continue; if (n < 7) peak[j].body = std::max(peak[j].body, 0.5f * peak[i].amp); if (r > 14) continue;
            const float t = std::clamp((r - 0.7f) / 2.3f, 0.0f, 1.0f); peak[i].weight = std::min(peak[i].weight, 0.55f * t * t * (3 - 2 * t));
        }
    }
};

// Angeschlagene Klaenge: jeder Teilton ist ein Paar leicht verstimmter Schwingungen, eine klingt schnell ab, eine langsam. So schwebt und verklingt es wie bei echten Saiten.
struct Struck
{
    enum { Partials = 12, Osc = 2 * Partials }; alignas(16) float re[Osc] {}, im[Osc] {}, cr[Osc] {}, ci[Osc] {}; float hz = 0, thud = 0; int kind = -1;
    void clear() { std::fill(re, re + Osc, 0.0f); std::fill(im, im + Osc, 0.0f); hz = 0; thud = 0; kind = -1; }
    static float ratio(int kind, int i) { static const float ep[] { 1, 2, 3, 4, 7.1f, 14.2f }, bell[] { 1, 2.756f, 5.404f, 8.933f, 2.0f, 4.07f }; return kind == 0 ? float(i + 1) : i < 6 ? (kind == 1 ? ep[i] : bell[i]) : 0.0f; }
    void tune(int k, float f, double sr)
    {
        if (k == kind && std::abs(f - hz) < hz * 0.0002f) return; kind = k; hz = f; const float B = 0.00035f * std::pow(f / 261.6f, 1.4f) + 0.00008f;
        for (int i = 0; i < Partials; ++i)
        {
            const float q = ratio(k, i); float w = f * q * (k == 0 ? std::sqrt(1 + B * q * q) : 1.0f); const bool in = q > 0 && w < sr * 0.45; static const float ring[3] { 7.0f, 5.0f, 4.5f }; const float t60 = ring[k] * std::pow(261.6f / std::max(60.0f, f), k == 0 ? 0.75f : 0.4f) / (k == 0 ? 1 + 0.28f * float(i) : k == 1 ? (i < 2 ? 1.0f : i < 4 ? 2.5f : 11.0f) : 1 + 0.9f * float(i));
            for (int s = 0; s < 2; ++s) { const float d = s ? 1.00045f : 0.99975f, len = s ? t60 : t60 * 0.28f, a = float(6.283185307 * w * d / sr), m = in ? float(std::exp(-6.9 / (len * sr))) : 0.0f; cr[2 * i + s] = m * std::cos(a); ci[2 * i + s] = m * std::sin(a); }
        }
    }
    // vel 0..1. Der Schlag kommt zu dem hinzu, was noch klingt, der Ausgang springt dabei nicht.
    void strike(float vel, float bright)
    {
        const float loud = 0.25f + 0.75f * vel, hard = std::clamp(vel * 0.7f + bright * 0.05f, 0.05f, 1.2f), up = hz / 261.6f;
        for (int i = 0; i < Partials; ++i)
        {
            float a; if (kind == 0) { const float n = float(i + 1); a = std::pow(n, -0.75f) * std::exp(-n * std::pow(up, 0.45f) * (0.42f - 0.30f * hard)) * (0.35f + std::abs(std::sin(3.14159f * n / 7.6f))) * 1.25f; }
            else if (kind == 1) { const float e[] { 0.9f, 0.14f + 0.34f * hard, 0.05f + 0.16f * hard, 0.03f * hard, 0.20f * hard, 0.05f * hard }; a = i < 6 ? e[i] : 0.0f; } else { const float e[] { 0.8f, 0.45f * hard + 0.1f, 0.28f * hard, 0.12f * hard, 0.18f, 0.06f }; a = i < 6 ? e[i] : 0.0f; }
            re[2 * i] += 0.68f * a * loud; re[2 * i + 1] += 0.32f * a * loud;
        }
        thud = kind == 0 ? 0.10f * loud * hard : 0.0f;
    }
    float tick(float noise, float fade)
    {
        float y = 0; for (int i = 0; i < Osc; ++i) { const float a = re[i] * cr[i] - im[i] * ci[i], b = re[i] * ci[i] + im[i] * cr[i]; re[i] = a; im[i] = b; } for (int i = 0; i < Osc; ++i) y += im[i]; thud *= fade; return y + thud * noise;
    }
};

struct SynthVoices
{
    enum Sound { Pad, Organ, Strings, Brass, Piano, EPiano, Bells, NumSounds, NumWaves = Piano }; static constexpr int Voices = 16, Size = 2048, Mips = 9;
    // Eine Schwingung je Klang, je Oktave mit so vielen Obertoenen, wie unter die halbe Abtastrate passen. Entsteht einmal, nie im Audio-Thread.
    struct Tables { std::vector<float> t[NumWaves][Mips]; Tables(); }; static const Tables& tables() { static const Tables t; return t; }
    struct Voice { float hz = 0, goal = 0, amp = 0, hold = 0, level = 0, step = 0, weight = 0, sure = 1, ph[3] {}, inc[3] {}; int mip = 0, lost = 0, age = 0; bool used = false, held = false, choke = false; float mark = 0, scoop = 0; };
    struct Key { Struck string; float hz = 0, level = 0, step = 0; int ago = 0, away = 0; bool held = false, gone = false; };
    struct Try { float hz = 0; int hits = 0; bool seen = false; };
    struct Low { float a = 0, b = 0; float tick(float x, float g, float k) { const float h = (x - a * (g + k) - b) / (1 + g * (g + k)), v = a + g * h, y = b + g * v; a = v + g * h; b = y + g * v; return y; } };

    double sr = 48000; PartialEar ear; Voice v[Voices]; Try tries[PartialEar::MaxPeaks]; const Tables* wave = nullptr; std::vector<float> line[2]; int mask = 0, w = 0, hop = 64, sound = Pad; float ph1 = 0, ph2 = 0, sweep = 0, fc = 1000, wet = 0, dry = 1, swap = 1, even = 1; Low low[2][2]; uint32_t seed = 7; bool ringing = false, fresh = true;
    Pluck pick; SoloEar mono; Key key[12]; bool due = false; float last = 0; int alone = 0, crowd = 0; float bloom = 0, lift = 0, sway = 0, thudFade = 0.99f;      // nur fuer die neuen Klaenge und Regler: Anschlag, angeschlagene Toene, Vibrato
    float dice() { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / 16777216.0f; }
    void prepare(double s) { sr = s; ear.prepare(s); pick.prepare(s); mono.prepare(s); thudFade = float(std::exp(-1 / (s * 0.006))); hop = ear.D * PartialEar::Hop; wave = &tables(); int n = 1; while (n < int(sr * 0.04)) n <<= 1; mask = n - 1; for (auto& l : line) l.assign(size_t(n), 0.0f); reset(); }
    void reset() { ear.reset(); pick.reset(); mono.reset(); for (auto& k : key) k = {}; due = false; alone = crowd = 0; bloom = lift = sway = 0; for (auto& x : v) x = {}; for (auto& x : tries) x = {}; for (auto& l : line) std::fill(l.begin(), l.end(), 0.0f); keys = 0; for (auto& a : low) for (auto& b : a) b = {}; w = 0; ringing = false; fresh = true; swap = 1; even = 1; }
    static float cents(float a, float b) { return 1200 * std::abs(std::log2(a / b)); }

    void follow()
    {
        bool taken[PartialEar::MaxPeaks] {}; const float dt = float(hop / sr); for (auto& x : v) x.held = false;
        for (;;)      // naechste Paare zuerst
        {
            int bi = -1, bp = -1; float best = 80; for (int i = 0; i < Voices; ++i) if (v[i].used && ! v[i].held && ! v[i].choke) for (int p = 0; p < ear.count; ++p) if (! taken[p]) if (const float d = cents(ear.peak[p].hz, v[i].goal); d < best) { best = d; bi = i; bp = p; }
            if (bi < 0) break; taken[bp] = true; auto& x = v[bi]; const auto& p = ear.peak[bp]; x.held = true; x.lost = 0; ++x.age; x.hold = std::max(p.amp, x.hold * (1 - dt / 0.35f)); x.amp = p.body; x.weight += (p.weight - x.weight) * std::min(1.0f, dt / 0.012f);
            if (p.amp > 0.5f * x.hold) x.goal = p.hz;      // reisst der Ton ab, klingt nur noch das Filter nach: dessen Tonhoehe zaehlt nicht
        }
        for (auto& x : v) { if (x.used && ! x.held) ++x.lost; x.sure += ((x.held ? 1.0f : 0.0f) - x.sure) * std::min(1.0f, dt / 0.03f); }
        for (auto& t : tries) t.seen = false;
        for (int p = 0; p < ear.count; ++p)
        {
            if (taken[p] || ear.peak[p].weight <= 0.02f || ear.peak[p].body < 1.2e-3f) continue;      // Brummen und Rauschen spielen nicht mit
            const float hz = ear.peak[p].hz; Try* t = nullptr; for (auto& q : tries) if (q.hits && ! q.seen && cents(q.hz, hz) < 45) { t = &q; break; }
            if (! t) for (auto& q : tries) if (! q.hits) { t = &q; break; } if (! t) continue; t->hz = hz; t->seen = true; if (++t->hits < 5) continue; t->hits = 0; start(hz, ear.peak[p]);
        }
        for (auto& t : tries) if (! t.seen) t.hits = 0;
    }
    void start(float hz, const PartialEar::Peak& p)
    {
        for (auto& x : v) if (x.used && ! x.held && cents(x.goal, hz) < 270) x.choke = true;      // derselbe Finger ein, zwei Buende weiter: der alte Ton macht Platz
        int q = -1; for (int i = 0; i < Voices; ++i) if (! v[i].used) { q = i; break; } if (q < 0) { for (int i = 0; i < Voices; ++i) if (! v[i].held && (q < 0 || v[i].level < v[q].level)) q = i; if (q < 0) return; }
        auto& x = v[q]; x = {}; x.used = x.held = true; x.hz = x.goal = hz; x.amp = p.body; x.hold = p.amp; x.weight = p.weight; x.scoop = sound == Brass ? -0.45f : 0.0f; for (auto& a : x.ph) a = dice();
    }
    bool struck() const { return sound >= Piano; }
    // Klavier, E-Piano, Glocken. Ein falscher Anschlag faellt viel mehr auf als ein falscher Oberton in einer Flaeche, deshalb zaehlt bei einzelnen Toenen nur die einstimmige Erkennung.
    // Erst wenn sie keinen einzelnen Ton findet, ist es ein Akkord, und die Teilton-Stimmen schlagen an, sobald feststeht, dass sie keine Obertoene sind.
    bool near(float hz) const { int k = 0; while (k < ear.N - 1 && ear.f[k] < hz) ++k; if (k > 0 && hz - ear.f[k - 1] < ear.f[k] - hz) --k; return ear.mag[k] > 0.02f * ear.top; }      // klingt dort ueberhaupt etwas?
    void hammer(bool plucked, const float* p, float turn, bool on)
    {
        const float dt = float(hop / sr), since = float(pick.since) * dt, up = 1 - std::exp(-dt * 2.3f / std::max(0.003f, p[SyAttack])), down = 1 - std::exp(-dt * 4.0f / std::max(0.03f, p[SyRelease])), inv = 1.0f / float(hop); const int kind = sound - Piano;
        for (auto& x : v) if (x.used && ! x.held && x.lost > 12) x.used = false; const bool sounds = on && pick.loud() > (ringing ? -62.0f : -50.0f) && pick.fast > pick.peak * 0.0016; if (plucked) { due = true; for (auto& x : v) x.mark = x.amp; } if (since > 0.08f) due = false;
        float single = mono.note >= 0 && mono.blind == 0 && mono.agree >= 3 && mono.clear > 0.9f ? 440 * std::exp2((mono.note - 69) / 12) : 0.0f; if (single > 0 && single < 170 && ! near(single) && ! playing(single)) single = 0;      // sonst ist es der gemeinsame Unterton einer Quinte
        alone = single > 0 ? std::min(alone + 1, 1 << 20) : 0; crowd = single > 0 ? std::max(0, crowd - 2) : std::min(crowd + 1, 1 << 20);
        for (auto& k : key) k.held = false; const auto play = [&](float hz, bool again, bool strike)      // ohne strike wird ein schon klingender Ton nur gehalten: so loest ein Flackern der Erkennung nie einen neuen Anschlag aus
        {
            Key* k = nullptr; for (auto& q : key) if (q.hz > 0 && (! q.gone || (! strike && (alone < 2 || cents(hz, last) < 80))) && cents(q.hz, hz) < 80) { k = &q; break; } if (! k && ! strike) return; if (k) { k->gone = false; k->hz += (hz - k->hz) * std::min(1.0f, dt / 0.008f); k->held = true; k->away = 0; if (! again || float(k->ago) * dt < 0.07f) return; }
            else { for (auto& q : key) if (q.hz <= 0) { k = &q; break; } if (! k) { k = key; for (auto& q : key) if (q.level < k->level) k = &q; } *k = {}; k->hz = hz; k->held = true; k->string.clear(); }
            last = hz; k->string.tune(kind, k->hz * turn * (kind == 2 ? 2.0f : 1.0f), sr); k->string.strike(std::clamp(0.5f + (pick.hit - 0.5f) * (1 + p[SyTouch] * 0.1f), 0.05f, 1.0f), p[SyBright]); k->ago = 0;
        };
        const bool chord = sounds && alone < 2 && float(crowd) * dt > 0.03f;
        if (sounds && alone >= 2) { play(single, due && since > 0.014f, since < 0.13f || (alone >= 6 && cents(single, last) > 80)); if (since > 0.014f) due = false; }
        else if (chord)
        {
            float top = 0; const auto sure = [&](const Voice& x) { return x.used && x.held && ! x.choke && x.sure > 0.6f && x.weight > 0.6f && float(x.age) * dt > 0.015f; }; for (auto& x : v) if (sure(x)) top = std::max(top, x.amp);
            for (auto& x : v) if (sure(x))
            {
                bool over = x.amp < 0.2f * top; for (auto& y : v) if (! over && y.used && y.held && y.goal < 0.95f * x.goal && y.amp > 0.1f * top) { const float q = x.goal / y.goal, n = std::round(q); over = std::abs(q / n - 1) < 0.022f && (n > 2 || x.amp < 0.8f * y.amp); }      // Obertoene tieferer Saiten schlagen nicht an
                const bool again = since < 0.08f && x.mark > 0 && x.amp > 1.3f * x.mark; play(x.goal, again, ! over && since > (x.goal < 330 ? 0.026f : x.goal < 600 ? 0.050f : 0.065f) && since < 0.13f); if (again) x.mark = 1e9f;
            }
        }
        else if (sounds) for (auto& k : key) k.held = ! k.gone && k.away == 0;      // gerade unklar: nichts aendern
        ringing = false; float sum = 0;
        for (auto& k : key)
        {
            if (k.hz <= 0) continue; ++k.ago; k.away = k.held ? 0 : k.away + 1; if (! sounds || float(k.away) * dt > (chord ? 0.15f : 0.015f)) k.gone = true; const float want = k.gone ? 0.0f : 1.0f, next = k.level + (want - k.level) * (want > k.level ? up : down); if (k.gone && next < 3e-4f) { k = {}; k.string.clear(); continue; }
            k.step = (next - k.level) * inv; sum += next * next; ringing = true; k.string.tune(kind, k.hz * turn * (kind == 2 ? 2.0f : 1.0f), sr);
        }
        even += ((sum > 1 ? std::pow(sum, -0.25f) : 1.0f) - even) * std::min(1.0f, dt / 0.02f);
    }
    bool playing(float hz) const { for (auto& k : key) if (k.hz > 0 && ! k.gone && cents(k.hz, hz) < 80) return true; return false; }
    void steer(float attack, float release, float turn)
    {
        const float dt = float(hop / sr), up = 1 - std::exp(-dt * 2.3f / std::max(0.003f, attack)), down = 1 - std::exp(-dt * 4.0f / std::max(0.02f, release)), quick = 1 - std::exp(-dt / 0.02f), glide = 1 - std::exp(-dt / 0.010f), inv = 1.0f / float(hop); float sum = 0; ringing = false;      // was nur ab und zu aufflackert, traegt keine Stimme
        static const float cent[NumWaves][3] { { 0, 7.5f, -7.5f }, { 0, 0, 0 }, { 0, 5, -5 }, { 0, 6, -6 } };
        for (auto& x : v)
        {
            if (! x.used) continue; x.hz += (x.goal - x.hz) * glide; const float want = x.sure < 0.6f ? 0.0f : x.held && ! x.choke ? x.weight * std::min(1.7f, std::pow(x.amp * 25, 0.45f)) : x.lost > 0 && x.lost < 4 && ! x.choke ? x.level : 0.0f;
            const float k = want > x.level ? up : x.choke || (x.held && x.weight < 0.2f) ? quick : down, next = x.level + (want - x.level) * k; if (want <= 0 && next < 3e-4f) { x.used = false; x.level = 0; x.step = 0; continue; }
            x.step = (next - x.level) * inv; sum += next * next; ringing = true; float base = x.hz * (sound == Organ ? 0.5f : 1.0f); if (turn != 1) base *= turn; if (sound == Brass) { base *= std::exp2(x.scoop / 12); x.scoop *= std::exp(-dt / 0.022f); } for (int i = 0; i < 3; ++i) x.inc[i] = base * std::exp2(cent[sound][i] / 1200) / float(sr);
            int m = Mips - 1; while (m > 0 && base * float(1 << m) > sr * 0.42) --m; x.mip = m;
        }
        even += ((sum > 1 ? std::pow(sum, -0.25f) : 1.0f) - even) * std::min(1.0f, dt / 0.02f);
    }
    static float look(const std::vector<float>& t, float ph) { const float p = ph * Size; const int i = int(p); const float f = p - float(i); return t[size_t(i)] * (1 - f) + t[size_t(i + 1)] * f; }

    // p: siehe SynthKnob. what: Klang. Bei Gleiten, Anschlag, Resonanz, Vibrato und Oktave in Grundstellung klingen Flaeche, Orgel und Streicher bitgenau wie vor diesen Reglern. src: worauf gehoert wird, fehlt beim Nachklingen. on: eingeschaltet
    void process(float* l, float* r, int n, const float* p, const float* src, bool on, int want)
    { if (fresh || (want != sound && ! ringing)) sound = want; const float fsr = float(sr), kg = 1 - std::exp(-1 / (fsr * 0.008f)), vol = p[1] * 0.01f * 0.09f, thru = on ? p[2] * 0.01f : 1.0f; if (fresh) { wet = vol; dry = thru; fresh = false; fc = cutoff(p[5]); tune(); }
        static const float gain[NumSounds] { 1.25f, 1.0f, 1.1f, 1.0f, 1.5f, 2.2f, 2.4f }, damp[NumSounds] { 1.25f, 1.6f, 1.45f, 1.3f, 1.6f, 1.6f, 1.6f }; const float ring = p[SyReso] > 0 ? p[SyReso] * 0.11f : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x = src && on ? src[i] : 0.0f; pick.push(x); if (struck()) mono.push(x); if (ear.push(x))
            {
                const float dt = float(hop) / fsr; const bool plucked = pick.look(1000 * dt); if (plucked) lift = 1; lift *= std::exp(-dt / 0.24f); const float press = pick.hit * (sound == Brass ? 0.7f + 0.3f * lift : 0.25f + 0.75f * lift) * (ringing ? 1.0f : 0.0f); bloom += (press - bloom) * std::min(1.0f, dt / (press > bloom ? (sound == Brass ? 0.035f : 0.006f) : 0.03f));
                // bei Klavier und Glocken liegt das Filter ueber allem, mit Resonanz kommt es herunter und geht mit dem Anschlag
                float turn = 1; if (p[SyOctave] != 2) turn = std::exp2(p[SyOctave] - 2); if (p[SyVibrato] > 0) { sway += 5.3f * dt; if (sway >= 1) sway -= 1; turn *= std::exp2(p[SyVibrato] * 0.07f / 12 * std::sin(6.2831853f * sway)); }
                if (! on || ! src) ear.count = 0; follow(); if (struck()) hammer(plucked, p, turn, on && src); else steer(p[SyAttack], p[SyRelease], turn); show(); fc += (cutoff(p[5]) - fc) * 0.08f; open = 1; if (const float o = (sound == Brass ? 3.2f * bloom : 0.0f) + (! struck() ? p[SyTouch] * 0.3f * bloom : ring > 0 ? ring * (2.4f * bloom - 3.2f) : 0.0f); o != 0) open = std::exp2(o); sweep += 0.13f * float(hop) / fsr; if (sweep >= 1) sweep -= 1; tune(); }
            float a = 0, b = 0; swap += ((want == sound ? 1.0f : 0.0f) - swap) * kg; if (want != sound && swap < 0.002f) sound = want;
            if (struck()) { for (auto& q : key) if (q.hz > 0) { q.level += q.step; float s = q.string.tick(q.string.thud > 1e-5f ? 2 * dice() - 1 : 0.0f, thudFade); if (sound == EPiano) s = s * (1 + 0.22f * s) / (1 + 0.25f * s * s); a += s * q.level; } b = a; }
            else for (auto& q : v)
            {
                if (! q.used) continue; const auto& t = wave->t[sound][q.mip]; q.level += q.step; float s[3]; const int m = sound == Organ ? 1 : 3; for (int k = 0; k < m; ++k) { s[k] = look(t, q.ph[k]); q.ph[k] += q.inc[k]; if (q.ph[k] >= 1) q.ph[k] -= 1; }
                if (m == 1) { a += s[0] * q.level; b += s[0] * q.level; } else { a += (0.6f * s[0] + 0.8f * s[1] + 0.25f * s[2]) * q.level; b += (0.6f * s[0] + 0.25f * s[1] + 0.8f * s[2]) * q.level; }
            }
            const float k = gain[sound] * even * swap; const float dm = ring > 0 ? std::max(0.12f, damp[sound] - ring) : damp[sound]; a = low[0][1].tick(low[0][0].tick(a * k, g, 1.85f), g, dm); b = low[1][1].tick(low[1][0].tick(b * k, g, 1.85f), g, dm); widen(a, b);
            wet += (vol - wet) * kg; dry += (thru - dry) * kg; l[i] = l[i] * dry + a * wet; r[i] = r[i] * dry + b * wet;
        }
    }
    float g = 0.05f, open = 1; void tune() { const float f = float(sr); g = std::tan(3.14159265f * std::min(f * 0.4f, (open != 1 ? fc * open : fc) * (sound == Pad ? 1 + 0.16f * std::sin(6.2831853f * sweep) : 1.0f)) / f); }
    float cutoff(float h) const { static const float from[NumSounds] { 260, 420, 520, 130, 1100, 900, 1500 }; return std::min(float(sr) * 0.4f, from[sound] * std::exp2(h * 0.48f)); }
    // Breite: drei bewegte Abgriffe je Seite. Streicher tief und schnell (das Ensemble der alten Streichermaschinen), Flaeche langsam, Orgel wie ein ruhig drehender Lautsprecher
    void widen(float& a, float& b)
    {
        static const float slow[] { 0.35f, 0.8f, 0.62f, 0.5f, 0.2f, 0.9f, 0.3f }, fast[] { 0, 5.9f, 6.1f, 0, 0, 0, 0 }, deepS[] { 2.6f, 0.45f, 1.9f, 1.2f, 0.25f, 1.6f, 0.8f }, deepF[] { 0, 0.10f, 0.28f, 0, 0, 0, 0 }, mix[] { 0.55f, 0.5f, 0.85f, 0.45f, 0.22f, 0.5f, 0.4f }; const float ms = float(sr) * 0.001f;
        ph1 += slow[sound] / float(sr); if (ph1 >= 1) ph1 -= 1; ph2 += fast[sound] / float(sr); if (ph2 >= 1) ph2 -= 1; line[0][size_t(w)] = a; line[1][size_t(w)] = b;
        if ((w & 15) == 0) for (int t = 0; t < 3; ++t) for (int c = 0; c < 2; ++c) { const float q = float(t) / 3 + (c ? 0.17f : 0.0f); aim[c][t] = ms * (6 + deepS[sound] * std::sin(6.2831853f * (ph1 + q)) + deepF[sound] * std::sin(6.2831853f * (ph2 + q))); if (at[c][t] == 0) at[c][t] = aim[c][t]; move[c][t] = (aim[c][t] - at[c][t]) / 16; }
        float o[2] {}; for (int c = 0; c < 2; ++c) for (int t = 0; t < 3; ++t) { float& d = at[c][t]; d += move[c][t]; const int i = int(d); const float f = d - float(i); const auto& q = line[t == 2 ? 1 - c : c]; o[c] += q[size_t((w - i) & mask)] * (1 - f) + q[size_t((w - i - 1) & mask)] * f; }
        const float m = mix[sound], z = 1 - 0.45f * m; a = a * z + o[0] * m * 0.52f; b = b * z + o[1] * m * 0.52f; w = (w + 1) & mask;
    }
    float aim[2][3] {}, at[2][3] {}, move[2][3] {};
    std::atomic<int> keys { 0 };      // klingende Toene als Tastenbild fuer die Oberflaeche: Bit 0 = C
    void show() { int m = 0; if (struck()) { for (auto& k : key) if (k.hz > 20 && ! k.gone) m |= 1 << ((int(std::lround(69 + 12 * std::log2(k.hz / 440))) % 12 + 12) % 12); } else for (auto& x : v) if (x.used && x.held && x.weight > 0.6f && x.goal > 20) m |= 1 << ((int(std::lround(69 + 12 * std::log2(x.goal / 440))) % 12 + 12) % 12); keys = m; }
    int singing(float* hz, int max) const { int n = 0; for (auto& x : v) if (x.used && x.held && x.weight > 0.6f && n < max) hz[n++] = x.goal; return n; }
};
inline SynthVoices::Tables::Tables()
{
    for (int s = 0; s < NumWaves; ++s) for (int m = 0; m < Mips; ++m)
    {
        auto& x = t[s][m]; x.assign(size_t(Size + 1), 0.0f); double pow = 0; static const double bars[17] { 0, 0.55, 1, 0.42, 0.62, 0, 0.32, 0, 0.42, 0, 0.10, 0, 0.14, 0, 0, 0, 0.22 };      // Orgel: Zugriegel 16', 8', 5 1/3', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1', Grundschwingung eine Oktave tiefer
        for (int h = 1; h <= 256; ++h)
        {
            const double a = s == Organ ? (h <= 16 ? bars[h] : 0.0) : s == Pad ? 1.0 / h * (h % 2 ? 1.0 : 0.8) : 1.0 / h; if (a <= 0) continue; pow += a * a / 2; if (h > (1 << m)) continue; const double ph = s == Organ ? h * h * 0.9 : 0.0;
            for (int i = 0; i < Size; ++i) x[size_t(i)] += float(a * std::sin(6.283185307179586 * double((int64_t(h) * i) % Size) / Size + ph));
        }
        const float k = float(1 / std::sqrt(pow)); for (int i = 0; i < Size; ++i) x[size_t(i)] *= k; x[size_t(Size)] = x[0];
    }
}

// Der ganze Baustein: waehlt zwischen mehrstimmigen und einstimmigen Klaengen. Beim Wechsel der Art klingt der alte Klang kurz aus, dann faengt der neue an. Es rechnet immer nur einer.
struct SynthGuitar
{
    enum Sound { Pad, Organ, Strings, Lead, Square, Brass, Trumpet, Sax, Flute, Piano, EPiano, Bells, NumSounds }; SynthVoices many; SoloVoice one; bool solo = false, fresh = true; int what = 0, leave = 0; double sr = 48000;
    static bool single(int s) { return s == Lead || s == Square || (s >= Trumpet && s <= Flute); }
    static int inner(int s) { static const int t[NumSounds] { SynthVoices::Pad, SynthVoices::Organ, SynthVoices::Strings, SoloVoice::Lead, SoloVoice::Square, SynthVoices::Brass, SoloVoice::Trumpet, SoloVoice::Sax, SoloVoice::Flute, SynthVoices::Piano, SynthVoices::EPiano, SynthVoices::Bells }; return t[s]; }
    // Ausgangsstellung je Klang: Anschwellen, Ausklang, Gleiten
    static float feel(int s, int k) { static const float t[NumSounds][3] { { 0.15f, 0.8f, 40 }, { 0.15f, 0.8f, 40 }, { 0.15f, 0.8f, 40 }, { 0.005f, 0.12f, 40 }, { 0.005f, 0.12f, 60 }, { 0.04f, 0.25f, 40 }, { 0.03f, 0.12f, 30 }, { 0.03f, 0.15f, 40 }, { 0.05f, 0.2f, 30 }, { 0.005f, 0.6f, 40 }, { 0.005f, 0.6f, 40 }, { 0.005f, 3, 40 } }; return t[s][k == SyAttack ? 0 : k == SyRelease ? 1 : 2]; }
    void prepare(double s) { sr = s; many.prepare(s); one.prepare(s); reset(); } void reset() { many.reset(); one.reset(); fresh = true; leave = 0; }
    void process(float* l, float* r, int n, const float* p, const float* src, bool on)
    {
        const int want = std::clamp(int(p[SySound] + 0.5f), 0, NumSounds - 1); if (fresh) { fresh = false; what = want; solo = single(want); }
        if (want != what && single(want) == solo && ! solo) what = want;      // blendet selbst
        if (want != what) { if (leave <= 0) leave = int(sr * 0.05); float q[12]; std::copy(p, p + 12, q); q[SyLevel] = 0; run(l, r, n, q, src, on); leave -= n; if (leave <= 0) { if (single(want)) one.reset(); else many.reset(); what = want; solo = single(want); } return; }
        leave = 0; run(l, r, n, p, src, on);
    }
    void run(float* l, float* r, int n, const float* p, const float* src, bool on) { if (solo) one.process(l, r, n, p, src, on, inner(what)); else many.process(l, r, n, p, src, on, inner(what)); }
    int keys() const { return solo ? one.keys.load() : many.keys.load(); }
};
} // namespace gk
