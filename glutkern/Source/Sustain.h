// Endlos-Sustain: haelt den gespielten Ton am Leben und laesst ihn auf Wunsch langsam in ein Feedback kippen. Jeder Teilton der Saite bekommt einen Sinus, der in
// Tonhoehe und Phase an ihm haengt und nur ergaenzt, was die Saite verliert. Solange sie klingt, gehen Bendings und Vibrato deshalb mit, und es gibt keine Schleife und kein
// verstaerktes Rauschen. Wird die Saite abgedaempft, faellt ihr Pegel viel schneller als beim Ausklingen: dann endet auch der gehaltene Ton. Kommt ohne JUCE aus.
#pragma once
#include "Synth.h"

namespace gk
{
struct Sustainer
{
    enum Knob { Hold, Onset, Howl, After, Into, Release, Level }; static constexpr int Max = 32, Past = 64; static constexpr float Least = 2.0e-5f;      // darunter ist von der Saite nichts mehr zu hoeren
    struct Voice
    {
        float hz = 0, mean = 0, amp = 0, keep = 0, age = 0, life = 0, seen = 0, past[Past] {}, before = 0, low = -1, wob = 0, wobHz = 0.3f, cx = 1, cy = 0, lx = 0, ly = 0; int slide = 0; bool used = false, going = false, made = false;
    };
    double sr = 48000; int hop = 64; PartialEar ear; Voice v[Max]; SynthVoices::Try tries[PartialEar::MaxPeaks]; uint32_t seed = 9;
    alignas(16) float ox[Max], oy[Max], rx[Max], ry[Max], ux[Max], uy[Max], g[Max], gs[Max], z[6][Max]; float kz = 0.002f;
    float hp = 0, lp = 0, khp = 0, klp = 0, pow = 0, sum = 0, level[Past] {}, here = 0, powHere = 0, share[Past] {}, calm = 0, howl = 0; int shut = 0, at = 0, cnt = 0, root = -1, lead = -1, falling = 0, struck = 0, tidy = 0; std::atomic<float> showHold { 0 }, showHowl { 0 };

    float dice() { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / 16777216.0f; }
    static float cents(float a, float b) { return 1200 * std::abs(std::log2(a / b)); }
    void prepare(double s) { sr = s; ear.prepare(s); hop = ear.D * PartialEar::Hop; const float w = 6.2831853f / float(sr); kz = 1 - std::exp(-w * 16); khp = 1 - std::exp(-w * 70); klp = 1 - std::exp(-w * 1800); reset(); }
    void reset()
    {
        ear.reset(); for (auto& x : v) x = {}; for (auto& x : tries) x = {}; for (auto* a : { ox, oy, rx, ry, ux, uy, g, gs, z[0], z[1], z[2], z[3], z[4], z[5] }) std::fill(a, a + Max, 0.0f); std::fill(level, level + Past, 0.0f); std::fill(share, share + Past, 0.0f); here = powHere = 0; shut = 0;
        hp = lp = pow = sum = calm = howl = 0; at = cnt = falling = struck = tidy = 0; root = lead = -1; showHold = showHowl = 0;
    }
    void drop(int i) { v[i] = {}; g[i] = gs[i] = 0; if (i == root) root = -1; if (i == lead) lead = -1; }
    int begin(float hz, float amp)
    {
        int q = -1; for (int i = 0; i < Max; ++i) if (! v[i].used) { q = i; break; }
        if (q < 0) { for (int i = 0; i < Max; ++i) if (i != root && i != lead && (q < 0 || v[i].keep < v[q].keep)) q = i; if (q < 0 || v[q].keep > amp) return -1; drop(q); }
        auto& x = v[q]; x.used = true; x.hz = x.mean = hz; x.wob = dice(); x.wobHz = 0.12f + 0.5f * dice(); ox[q] = 1; oy[q] = 0; for (auto& a : z) a[q] = 0; ux[q] = 1; uy[q] = 0; g[q] = gs[q] = 0; turn(q); return q;
    }
    void turn(int i) { const float w = 6.2831853f * v[i].hz / float(sr); rx[i] = std::cos(w); ry[i] = std::sin(w); const float m = 1.5f - 0.5f * (ox[i] * ox[i] + oy[i] * oy[i]); ox[i] *= m; oy[i] *= m; }
    static bool kin(float a, float b) { const float q = a > b ? a / b : b / a, n = std::round(q); return n <= 16 && std::abs(q / n - 1) < 0.012f; }

