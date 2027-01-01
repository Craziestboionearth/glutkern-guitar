// Automatische Wechsel: Szene und Solo-Boost schalten an festen Stellen des Backing-Tracks. Die Stellen stehen im Song, siehe Song.h.
// CueRider laeuft im Audio-Thread und schaltet dort wie ein Fussschalter; der Plan kommt aus dem Nachrichten-Thread.
#pragma once
#include <juce_core/juce_core.h>
#include <vector>

namespace gk
{
struct Cue
{
    enum { BoostOn = 8, BoostOff, NumWhat }; static constexpr int Max = 64;      // what: 0..7 Szene
    double at = 0; int what = 0;      // at: Sekunden im Track, unabhaengig von der Geschwindigkeit
    bool boost() const { return what >= BoostOn; } bool operator== (const Cue&) const = default;
};
// Ordnet nach Zeit und behaelt an derselben Stelle je Spur (Szene, Boost) nur den zuletzt genannten Wechsel
inline void tidy(std::vector<Cue>& l)
{
    std::vector<Cue> r; for (auto& c : l) { if (! std::isfinite(c.at) || c.what < 0 || c.what >= Cue::NumWhat) continue; Cue q { juce::jmax(0.0, c.at), c.what }; std::erase_if(r, [&](const Cue& x) { return x.boost() == q.boost() && std::abs(x.at - q.at) < 0.005; }); r.push_back(q); }
    std::stable_sort(r.begin(), r.end(), [](const Cue& a, const Cue& b) { return a.at < b.at; }); if (r.size() > Cue::Max) r.resize(Cue::Max); l = std::move(r);
}
struct CuePlan
{
    Cue c[Cue::Max]; int n = 0, first = -1; bool scenes = false, boost = false;      // nach Zeit geordnet. first: Szene vor dem ersten Wechsel. scenes, boost: diese Spur wird geschaltet, sonst bleibt sie unberuehrt
    bool operator== (const CuePlan& o) const { return n == o.n && first == o.first && scenes == o.scenes && boost == o.boost && std::equal(c, c + n, o.c); }
};
class CueRider
{
public:
    struct Do { int scene = -1, boost = -1; };      // -1: nichts zu tun
    // Nachrichten-Thread. gen: Nummer des Sounds, zu dem der Plan gehoert
    void publish(const CuePlan& p, int gen) { if (p == given && gen == givenGen) return; given = p; givenGen = gen; const juce::SpinLock::ScopedLockType l(lock); next = p; nextGen = gen; ++serial; }
    // Audio-Thread. pos: Stelle im Track, kleiner 0: er laeuft nicht. Wechselt gerade der Sound, wartet alles auf den passenden Plan.
    Do step(double pos, int gen)
    {
        if (serial != seen) { const juce::SpinLock::ScopedTryLockType l(lock); if (l.isLocked()) { plan = next; planGen = nextGen; seen = serial; fresh = true; } }
        Do d; if (pos < 0) { if (mine) d.boost = 0; mine = runs = false; return d; }      // angehalten oder zu Ende: ein selbst eingeschalteter Boost geht wieder aus
        if (planGen != gen) return d; int s = -1, b = -1; for (int i = 0; i < plan.n && plan.c[i].at <= pos; ++i) (plan.c[i].boost() ? b : s) = i;
        const int scene = ! plan.scenes ? -1 : s >= 0 ? plan.c[s].what : plan.first, boost = ! plan.boost ? -1 : b >= 0 && plan.c[b].what == Cue::BoostOn;
        // Von Hand Geschaltetes gilt bis zum naechsten Wechsel. Nach einer Aenderung am Plan zaehlt nur, ob hier etwas anderes klingen soll.
        if (! runs || (fresh ? scene != lastScene : s != lastS)) d.scene = scene; if (! runs || (fresh ? boost != lastBoost : b != lastB)) d.boost = boost; if (boost < 0 && mine) d.boost = 0;
        if (d.boost >= 0) mine = d.boost == 1; lastS = s; lastB = b; lastScene = scene; lastBoost = boost; runs = true; fresh = false; return d;
    }
private:
    CuePlan given; int givenGen = -1; juce::SpinLock lock; CuePlan next; int nextGen = -1; std::atomic<int> serial { 0 };
    CuePlan plan; int planGen = -1, seen = 0, lastS = -1, lastB = -1, lastScene = -1, lastBoost = -1; bool fresh = false, runs = false, mine = false;      // nur Audio-Thread
};
} // namespace gk
