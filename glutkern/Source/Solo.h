// Einstimmige Klaenge der Synth-Gitarre: Solo-Synth, Solo-Rechteck, Trompete, Saxofon, Floete. Ein Ton zur Zeit, Toene gleiten ineinander, das Filter oeffnet je nach Staerke
// des Anschlags. Gedacht fuer schnelle Laeufe, bei denen die mehrstimmigen Klaenge (Synth.h) verschwimmen. Kommt ohne JUCE aus. Wird aus Synth.h eingebunden.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace gk
{
// Regler der Synth-Gitarre, Reihenfolge wie in info(TSynth)
enum SynthKnob { SySound, SyLevel, SyGuitar, SyAttack, SyRelease, SyBright, SyTrim, SyGlide, SyTouch, SyReso, SyVibrato, SyOctave };

// Hoert den Anschlag und wie kraeftig er war. Das Anreissen ist hell, auch wenn der vorige Ton noch klingt.
struct Pluck
{
    double fast = 0, slow = 0, hiss = 0, hissSlow = 0, kf = 0, ks = 0, kh = 0; float before = 0, scale = 1, hit = 0, peak = 0; int since = 1 << 20;
    void prepare(double sr) { kf = 1 - std::exp(-1 / (sr * 0.006)); ks = 1 - std::exp(-1 / (sr * 0.045)); kh = 1 - std::exp(-1 / (sr * 0.002)); scale = float(sr / 48000); reset(); }
    void reset() { fast = slow = hiss = hissSlow = 0; before = hit = peak = 0; since = 1 << 20; }
    void push(float x) { const float d = (x - before) * scale; before = x; fast += (double(x) * x - fast) * kf; slow += (fast - slow) * ks; hiss += (double(d) * d - hiss) * kh; hissSlow += (hiss - hissSlow) * ks; }
    float loud() const { return float(10 * std::log10(fast + 1e-14)); }
    // alle paar Millisekunden. true: gerade wurde angeschlagen. hit (0..1) waechst noch 22 ms lang bis zur vollen Staerke
    bool look(float ms)
    {
        since = std::min(since + 1, 1 << 20); const float now = loud(); bool struck = false; if (now > -50 && since * ms > 45 && ((hiss > 2.8 * hissSlow && fast > 1.1 * slow) || fast > 1.9 * slow)) { struck = true; since = 0; hit = 0; peak = float(fast); }
        if (since * ms < 22) hit = std::max(hit, std::clamp((now + 42) / 26, 0.05f, 1.0f)); peak = std::max(peak * (1 - ms / 3000), float(fast)); return struck;
    }
};

// Tonhoehe des gespielten Tons, etwa alle 2,7 ms: Aehnlichkeit des Signals mit sich selbst, dazu der Anschlag
struct SoloEar
{
    static constexpr int Size = 1024, MaxLag = 200, MinWin = 64, Hop = 32;      // tiefster Ton rund 60 Hz. Tiefer zu suchen hiesse, bei Powerchords den gemeinsamen Unterton zu finden
    double fs = 12000, sr = 48000; int D = 4, dc = 0, hc = 0, w = 0; float ring[Size] {}, s[MaxLag + 2] {}; double lc[2][5] {}, ls[2][2] {};
    float note = -1, last = -1, clear = 0; int agree = 0, blind = 0;
    void prepare(double rate)
    {
        sr = rate; D = std::max(1, int(std::lround(sr / 12000))); fs = sr / D; static const double q[] { 0.54, 1.31 };
        for (int k = 0; k < 2; ++k) { const double o = 6.283185307179586 * 2600 / sr, co = std::cos(o), al = std::sin(o) / (2 * q[k]), a0 = 1 + al; lc[k][0] = lc[k][2] = (1 - co) / 2 / a0; lc[k][1] = (1 - co) / a0; lc[k][3] = -2 * co / a0; lc[k][4] = (1 - al) / a0; } reset();
    }
    void reset() { std::fill(ring, ring + Size, 0.0f); for (auto& a : ls) a[0] = a[1] = 0; dc = hc = w = agree = blind = 0; note = last = -1; clear = 0; }
    // true: eine Messung ist fertig. note ist die MIDI-Nummer mit Nachkommastellen oder -1, agree zaehlt die Messungen in Folge, die sich einig sind
    bool push(float in)
    {
        double x = in + 1e-20; for (int k = 0; k < 2; ++k) { const double o = lc[k][0] * x + ls[k][0]; ls[k][0] = lc[k][1] * x - lc[k][3] * o + ls[k][1]; ls[k][1] = lc[k][2] * x - lc[k][4] * o; x = o; }
        if (++dc < D) return false; dc = 0; ring[w] = float(x); w = (w + 1) & (Size - 1); if (++hc < Hop) return false; hc = 0;
        note = measure(); if (note >= 0) blind = 0; else if (clear > 0 && ++blind > 3) note = chord(); agree = note < 0 ? 0 : last >= 0 && std::abs(note - last) < 0.6f ? agree + 1 : 1; last = note; return true;
    }
    float measure()
    {
        float x[2 * MaxLag + 4]; const int N = 2 * MaxLag + 2; for (int i = 0; i < N; ++i) x[i] = ring[(w - 1 - i) & (Size - 1)];      // x[0] ist das neueste
        const int lo = std::max(6, int(fs / 1450)); float top = 0, sum[2 * MaxLag + 4]; clear = 0; sum[0] = 0; for (int i = 0; i < N; ++i) sum[i + 1] = sum[i] + x[i] * x[i]; if (sum[MinWin] < 4.0e-7f * MinWin) return -1;
        for (int t = lo - 1; t <= MaxLag; ++t) { const int W = std::max((int) MinWin, t); const float* y = x + t; float q[8] {}; int i = 0; for (; i + 8 <= W; i += 8) for (int j = 0; j < 8; ++j) q[j] += x[i + j] * y[i + j]; float r = 0; for (; i < W; ++i) r += x[i] * y[i]; for (float a : q) r += a; s[t] = 2 * r / (sum[W] + sum[t + W] - sum[t] + 1e-12f); }
        const auto peak = [&](int t) { return s[t] >= s[t - 1] && s[t] > s[t + 1]; }; const auto high = [&](int t) { const float a = s[t - 1], b = s[t], c = s[t + 1], d = a - 2 * b + c; return std::min(1.0f, d < -1e-9f ? b - 0.125f * (a - c) * (a - c) / d : b); };      // Gipfelhoehe zwischen den Messpunkten: sonst verliert ein hoher Ton gegen seine untere Oktave
        for (int t = lo; t < MaxLag; ++t) if (peak(t)) top = std::max(top, high(t)); clear = top; if (top < 0.80f) return -1;
        for (int t = lo; t < MaxLag; ++t) if (peak(t) && high(t) > 0.92f * top)
        {
            const auto fine = [&](int q) { const float a = s[q - 1], b = s[q], c = s[q + 1], d = a - 2 * b + c; return double(q) + (d < -1e-9f ? 0.5 * (a - c) / d : 0.0); }; double per = fine(t);
            for (int k = 2; k * per < 110; ++k) { int q = int(std::lround(k * per)); if (q + 2 >= MaxLag) break; if (s[q + 1] > s[q]) ++q; else if (s[q - 1] > s[q]) --q; if (! peak(q) || s[q] < 0.9f) break; per = fine(q) / k; }      // hohe Toene ueber mehrere Perioden genauer bestimmen
            return float(69 + 12 * std::log2(fs / per / 440.0));
        }
        return -1;
    }
    // Kein einzelner Ton: eine Quinte (Powerchord) hat einen gemeinsamen Unterton, eine Oktave unter dem Grundton. Gespielt wird dann der Grundton.
    float chord()
    {
        const int lo = MaxLag - 8, hi = 400; float x[2 * 400 + 4], sum[2 * 400 + 4], c[hi - lo + 2]; const int N = 2 * hi + 2; sum[0] = 0; for (int i = 0; i < N; ++i) { x[i] = ring[(w - 1 - i) & (Size - 1)]; sum[i + 1] = sum[i] + x[i] * x[i]; } int best = -1; float top = 0.90f;
        for (int t = lo; t <= hi; ++t) { const float* y = x + t; float q[8] {}; int i = 0; for (; i + 8 <= t; i += 8) for (int j = 0; j < 8; ++j) q[j] += x[i + j] * y[i + j]; float r = 0; for (; i < t; ++i) r += x[i] * y[i]; for (float a : q) r += a; c[t - lo] = 2 * r / (sum[t] + sum[2 * t] - sum[t] + 1e-12f); }
        for (int t = lo + 1; t < hi; ++t) if (const float v = c[t - lo]; v > top && v >= c[t - lo - 1] && v > c[t - lo + 1]) { top = v; best = t; } if (best < 0) return -1;
        const float a = c[best - lo - 1], b = c[best - lo], d = c[best - lo + 1], e = a - 2 * b + d; return float(81 + 12 * std::log2(fs / (best + (e < -1e-9f ? 0.5 * (a - d) / e : 0.0)) / 440.0));
    }
};

struct SoloVoice
{
    enum Sound { Lead, Square, Trumpet, Sax, Flute, NumSounds };
    struct Bell { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x = 0, y = 0; void set(float sr, float hz, float q, float db) { const float A = std::pow(10.0f, db / 40), w = 6.2831853f * hz / sr, al = std::sin(w) / (2 * q), c = std::cos(w), n = 1 / (1 + al / A); b0 = (1 + al * A) * n; b1 = a1 = -2 * c * n; b2 = (1 - al * A) * n; a2 = (1 - al / A) * n; } float tick(float v) { const float o = b0 * v + x; x = b1 * v - a1 * o + y; y = b2 * v - a2 * o; return o; } };
    SoloEar ear; Pluck pick; double sr = 48000; int hop = 128, silent = 1 << 20, lost = 1 << 20, held = 0, sound = Lead; bool open = false, fresh = true;
    // cur ist der gehoerte Ton, off der Rest des Gleitens, bend der Ansatz der Blaeser
    float cur = 57, off = 0, bend = 0, level = 0, step = 0, env = 0, lift = 0, fc = 500, fcStep = 0, res = 0, wet = 0, dry = 1, sway = 0, drift = 0, ph[3] { 0.1f, 0.6f, 0.3f }, inc[3] {}, z[4] {}, air[2] {}, airF = 0.1f; uint32_t seed = 5; Bell body[2][3];
    std::atomic<int> keys { 0 }, tone { -1 };      // klingender Ton fuer die Oberflaeche: Bit 0 = C, dazu die MIDI-Nummer

    void prepare(double s)
    {
        sr = s; ear.prepare(s); pick.prepare(s); hop = ear.D * SoloEar::Hop; static const float f[2][3][3] { { { 480, 1.0f, 2 }, { 1250, 1.1f, 8 }, { 2600, 1.4f, 4 } }, { { 560, 1.6f, 6 }, { 1450, 2.0f, 7 }, { 2900, 2.0f, 5 } } };
        for (int k = 0; k < 2; ++k) for (int i = 0; i < 3; ++i) body[k][i].set(float(s), f[k][i][0], f[k][i][1], f[k][i][2]); reset();
    }
    void reset() { ear.reset(); pick.reset(); silent = lost = 1 << 20; held = 0; open = false; fresh = true; level = step = env = lift = off = bend = fcStep = 0; std::fill(z, z + 4, 0.0f); air[0] = air[1] = 0; for (auto& a : body) for (auto& b : a) b.x = b.y = 0; keys = 0; tone = -1; }

    // alle 2,7 ms: Anschlag, Ton, Stille, daraus Tonhoehe, Lautstaerke und Filter
    void listen(const float* p, bool on)
    {
        const float dt = float(hop / sr), ms = 1000 * dt; lost = std::min(lost + 1, 1 << 20); const bool wind = sound >= Trumpet;
        if (pick.look(ms)) { lift = 1; if (wind) bend = -0.5f; } const float since = float(pick.since) * ms; const bool sounds = pick.loud() > (open ? -62.0f : -50.0f) && pick.fast > pick.peak * 0.0016;      // 28 dB unter dem Anschlag ist der Ton zu Ende
        if (on && ear.note >= 0 && sounds)
        {
            const float d = ear.note - cur, a = std::abs(d), murky = std::clamp((0.97f - ear.clear) / 0.08f, 0.0f, 1.0f);      // klingen mehrere Saiten, schwankt die Messung: dann zaehlt sie traeger
            if (! open && level < 0.05f) { if (ear.agree >= 2) { cur = ear.note; off = 0; held = 0; open = true; lost = 0; } }
            else if (a < 0.8f) { cur += d * std::min(1.0f, dt / (0.005f + 0.045f * murky)); open = true; lost = 0; }      // Bending und Vibrato der Gitarre gehen ohne Gleiten mit
            else
            {
                const bool odd = std::abs(a - 12) < 0.7f || std::abs(a - 19) < 0.7f || a > 20; const int need = (since < 90 ? (odd ? 3 : 2) : odd ? 9 : 4) + int(murky * 5);      // ohne neuen Anschlag ist ein Sprung um eine Oktave meist ein Hoerfehler
                if (ear.agree >= need) { off += cur - ear.note; cur = ear.note; open = true; lost = 0; if (since > 60) lift = std::max(lift, 0.5f); }      // gebundene Toene oeffnen das Filter halb
            }
        }
        silent = sounds ? 0 : std::min(silent + 1, 1 << 20); if (! on || silent * ms > 12 || lost * ms > 130) open = false; held = open ? std::min(held + 1, 1 << 20) : 0;
        const float glide = p[SyGlide] * 0.001f / 3; off = glide < 0.0015f ? 0 : off * std::exp(-dt / glide); bend *= std::exp(-dt / 0.018f);
        // Lautstaerke: steht wie bei einem Synthesizer, folgt dem Anschlag und dem Verklingen der Saite nur wenig
        const float stay = std::pow(std::clamp(float(pick.fast) / (pick.peak + 1e-12f), 0.0f, 1.0f), 0.10f), goal = open ? (0.62f + 0.38f * pick.hit) * stay : 0.0f;
        const float k = 1 - std::exp(-dt / (goal > level ? std::max(0.003f, p[SyAttack] / 2.3f) : open ? 0.030f : std::max(0.008f, p[SyRelease] / 4))), next = goal == 0 && level < 2e-4f ? 0.0f : level + (goal - level) * k; step = (next - level) / float(hop);
        // Filter: der Anschlag reisst es auf, danach faellt es zurueck. Blaeser bleiben offener stehen, bei ihnen kommt die Helligkeit mit dem Druck.
        lift *= std::exp(-dt / 0.24f); const float want = pick.hit * (wind ? 0.72f + 0.28f * lift : 0.25f + 0.75f * lift); env += (want - env) * std::min(1.0f, dt / (want > env ? (wind ? 0.030f : 0.0045f) : 0.02f));
        sway += 5.3f * dt; if (sway >= 1) sway -= 1; drift += 0.37f * dt; if (drift >= 1) drift -= 1; const float late = std::clamp((float(held) * ms - 250) / 350, 0.0f, 1.0f), shake = std::sin(6.2831853f * sway) * (p[SyVibrato] * 0.07f + (wind ? 0.13f * late : 0.0f));
        const float n = cur + off + bend + shake + 12 * (p[SyOctave] - 2) + (sound == Flute ? 12.0f : 0.0f), hz = 440 * std::exp2((n - 69) / 12);
        static const float base[] { 110, 110, 150, 190, 300 }, touch[] { 3.0f, 2.4f, 3.4f, 2.2f, 0.8f }, track[] { 0.5f, 0.5f, 0.8f, 0.55f, 0.7f }; const float oct = p[SyBright] * 0.52f + std::max(0.0f, touch[sound] + p[SyTouch] * 0.3f) * env + std::min(0.0f, touch[sound] + p[SyTouch] * 0.3f) * env + (n - 57) / 12 * track[sound], f = std::clamp(base[sound] * std::exp2(oct), 60.0f, float(std::min(sr * 0.40, 16000.0)));
        fcStep = (f - fc) / float(hop); if (level <= 0 && step == 0) { fc = f; fcStep = 0; } airF = std::min(0.9f, 6.2831853f * std::min(hz * 2, 6000.0f) / float(sr));
        static const float cent[] { 4, -4, -1200 }; for (int i = 0; i < 3; ++i) inc[i] = std::min(0.45f, hz * std::exp2(cent[i] / 1200) / float(sr)); const int m = open ? int(std::lround(cur)) : -1; tone = m; keys = m < 0 ? 0 : 1 << (m % 12);
    }
    static float blep(float t, float d) { if (t < d) { t /= d; return t + t - t * t - 1; } if (t > 1 - d) { t = (t - 1) / d; return t * t + t + t + 1; } return 0; }
    static float saw(float t, float d) { return 2 * t - 1 - blep(t, d); }
    static float pulse(float t, float d, float w) { const float u = t < w ? t + 1 - w : t - w; return 0.5f * (saw(t, d) - saw(u, d)) + 0.5f - w; }
    float noise() { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / 8388608.0f - 1; }

    // what: Klang, steht fest, solange der Baustein ihn nicht wechselt. src: worauf gehoert wird, fehlt beim Nachklingen. on: eingeschaltet
    void process(float* l, float* r, int n, const float* p, const float* src, bool on, int what)
    {
        sound = what; static const float own[] { 1.0f, 0.9f, 0.5f, 0.6f, 0.2f }, trim[] { 2.25f, 2.4f, 1.5f, 1.45f, 1.4f }; const float fsr = float(sr), kg = 1 - std::exp(-1 / (fsr * 0.008f)), vol = p[SyLevel] * 0.01f * 0.17f * trim[sound], thru = on ? p[SyGuitar] * 0.01f : 1.0f, k = std::min(3.8f, own[sound] + p[SyReso] * 0.28f); if (fresh) { wet = vol; dry = thru; res = k; fresh = false; }
        const float pi = 3.14159265f / fsr;
        for (int i = 0; i < n; ++i)
        {
            const float x = src && on ? src[i] : 0.0f; pick.push(x); if (ear.push(x)) listen(p, on && src); float y = 0; wet += (vol - wet) * kg; dry += (thru - dry) * kg; res += (k - res) * kg;
            if (level > 0 || step > 0)
            {
                level = std::max(0.0f, level + step); fc += fcStep; float m = 0;
                switch (sound)
                {
                    case Square: m = 0.55f * (pulse(ph[0], inc[0], 0.5f) + pulse(ph[1], inc[1], 0.5f - 0.12f * std::sin(6.2831853f * drift))) + 0.12f * saw(ph[2], inc[2]); break;
                    case Trumpet: m = 0.85f * saw(ph[0], inc[0]); break;
                    case Sax: m = 0.55f * saw(ph[0], inc[0]) + 0.55f * pulse(ph[0], inc[0], 0.27f) + 0.05f * noise(); break;
                    case Flute: { const float a = 6.2831853f * ph[0], h = env; air[0] += airF * (noise() - air[0]); air[1] += airF * 0.4f * (air[0] - air[1]); m = 0.8f * std::sin(a) + (0.10f + 0.28f * h) * std::sin(2 * a) + 0.14f * h * std::sin(3 * a) + 0.03f * std::sin(4 * a) + (0.16f + 0.5f * lift * lift) * (air[0] - air[1]); break; }
                    default: m = 0.42f * (saw(ph[0], inc[0]) + saw(ph[1], inc[1])) + 0.5f * pulse(ph[2], inc[2], 0.5f);
                }
                for (int q = 0; q < 3; ++q) { ph[q] += inc[q]; if (ph[q] >= 1) ph[q] -= 1; }
                // vier Stufen Tiefpass mit Rueckkopplung, die Saettigung haelt die Resonanz im Zaum
                const float g = std::tan(pi * std::min(fc, fsr * 0.42f)), G = g / (1 + g), S = (G * G * G * z[0] + G * G * z[1] + G * z[2] + z[3]) / (1 + g); float u = std::tanh((m * (1 + 0.45f * res) - res * S) / (1 + res * G * G * G * G)); for (int q = 0; q < 4; ++q) { const float v = (u - z[q]) * G; u = v + z[q]; z[q] = u + v; }
                if (sound == Trumpet || sound == Sax) for (auto& b : body[sound == Sax]) u = b.tick(u); y = u * level;
            }
            l[i] = l[i] * dry + y * wet; r[i] = r[i] * dry + y * wet;
        }
    }
};
} // namespace gk