    // Wie laut die Gitarre insgesamt ist: erkennt Anschlaege und das Abdaempfen
    void hear()
    {
        const float dt = float(hop / sr); pow += (sum / float(hop) - pow) * std::min(1.0f, dt / 0.010f); sum = 0; const float ago = level[(at + Past - 60) % Past], near = level[(at + Past - 20) % Past]; level[at] = pow;
        falling = ago > 3.0e-6f && pow < 0.10f * ago ? 90 : std::max(0, falling - 1); struck = pow > 4 * near && pow > 4.0e-7f ? 30 : std::max(0, struck - 1);
        powHere += (here / float(hop) - powHere) * std::min(1.0f, dt / 0.010f); here = 0; share[at] = powHere / (pow + 1e-12f); shut = share[at] < 0.15f * share[(at + Past - 60) % Past] ? 250 : std::max(0, shut - 1);      // ein Gate davor hat zugemacht: das ist kein Abdaempfen
    }
    void match()
    {
        bool taken[PartialEar::MaxPeaks] {}; bool held[Max] {}; const float dt = float(hop / sr);
        for (;;)
        {
            int bi = -1, bp = -1; float best = 80; for (int i = 0; i < Max; ++i) if (v[i].used && ! held[i]) for (int p = 0; p < ear.count; ++p) if (! taken[p]) if (const float d = cents(ear.peak[p].hz, v[i].hz); d < best) { best = d; bi = i; bp = p; }
            if (bi < 0) break; taken[bp] = held[bi] = true; auto& x = v[bi]; if (x.made || x.going) continue;
            if (best > 18 && ear.peak[bp].amp > 0.4f * x.amp && x.amp > 4 * Least) x.hz += (ear.peak[bp].hz - x.hz) * std::min(1.0f, dt / 0.010f);      // Bending: grob nachfuehren, fein macht es die Phase
        }
        for (int i = 0; i < Max; ++i) if (v[i].used) v[i].seen += ((held[i] ? 1.0f : 0.0f) - v[i].seen) * dt / 0.08f;
        for (auto& t : tries) t.seen = false;
        for (int p = 0; p < ear.count; ++p)
        {
            if (taken[p] || ear.peak[p].body < 1.2e-3f) continue; const float hz = ear.peak[p].hz; SynthVoices::Try* t = nullptr; for (auto& q : tries) if (q.hits && ! q.seen && cents(q.hz, hz) < 45) { t = &q; break; }
            if (! t) for (auto& q : tries) if (! q.hits) { t = &q; break; } if (! t) continue; t->hz = hz; t->seen = true; if (++t->hits < 5) continue; t->hits = 0; begin(hz, ear.peak[p].amp);
        }
        for (auto& t : tries) if (! t.seen) t.hits = 0;
    }
    // Ein Ton gilt als abgedaempft, wenn die Gitarre insgesamt abreisst oder die Mehrheit seiner Teiltoene zugleich. Ein einzelner kann auch nur schweben, der muss laenger wegbleiben.
    void watch()
    {
        const float dt = float(hop / sr);
        for (int i = 0; i < Max; ++i)
        {
            auto& x = v[i]; if (! x.used) continue; const float ago = x.past[(at + Past - 60) % Past]; x.past[at] = x.amp;
            if (shut) { x.low = -1; continue; } if (x.low < 0) { if (ago > 5 * Least && x.amp < 0.30f * ago) { x.low = 0; x.before = ago; } } else { x.low += dt; if (x.amp > 0.5f * x.before) x.low = -1; }
        }
        float whole = 0, lost = 0; for (auto& x : v) if (x.used && ! x.made) { const float w = x.low >= 0 ? x.before : x.amp; whole += w; if (x.low >= 0 && x.low < 0.2f) lost += w; } const bool quiet = whole > 8 * Least && lost > 0.6f * whole;      // was noch zu hoeren war, ist weg: dann enden auch die Teiltoene, die schon vorher unhoerbar waren
        for (int i = 0; i < Max; ++i)
        {
            auto& x = v[i]; if (! x.used || x.going || x.age <= 0) continue; const bool gone = x.amp < std::max(2 * Least, 0.004f * x.keep); bool end = gone && x.low < 0 && (falling || struck || quiet);
            if (x.low >= 0 && x.low < 0.3f) { float all = 0, down = 0; for (auto& y : v) if (y.used && ! y.made && kin(x.hz, y.hz)) { const float w = y.low >= 0 ? y.before : y.amp; all += w; if (y.low >= 0 && y.low < 0.15f) down += w; } end |= falling > 0 || down > 0.6f * all || x.low > 0.25f; }
            if (x.made) end = root < 0 || v[root].going; if (end) { x.going = true; if (x.low >= 0) x.low = 0.3f; }
        }
    }
    float rate(float hold) const { const float u = 1 - hold * 0.01f; return std::exp(-float(hop / sr) * 0.1151f * 14 * u * std::sqrt(u)); }
    void steer(const float* p, bool on)
    {
        const float dt = float(hop / sr), fade = rate(p[Hold]), part = std::min(1.0f, p[Hold] * 0.1f), end = std::exp(-dt * 4.6f / std::max(0.02f, p[Release])); float top = 0, all = 0, real = 0, best = 0; for (auto& x : v) if (x.used && ! x.made) best = std::max(best, x.keep);
        for (int i = 0; i < Max; ++i)
        {
            auto& x = v[i]; if (! x.used) continue; const float cx = z[4][i], cy = z[5][i], a = 2 * std::sqrt(cx * cx + cy * cy); const bool clear = a > 1.0e-4f && a > 0.01f * x.keep && x.low < 0; x.amp = a;
            if (clear && ! x.made)
            {
                const float d = std::atan2(cy * x.lx - cx * x.ly, cx * x.lx + cy * x.ly) / (6.2831853f * dt); x.hz += std::clamp(d, -12.0f, 12.0f) * dt / 0.050f; x.mean += (x.hz - x.mean) * dt / 0.15f;
                const float k = std::min(1.0f, dt / 0.015f); x.cx += (2 * cx / a - x.cx) * k; x.cy += (2 * cy / a - x.cy) * k; const float m = std::sqrt(x.cx * x.cx + x.cy * x.cy); if (m > 1e-3f) { ux[i] = x.cx / m; uy[i] = x.cy / m; }
            }
            else if (! x.made) x.hz += (x.mean - x.hz) * std::min(1.0f, dt / 0.03f);      // die Saite ist nicht mehr zu hoeren: letzte ruhige Tonhoehe
            x.lx = cx; x.ly = cy;
            if (! on) x.going = true;
            if (x.going) { x.keep *= end; if (x.low >= 0 && x.amp < x.keep) x.keep = std::min(x.keep, std::max(x.amp, x.keep)); if (on && ! x.made && x.low < 0 && a > 1.5f * x.keep && a > 8 * Least) { x.going = false; x.age = dt; x.keep = a; } }      // neu angeschlagen
            else if (x.made) x.age += dt;
            else
            {
                if (a > 1.6f * x.keep && x.age > 0.03f) x.age = 0; x.age += dt;
                if (x.age < p[Onset]) x.keep = a > x.keep ? a : x.keep + (a - x.keep) * std::min(1.0f, dt / 0.05f); else { x.keep *= fade; if (a > x.keep) x.keep += (a - x.keep) * std::min(1.0f, dt / 0.03f); if (x.age - dt < p[Onset] && (x.seen < 0.5f || x.keep < std::max(6.0e-4f, 0.02f * best))) x.going = true; }
            }
            top = std::max(top, x.keep);
        }
        for (int i = 0; i < Max; ++i) { auto& x = v[i]; if (x.used) x.life += dt; if (x.used && x.life > 0.08f && ! x.made && x.keep < std::max(Least, 0.004f * top) && x.amp < 2 * std::max(Least, 0.004f * top) && g[i] < Least) drop(i); else if (x.used && x.made && x.going && g[i] < Least) drop(i); else if (x.used) { all += x.made ? 0 : x.keep * x.keep; real += x.made ? 0 : x.amp * x.amp; } }
        if (++tidy >= 16) { tidy = 0; for (int i = 0; i < Max; ++i) for (int j = 0; j < i; ++j) if (v[i].used && v[j].used && ! v[i].made && ! v[j].made && std::abs(v[i].hz - v[j].hz) < 3) v[v[i].keep < v[j].keep ? i : j].going = true; }
        tip(p, std::sqrt(all)); const float much = p[Howl] * 0.01f, duck = 1 - 0.85f * much * howl; bool any = false;
        for (int i = 0; i < Max; ++i)
        {
            auto& x = v[i]; if (! x.used) { gs[i] = 0; g[i] = 0; continue; } any = true; x.wob += x.wobHz * dt; if (x.wob >= 1) x.wob -= 1;
            float want = x.keep * duck; if (i == lead) want = x.made ? x.keep : x.keep + std::max(0.0f, much * 1.15f * std::sqrt(all) - x.keep) * howl;
            want = x.age < p[Onset] && ! x.going && i != lead ? 0.0f : std::max(0.0f, want * (1 + 0.07f * std::sin(6.2831853f * x.wob)) - x.amp) * part; const float next = g[i] + (want - g[i]) * std::min(1.0f, dt / 0.012f); gs[i] = (next - g[i]) / float(hop); turn(i);
        }
        showHold = any && all > 1e-8f ? std::clamp(1 - std::sqrt(real / all), 0.0f, 1.0f) : 0.0f; showHowl = lead >= 0 ? howl : 0.0f;
    }
    // Feedback: eine Naturtonstufe des tiefsten Tons schaukelt sich auf, die uebrigen treten zurueck
    void tip(const float* p, float loud)
    {
        const float dt = float(hop / sr); bool holds = false; for (auto& x : v) holds |= x.used && ! x.going && ! x.made && x.age > p[Onset];
        const bool stop = struck || ! holds || p[Howl] < 0.5f || p[Hold] < 0.5f || (root >= 0 && v[root].going); calm = stop ? 0 : calm + dt; if (stop || root < 0) { howl *= std::exp(-dt / 0.05f); if (howl < 0.02f) { howl = 0; lead = release(lead); root = -1; } if (stop) return; }
        const float wait = std::max(0.1f, p[After]); if (calm < 0.35f * wait) return;
        if (root < 0)
        {
            float best = 0; for (int i = 0; i < Max; ++i) { const auto& x = v[i]; if (! x.used || x.going || x.made || x.keep < 0.02f * loud) continue; float s = 0; for (auto& y : v) if (y.used && ! y.going && ! y.made && y.hz > 0.9f * x.hz && kin(x.hz, y.hz)) s += y.keep; if (s > best * (root >= 0 && v[root].hz < x.hz ? 1.1f : 0.9f)) { best = s; root = i; } }
            if (root < 0) return; howl = 0.003f;
        }
        if (lead < 0)
        {
            const int in = int(p[Into] + 0.5f); int h = in; if (in == 0) { float best = 9; for (int k = 1; k < 5; ++k) { const float d = std::abs(std::log2(v[root].hz * float(k) / 620)); if (d < best) { best = d; h = k; } } } const float hz = v[root].hz * float(h);      // von selbst: die Stufe, die am naechsten an den Mitten liegt, dort koppeln echte Boxen gern
            float best = 35; for (int i = 0; i < Max; ++i) if (v[i].used && ! v[i].going) if (const float d = cents(v[i].hz, hz); d < best) { best = d; lead = i; }
            if (lead < 0) { const int q = begin(hz, 1); if (q < 0) return; v[q].made = true; v[q].age = dt; v[q].slide = h; lead = q; }
        }
        howl += howl * (1 - howl) * dt * 9 / wait; auto& x = v[lead]; if (x.made && root >= 0) { x.hz = v[root].hz * float(x.slide); x.keep = p[Howl] * 0.01f * 1.15f * loud * howl; x.amp = 0; }
    }
    int release(int i) { if (i >= 0 && v[i].made) v[i].going = true; return -1; }

