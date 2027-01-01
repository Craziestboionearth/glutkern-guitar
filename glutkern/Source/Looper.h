// Looper mit nahtlosem Uebergang, Overdub und mehreren Rueckgaengig-Stufen. Bis zu 90 s.
// Alles in process() laeuft im Audio-Thread: kein Speicher holen, keine Datei, keine Sperre.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <memory>

namespace gk
{
struct Looper
{
    // Die Zahlen der Zustaende kennt auch das Stream-Deck-Plugin: nie umordnen, Neues steht in eigenen Feldern.
    enum State { Empty, Recording, Playing, Overdub, Stopped };
    enum Cmd { None, Main, Stop, Undo, Clear, Dub, Play, Redo, Half, Reverse, Fade, End, Arm };
    enum Ending { Keep, FadeOut, AtEnd };
    static constexpr int MaxLevels = 16, Hist = 16; static constexpr double MaxSecs = 90;

    std::atomic<int> state { Empty }, cmd { None }, lenA { 0 }, posA { 0 }; std::atomic<bool> canUndo { false };
    std::atomic<int> undos { 0 }, redos { 0 }, ending { Keep };
    std::atomic<bool> half { false }, reverse { false }, armed { false }, closing { false };   // closing: Aufnahme laeuft noch bis zum Taktende weiter
    std::atomic<juce::uint32> edits { 0 }, content { 0 };                                      // edits ungerade: der Audio-Thread schreibt gerade. content: zaehlt Aenderungen am Loop
    // Einstellungen
    std::atomic<bool> snap { false }; std::atomic<float> fadeSecs { 3 }, threshold { 0.01f };

    // Laeuft das Schlagzeug, beginnen Aufnahme und Wiedergabe auf der Eins und Loops sind ganze Takte lang. Setzt der Audio-Thread vor jedem Block; barLen 0: aus.
    double barLen = 0, toBar = 0; std::atomic<bool> cued { false };        // cued: wartet auf die Eins

    // Ein geladener Loop. Der Audio-Thread tauscht nur die Zeiger und gibt den alten Speicher zurueck.
    struct Take { juce::HeapBlock<float> ch[2]; int len = 0; double sr = 0; };
    std::atomic<Take*> incoming { nullptr }, outgoing { nullptr };
    juce::CriticalSection memory;       // haelt, wer ausserhalb des Audio-Threads Loop-Speicher liest oder freigibt

    juce::HeapBlock<float> buf[2]; double sr = 0; int cap = 0, len = 0, seam = 0, fade = 256;

    ~Looper() { delete incoming.exchange(nullptr); delete outgoing.exchange(nullptr); }

    void prepare(double s)
    {
        if (s == sr) return;                        // Loop ueberlebt, wenn sich nur die Blockgroesse aendert
        const juce::ScopedLock sl(memory); sr = s; cap = int(s * MaxSecs); fade = int(s * 0.006); preN = int(s * 0.012);
        backN = int(s * 0.16); for (int c = 0; c < 2; ++c) { back[c].calloc(backN); buf[c].calloc(cap); old[c].calloc((size_t) cap * 4); pre[c].calloc(preN); }   // calloc: Speicher wird erst beim Aufnehmen belegt
        for (auto* v : { &od, &play }) { v->reset(s, 0.006); v->setCurrentAndTargetValue(0); } level.reset(s, 0.02); clear();
    }

