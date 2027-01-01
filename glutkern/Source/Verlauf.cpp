// Fassungen anhoeren und zurueckholen, zwei Einstellungen bei gleicher Lautstaerke vergleichen
#include "Verlauf.h"
using namespace juce;
using namespace gk;

// ---- Verlauf: beim Anhoeren liegt der eigene Stand unveraendert in "held"
Patch GlutkernProcessor::ownPatch() { return held.isValid() ? Patch::fromTree(held) : patch(); }
void GlutkernProcessor::swapIn(Patch p)
{
    syncScene(); const int a = active; if (p.valid[a]) p.scene = a; stash.clear(); ++gen; if (p.bpm > 0) put(pg[GTempo], float(jlimit(40.0, 240.0, p.bpm))); apply(p, true);
}
bool GlutkernProcessor::hear(const File& f)
{
    if (f == File()) { stopHearing(); return true; } auto p = std::make_unique<Patch>(); if (! history::read(f, *p)) return false;
    if (! held.isValid()) { held = snapshot(); held.setProperty("geaendert", dirty, nullptr); } heard = f; foundOn = false; p->name = presetName; settle(*p); swapIn(*p); return true;
}
void GlutkernProcessor::stopHearing() { if (! held.isValid()) return; ++gen; foundOn = false; if (const int s = std::exchange(heldScene, -1); s >= 0) setScene(s); const auto t = std::exchange(held, {}); heard = File(); swapIn(Patch::fromTree(t)); dirty = t["geaendert"]; }
void GlutkernProcessor::adoptHeard() { if (! held.isValid()) return; past.push_back(held); if (past.size() > 80) past.erase(past.begin()); future.clear(); held = {}; heard = File(); foundOn = false; heldScene = -1; }
void GlutkernProcessor::hearFound(Patch q, float ref)      // heldScene: der gefundene Sound kennt die eigene Szene nicht, sie kommt mit dem eigenen Sound zurueck
{
    if (! held.isValid()) { held = snapshot(); held.setProperty("geaendert", dirty, nullptr); heldScene = q.valid[int(held["scene"])] ? -1 : int(held["scene"]); } heard = File(); foundRef = ref; ++gen; foundOn = true; if (q.scene != active) setScene(q.scene); q.name = presetName; swapIn(q);
}
void GlutkernProcessor::keepFound() { if (! foundOn) return; adoptHeard(); dirty = true; }

// ---- A/B: die nicht klingende Seite liegt samt eigener Rueckgaengig-Liste in "other". B klingt immer so laut wie A.
void GlutkernProcessor::setReference(const Patch& p)
{
    const int id = ++abShot; for (int s = 0; s < NumScenes; ++s) { const int k = p.valid[s] ? s : p.scene; refLvl[s] = p.v[k][SceneLvl]; refTrim[s] = p.trim[k]; } refDue = ! p.haveTrims; if (p.haveTrims) return;
    auto q = std::make_shared<Patch>(p); uint32 mask = 1u << p.scene; for (int s = 0; s < NumScenes; ++s) if (p.valid[s]) mask |= 1u << s; const bool eco = rg[GQuality]->load() > 0.5f;
    meter.addJob([this, q, mask, id, eco, in = rg[GInGain]->load(), r = sr] { const auto stop = [&] { return id != abShot; }; if (stop() || ! measure(*q, mask, r, eco, in, stop)) return; for (int s = 0; s < NumScenes; ++s) refTrim[s] = q->trim[q->valid[s] ? s : q->scene]; if (id == abShot) refDue = false; });
}
float GlutkernProcessor::outTrim(float tr, float lvl) const
{
    const bool on = rg[GAutoLvl]->load() > 0.5f; if (foundOn) return jlimit(-40.0f, 40.0f, (on ? tr : tr - foundRef.load()) + lvl); if (abSide != 1 || ! abEven) return (on ? tr : 0.0f) + lvl; const int s = active; return jlimit(-40.0f, 40.0f, tr + refLvl[s] - (on ? 0.0f : refTrim[s].load()));
}
// A ist der gesicherte Stand, B sind die Aenderungen seitdem. Ohne Aenderungen beginnt B als Kopie. In beiden Faellen aendert der Start den Klang nicht.
void GlutkernProcessor::compareStart()
{
    if (abSide >= 0) return; stopHearing(); other = {}; auto a = std::make_unique<Patch>(); const bool saved = dirty && presetFile.existsAsFile() && history::read(presetFile, *a);
    if (saved) { settle(*a); a->name = presetName; other.t = a->toTree(); other.t.setProperty("datei", presetFile.getFullPathName(), nullptr); other.t.setProperty("bank", bank, nullptr); } else other.t = snapshot(); other.t.setProperty("geaendert", saved ? false : dirty, nullptr);
    setReference(Patch::fromTree(other.t)); abSide = 1; if (trimsDue) requestMeasure(validScenes());
}
void GlutkernProcessor::compareTo(int side)
{
    if (abSide < 0) { compareStart(); return; } if (side == abSide) return; stopHearing(); auto mine = snapshot(); mine.setProperty("geaendert", dirty, nullptr); if (abSide == 0) setReference(Patch::fromTree(mine));
    const auto t = std::exchange(other.t, mine); std::swap(past, other.past); std::swap(future, other.future); const auto f = t["datei"].toString(); presetFile = f.isEmpty() ? File() : File(f); bank = t["bank"].toString(); const auto p = Patch::fromTree(t); presetName = p.name;
    ++gen; abSide = side; swapIn(p); dirty = t["geaendert"];      // gen zuerst: der noch klingende Sound behaelt seinen Pegel
}
void GlutkernProcessor::compareEnd(int side)
{
    if (abSide < 0) return; compareTo(side); stopHearing(); if (! history::same(patch(), Patch::fromTree(other.t))) { past.push_back(other.t); if (past.size() > 80) past.erase(past.begin()); future.clear(); }      // die verworfene Seite holt Rueckgaengig zurueck
    ++abShot; refDue = false; abSide = -1; other = {};
}
void GlutkernProcessor::compareCopy() { if (abSide < 0) return; stopHearing(); other.t = snapshot(); other.t.setProperty("geaendert", dirty, nullptr); if (abSide == 1) setReference(Patch::fromTree(other.t)); }