    // p: Sustain, Einsatz, Feedback, Kippt nach, Kippt in, Ausklang. src: die rohe Gitarre, an ihr haengen Anschlag und Abdaempfen. on: eingeschaltet
    void process(float* l, float* r, int n, const float* p, const float* src, bool on)
    {
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]) + 1e-20f, s = src ? src[i] : x; hp += (s - hp) * khp; lp += (s - hp - lp) * klp; sum += lp * lp; here += x * x; float out = 0;
            for (int k = 0; k < Max; ++k)
            {
                const float c = ox[k] * rx[k] - oy[k] * ry[k], q = ox[k] * ry[k] + oy[k] * rx[k]; ox[k] = c; oy[k] = q;
                z[0][k] += (x * c - z[0][k]) * kz; z[1][k] += (-x * q - z[1][k]) * kz; z[2][k] += (z[0][k] - z[2][k]) * kz; z[3][k] += (z[1][k] - z[3][k]) * kz; z[4][k] += (z[2][k] - z[4][k]) * kz; z[5][k] += (z[3][k] - z[5][k]) * kz; g[k] += gs[k];
            }
            for (int k = 0; k < Max; ++k) out += g[k] * (ox[k] * ux[k] - oy[k] * uy[k]);
            l[i] += out; r[i] += out;
            if (ear.push(x)) { at = (at + 1) % Past; hear(); match(); watch(); steer(p, on); }
        }
    }
};
} // namespace gk