    // trig: Signal, auf das der Auto-Start hoert (rohe Gitarre). Ohne Angabe zaehlt der Eingang des Loopers.
    void process(float* l, float* r, int n, float lvl, const float* trig = nullptr, double bpm = 120)
    {
        const int c = cmd.exchange(None); bar = barLen > 0 ? barLen : bpm > 0 ? 240.0 / bpm * sr : 0;     // vier Viertel oder der Takt des Schlagzeugs
        const bool writes = c != None || incoming.load() != nullptr || state == Recording || state == Overdub || armed || cued || od.isSmoothing() || tail > 0 || seam < fade || swapAt >= 0 || want != 0;
        if (writes) ++edits; changed = false; std::atomic_thread_fence(std::memory_order_seq_cst);
        command(c); adopt(); remember(l, r, n); run(l, r, n, lvl, trig); toBar -= n; while (barLen > 0 && toBar < 0) toBar += barLen;
        lenA = len; posA = state == Recording ? len : at >> 1; if (state == Empty) lenA = posA = 0;
        undos = juce::jmax(0, done + want); redos = juce::jmax(0, ahead - want); canUndo = undos > 0; half = wantHalf; reverse = wantRev; closing = closeAt > 0;
        if (changed) ++content; std::atomic_thread_fence(std::memory_order_seq_cst); if (writes) ++edits;
    }

private:
    enum { OnlyPlay, ThenDub, ThenStop };
    // Eine Stufe merkt sich, welcher Bereich des Loops in ihr liegt. Beim Zuruecknehmen tauschen Loop und Stufe den Inhalt, dadurch ist Wiederholen dasselbe noch einmal.
    struct Layer { int lo = 0, count = 0; } layer[MaxLevels];
    juce::HeapBlock<float> old[2], pre[2]; int base = 0, done = 0, ahead = 0, levels = 1, want = 0, swapAt = -1, swapFrom = 0, swapSlot = 0, ghost = 0; bool swapRev = false;
    // Der Abspielkopf zaehlt halbe Samples, so liegt er bei halbem Tempo genau zwischen zweien.
    int at = 0, oldAt = 0, oldStep = 2, cross = 0; bool isHalf = false, isRev = false, wantHalf = false, wantRev = false, dip = false;
    float hist[2][Hist] {}; int histAt = 0, tail = 0;
    int closeAt = 0, closeLen = 0, closeThen = OnlyPlay, preN = 0, preAt = 0, lead = 0; double bar = 0; float fadeGain = 1; bool changed = false;
    juce::SmoothedValue<float> od, play, level;

    juce::HeapBlock<float> back[2]; int backN = 0, backAt = 0, backHas = 0;      // was gerade gespielt wurde: ein Druck kurz nach der Eins verliert nichts

    int step() const { return (isHalf ? 1 : 2) * (isRev ? -1 : 1); }
    int slotOf(int k) const { return (base + k) % levels; }
    float* slotData(int slot, int c) { return old[c] + (size_t) slot * (size_t) len; }
    int wrap(int i) const { return i < 0 ? i + len : i >= len ? i - len : i; }

    void clear()
    {
        if (state != Empty || len > 0) changed = true; state = Empty; len = at = 0; seam = fade; swapAt = -1; want = done = ahead = base = ghost = cross = tail = closeAt = lead = 0; levels = 1; armed = cued = false; ending = Keep; fadeGain = 1;
        isHalf = isRev = wantHalf = wantRev = dip = false; play.setCurrentAndTargetValue(0); od.setCurrentAndTargetValue(0);
    }

    // ---- Einsatz auf der Eins
    int late() const { return int(std::floor(barLen - toBar)); }             // Samples seit der letzten Eins
    void remember(const float* l, const float* r, int n)                     // nach command(): dort endet der Speicher genau am Blockanfang
    {
        if (barLen <= 0 || state != Empty) { backHas = 0; return; } for (int i = 0; i < n; ++i) { back[0][backAt] = l[i]; back[1][backAt] = r[i]; if (++backAt >= backN) backAt = 0; } backHas = juce::jmin(backN, backHas + n);
    }
    void cue()
    {
        const bool rec = state == Empty; if (cued) { cued = false; return; } const int since = late();
        if (rec && since <= backHas && since < backN) { const int from = backAt; const int has = since; record(); for (int k = 0; k < has; ++k) for (int c = 0; c < 2; ++c) buf[c][k] = back[c][(from + backN - has + k) % backN]; len = has; changed = true; }
        else if (! rec && since < int(sr * 0.12)) { start(); at = move(at, step() * since); }
        else cued = true;
    }

    // ---- Aufnahme
    void record() { clear(); state = Recording; }
    void finish(int length, int then)
    {
        if (length < fade * 8) { clear(); return; }
        // Was ueber das Loop-Ende hinaus schon aufgenommen ist, blendet in den Anfang ueber; fehlt noch etwas, macht das der laufende Eingang.
        const int over = len - length, ready = juce::jmin(over, fade); for (int c = 0; c < 2; ++c) for (int k = 0; k < ready; ++k) { const float w = float(k) / float(fade); buf[c][k] = buf[c][k] * w + buf[c][length + k] * (1 - w); }
        len = length; seam = ready; at = 2 * (over % len); closeAt = lead = 0; levels = juce::jlimit(1, MaxLevels, int((juce::int64) cap * 4 / len)); base = done = ahead = want = 0; changed = true; state = Playing;
        play.setCurrentAndTargetValue(over > 0 ? 0.0f : 1.0f); play.setTargetValue(1); if (then == ThenDub) dub(); else if (then == ThenStop) halt();
    }
    void close(int then)
    {
        if (closeAt > 0)                            // wartet schon auf das Taktende: der naechste Druck aendert, was danach passiert
        {
            if (then == ThenStop && closeThen == ThenStop) { closeAt = 0; finish(len - lead, ThenStop); } else closeThen = then == closeThen ? (then == ThenDub ? OnlyPlay : ThenDub) : then; return;
        }
        const int have = len - lead; int length = have;
        if ((snap || barLen > 0) && bar > 0 && have >= fade * 8) { double bars = juce::jmax(1.0, std::round(have / bar)); while (bars > 1 && bars * bar + lead > cap) --bars; if (bars * bar + lead <= cap) length = juce::roundToInt(bars * bar); }
        if (length + lead > len) { closeAt = length + lead; closeLen = length; closeThen = then; return; }
        finish(length, then);
    }

    // ---- Overdub und seine Stufen
    void dub()
    {
        ahead = 0; if (done == levels) { base = (base + 1) % levels; --done; } layer[slotOf(done++)] = {};
        for (auto& h : hist) for (float& x : h) x = 0; tail = 0; state = Overdub; od.setTargetValue(1);
    }
    void keepOld(int i)                             // sichert ein Sample, bevor es ueberschrieben wird
    {
        const int s = slotOf(done - 1); auto& q = layer[s]; if (q.count >= len) return; const auto save = [&](int k) { for (int c = 0; c < 2; ++c) slotData(s, c)[k] = buf[c][k]; ++q.count; };
        if (q.count == 0) { q.lo = i; save(i); return; }
        const int d = wrap(i - q.lo); if (d < q.count) return;
        if (d - q.count <= len - d) while (q.count <= d) save(wrap(q.lo + q.count)); else while (q.lo != i) { q.lo = wrap(q.lo - 1); save(q.lo); }
    }
    void nextSwap()
    {
        if (want == 0 || swapAt >= 0 || ghost > 0) return; if (want < 0 ? done == 0 : ahead == 0) { want = 0; return; }
        if (want < 0) { swapSlot = slotOf(--done); ++ahead; ++want; } else { swapSlot = slotOf(done++); --ahead; --want; }
        swapAt = 0; swapFrom = at >> 1; swapRev = isRev; if (play.getCurrentValue() > 0) ghost = fade; changed = true;
    }
    void swapSome(int n)                            // stueckweise ab dem Abspielpunkt: hoerbar sofort, ohne Lastspitze
    {
        if (swapAt < 0) return; const auto& q = layer[swapSlot]; float* o[] { slotData(swapSlot, 0), slotData(swapSlot, 1) };
        for (const int e = juce::jmin(len, swapAt + 32768 + n); swapAt < e; ++swapAt) { const int i = wrap(swapRev ? swapFrom - swapAt : swapFrom + swapAt); if (wrap(i - q.lo) < q.count) for (int c = 0; c < 2; ++c) std::swap(buf[c][i], o[c][i]); }
        if (swapAt >= len) swapAt = -1;
    }

    // ---- Bedienung
    void halt() { state = Stopped; ending = Keep; od.setTargetValue(0); play.setTargetValue(0); }
    void start() { cued = false; state = Playing; if (play.getCurrentValue() > 0) { oldAt = at; oldStep = step(); cross = fade; } else { fadeGain = 1; isHalf = wantHalf; isRev = wantRev; dip = false; } at = isRev ? 2 * (len - 1) : 0; play.setTargetValue(1); }
    void command(int c)
    {
        const int s = state; const bool loop = s == Playing || s == Overdub || s == Stopped;
        if (c == Dub) { if (s == Recording) { close(ThenDub); return; } c = Main; }                 // Aufnahme geht ohne Pause in Overdub ueber
        else if (c == Play) { if (s == Playing) ending = Keep; else if (s == Recording || s == Overdub || s == Stopped) c = Main; }
        switch (c)
        {
            case Main:
                if (s == Empty) { if (barLen > 0) cue(); else record(); }
                else if (s == Recording) close(OnlyPlay);
                else if (s == Playing && swapAt < 0 && want == 0 && ghost == 0 && tail == 0 && ! od.isSmoothing()) { if (ending == FadeOut) ending = Keep; dub(); }
                else if (s == Overdub) { state = Playing; od.setTargetValue(0); }
                else if (s == Stopped) { if (barLen > 0 && swapAt < 0) cue(); else start(); }
                break;
            case Stop: if (s == Recording) close(ThenStop); else if (loop) { cued = false; halt(); } else armed = cued = false; break;
            case Clear: clear(); break;
            case Undo: if (loop && done + want > 0) { od.setCurrentAndTargetValue(0); tail = 0; if (s == Overdub) state = Playing; --want; } break;
            case Redo: if ((s == Playing || s == Stopped) && ahead - want > 0) ++want; break;
            case Half: if (loop) wantHalf = ! wantHalf; break;
            case Reverse: if (loop) wantRev = ! wantRev; break;
            case Fade: if (s == Playing || s == Overdub) { if (ending == FadeOut) ending = Keep; else { ending = FadeOut; state = Playing; od.setTargetValue(0); } } break;
            case End: if (s == Playing || s == Overdub) ending = ending == AtEnd ? Keep : AtEnd; break;
            case Arm: if (s == Empty) { armed = ! armed; preAt = 0; for (auto& p : pre) p.clear(preN); } break;
            default: break;
        }
    }
    void adopt()
    {
        if (incoming.load() == nullptr || outgoing.load() != nullptr) return; if (play.getCurrentValue() > 0 && len > 0) { if (play.getTargetValue() > 0) halt(); return; }   // erst ausklingen lassen
        auto* t = incoming.exchange(nullptr); if (t->sr == sr) { clear(); for (int c = 0; c < 2; ++c) buf[c].swapWith(t->ch[c]); len = t->len; levels = juce::jlimit(1, MaxLevels, int((juce::int64) cap * 4 / len)); state = Stopped; changed = true; } outgoing = t;
    }
    // Tempo oder Richtung wechseln: der alte Kopf blendet in den neuen ueber. Im Overdub macht die Aufnahme dafuer eine unhoerbar kurze Pause.
    void turn()
    {
        if ((isHalf == wantHalf && isRev == wantRev) || swapAt >= 0 || want != 0 || ghost > 0 || cross > 0 || seam < fade) return;
        if (od.getTargetValue() > 0) { od.setTargetValue(0); dip = true; } if (od.isSmoothing() || tail > 0) return;
        oldAt = at; oldStep = step(); cross = fade; isHalf = wantHalf; isRev = wantRev; if (! isHalf) at &= ~1; if (dip && state == Overdub) { for (auto& h : hist) for (float& x : h) x = 0; od.setTargetValue(1); } dip = false;
    }

    // ---- Lesen und Schreiben
    static constexpr float tap[4] { 0.61722f, -0.15915f, 0.05258f, -0.01065f };     // Halbband, Summe 0.5
    float read(int c, int pos) const { const int i = pos >> 1; if ((pos & 1) == 0) return buf[c][i]; float y = 0; for (int k = 0; k < 4; ++k) y += tap[k] * (buf[c][wrap(i - k)] + buf[c][wrap(i + 1 + k)]); return y; }
    int move(int pos, int by) const { pos += by; return pos < 0 ? pos + 2 * len : pos >= 2 * len ? pos - 2 * len : pos; }

    void run(float* l, float* r, int n, float lvl, const float* trig)
    {
        level.setTargetValue(lvl); int i = 0; const int one = cued ? juce::jmax(0, int(std::ceil(toBar - 1.0e-6))) : n; if (cued && barLen <= 0) { cued = false; if (state == Empty) record(); else start(); }     // Schlagzeug aus: nicht laenger warten
        if (state == Empty && cued) { if (one >= n) return; record(); i = one; }
        if (state == Empty)
        {
            if (! armed) return; const float t = threshold;
            for (; i < n; ++i)
            {
                if (std::abs(trig ? trig[i] : juce::jmax(std::abs(l[i]), std::abs(r[i]))) >= t)     // die 12 ms davor gehoeren dazu, sonst fehlt der Anschlag
                {
                    record(); lead = len = preN; changed = true; for (int k = 0; k < preN; ++k) for (int c = 0; c < 2; ++c) buf[c][k] = pre[c][(preAt + k) % preN]; break;
                }
                pre[0][preAt] = l[i]; pre[1][preAt] = r[i]; if (++preAt >= preN) preAt = 0;
            }
            if (state == Empty) return;
        }
        if (state != Recording) { nextSwap(); swapSome(n); }
        const float down = 1.0f / juce::jmax(1.0f, float(sr) * fadeSecs), up = 1.0f / float(sr * 0.05);
        for (; i < n; ++i)
        {
            if (i == one && cued && state == Stopped) start(); const float x[] { l[i], r[i] };
            if (state == Recording)
            {
                changed = true; buf[0][len] = x[0]; buf[1][len] = x[1]; ++len; if (closeAt > 0 && len >= closeAt) { closeAt = 0; finish(closeLen, closeThen); } else if (len >= cap) { closeAt = 0; close(OnlyPlay); } continue;
            }
            const float pg = play.getNextValue(), lv = level.getNextValue(); turn(); const float g = od.getNextValue();
            if (pg <= 0) { cross = ghost = tail = 0; continue; }
            const int p = at >> 1; const bool odd = at & 1; float s[2]; for (int c = 0; c < 2; ++c) s[c] = read(c, at);
            if (seam < fade) { const float k = float(seam) / float(fade); for (int c = 0; c < 2; ++c) buf[c][p] = s[c] = s[c] * k + x[c] * (1 - k); ++seam; changed = true; }
            if (! isHalf) { if (g > 0) { keepOld(p); for (int c = 0; c < 2; ++c) buf[c][p] = s[c] + x[c] * g; changed = true; } }
            else if (g > 0 || tail > 0)             // zwei Eingangssamples werden eins: gefiltert, damit nichts spiegelt, und um die Filterlaufzeit zurueckversetzt
            {
                tail = g > 0 ? Hist : tail - 1; histAt = (histAt + 1) & (Hist - 1); for (int c = 0; c < 2; ++c) hist[c][histAt] = x[c] * g;
                if (! odd) { const int w = wrap(isRev ? p + 4 : p - 4); keepOld(w); for (int c = 0; c < 2; ++c) { const auto h = [&](int ago) { return hist[c][(histAt - ago) & (Hist - 1)]; }; float y = 0.5f * h(8); for (int k = 0; k < 4; ++k) y += 0.5f * tap[k] * (h(7 - 2 * k) + h(9 + 2 * k)); buf[c][w] += y; } changed = true; }
            }
            if (ghost > 0) { const float k = float(ghost--) / float(fade); if (wrap(p - layer[swapSlot].lo) < layer[swapSlot].count) for (int c = 0; c < 2; ++c) { const float was = slotData(swapSlot, c)[p]; s[c] += (was - buf[c][p]) * k; } }
            if (cross > 0) { const float k = float(cross--) / float(fade); for (int c = 0; c < 2; ++c) s[c] += (read(c, oldAt) - s[c]) * k; oldAt = move(oldAt, oldStep); }
            if (ending == FadeOut) fadeGain = juce::jmax(0.0f, fadeGain - down); else if (fadeGain < 1) fadeGain = juce::jmin(1.0f, fadeGain + up);
            const float out = pg * lv * fadeGain * fadeGain; l[i] += s[0] * out; r[i] += s[1] * out;
            const int to = move(at, step()); const bool round = isRev ? to > at : to < at; at = to;
            if (ending == AtEnd && round && state != Stopped) halt(); else if (ending == FadeOut && fadeGain <= 0) { halt(); play.setCurrentAndTargetValue(0); od.setCurrentAndTargetValue(0); }
        }
    }
};
} // namespace gk
