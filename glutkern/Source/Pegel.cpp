// Lautstaerke der Presets: Ablage der Messwerte und Messung im Hintergrund
#include "PluginProcessor.h"
using namespace juce;
using namespace gk;

int64 pegel::key(const Patch& p, int c, bool eco, float inDb, const Finder& find)
{
    String s; s << Stand << (eco ? "e" : "v") << roundToInt(inDb) << (p.chain.split ? "|2" : "|1");
    for (auto& l : p.chain.lane)
    {
        s << "|"; for (int i : l)
        {
            const auto& q = p.chain.slot[i]; if (playsQuiet(q.type) || p.v[c][onOf(i)] < 0.5f) continue; s << info(q.type).id; if (q.type == TTalk) s << "2";      // 2: seit der Ueberarbeitung klingt sie anders laut

            for (auto* f : { &q.file, &q.file2 }) if (f->isNotEmpty()) { const auto d = find(*f, q.type); s << ":" << d.getFileName() << ":" << d.getSize(); }
            for (int k = 0; k < (int) info(q.type).k.size(); ++k) { const float n = p.v[c][knobOf(i, k)]; if (k < firstNew(q.type)) s << "," << String(n, 4); else if (lateKnob(q.type, k, n)) s << ",r" << k << " " << String(n, 4); } s << ";";
        }
    }
    if (p.chain.split) for (int i = MixBase; i < SceneLvl; ++i) s << "," << String(p.v[c][i], 2); return s.hashCode64();
}

File pegel::Buch::file() { return library::root().getChildFile("pegel.txt"); }
void pegel::Buch::refresh()      // liest nur, wenn sich die Datei geaendert hat
{
    const auto f = file(); const auto t = f.getLastModificationTime().toMilliseconds(), n = f.getSize(); if (f == seen && t == stamp && n == size) return; if (f != seen) all.clear(); seen = f; stamp = t; size = n;
    for (auto& l : StringArray::fromLines(f.loadFileAsString())) if (const int k = l.indexOfChar(' '); k == 16 && l.substring(0, k).containsOnly("0123456789abcdef")) if (const float v = l.substring(k + 1).getFloatValue(); std::isfinite(v) && std::abs(v) <= 30) all.emplace(l.substring(0, k).getHexValue64(), v);
}
bool pegel::Buch::find(int64 k, float& v) { const std::lock_guard<std::mutex> g(m); refresh(); const auto i = all.find(k); if (i == all.end()) return false; v = i->second; return true; }
void pegel::Buch::put(int64 k, float v) { const std::lock_guard<std::mutex> g(m); refresh(); all[k] = v; changed = true; }
void pegel::Buch::save(const std::vector<int64>* used)
{
    const std::lock_guard<std::mutex> g(m); refresh(); if (used && all.size() > used->size() + 5000) { std::map<int64, float> r; for (auto k : *used) if (const auto i = all.find(k); i != all.end()) r.insert(*i); all = std::move(r); changed = true; }
    if (! std::exchange(changed, false)) return; String s("Glutkern: gemessener Lautstaerke-Ausgleich je Klang in dB. Darf geloescht werden, Glutkern misst dann neu.\n"); for (auto& [k, v] : all) s << String::toHexString(k).paddedLeft('0', 16) << " " << String(v, 2) << "\n";
    const auto f = file(); f.getParentDirectory().createDirectory(); if (! f.replaceWithText(s)) { changed = true; return; } seen = f; stamp = f.getLastModificationTime().toMilliseconds(); size = f.getSize();
}

// ---- Alle Presets vorab messen, damit schon das erste Umschalten stimmt. Laeuft mit niedriger Prioritaet, auf dem Mac also auf den Sparkernen.
int GlutkernProcessor::fillTrims(Patch& p, uint32 mask)
{
    const bool eco = rg[GQuality]->load() > 0.5f; const float in = rg[GInGain]->load(); uint32 miss = 0;
    for (int s = 0; s < NumScenes; ++s) if (mask >> s & 1) if (! levels.find(pegel::key(p, s, eco, in, [](const String& f, int t) { return library::resolve(f, library::folderOf(t)); }), p.trim[s])) miss |= 1u << s; return (int) miss;
}
// Frisch aus einer Datei gelesen: Werte aus dem Buch gehen vor. Was dort fehlt und noch mit dem alten Bezugssignal gemessen wurde, wird gleich neu gemessen.
void GlutkernProcessor::settle(Patch& p)
{
    uint32 mask = 1u << p.scene; for (int s = 0; s < NumScenes; ++s) if (p.valid[s]) mask |= 1u << s;
    if (fillTrims(p, mask) == 0) p.haveTrims = p.even = true; else { if (! p.even || std::abs(rg[GInGain]->load()) > 0.5f) p.haveTrims = false; scanLevels(500); }
}
bool GlutkernProcessor::knownLevel(const Patch& p, int s, float& v)      // liest nur; auch im Hintergrund
{
    const float in = rg[GInGain]->load(); float tr = 0; const bool even = p.haveTrims && p.even && std::abs(in) <= 0.5f;
    if (! levels.find(pegel::key(p, s, rg[GQuality]->load() > 0.5f, in, [](const String& f, int t) { return library::resolve(f, library::folderOf(t)); }), tr)) { if (! even) return false; tr = p.trim[s]; }
    v = p.v[s][SceneLvl] - (rg[GAutoLvl]->load() > 0.5f ? 0.0f : tr); return true;
}
void GlutkernProcessor::scanLevels(int ms) { if (! offlineOnly) scanAt = Time::getMillisecondCounter() + (uint32) ms; }
void GlutkernProcessor::pollScan()      // Nachrichten-Thread
{
    if (scanAt == 0 || Time::getMillisecondCounter() < scanAt || ! prepared) return; if (rg[GAutoLvl]->load() < 0.5f) return; scanAt = 0; ++scanId;
    if (! autoScan) return; if (! scanner.isThreadRunning()) scanner.startThread(Thread::Priority::background); scanner.notify();
}
int GlutkernProcessor::measureLibrary(const std::function<bool()>& stop)
{
    static std::atomic<bool> here { false }; if (here.exchange(true)) return -1; struct Free { ~Free() { here = false; } } release; InterProcessLock one("Glutkern-Pegel-" + String::toHexString(library::root().getFullPathName().hashCode64())); if (! one.enter(0)) return -1; int n = 0; std::vector<int64> used; const bool eco = rg[GQuality]->load() > 0.5f; const float in = rg[GInGain]->load(); double saved = Time::getMillisecondCounterHiRes();      // misst schon eine andere Instanz, reicht das
    for (const auto& f : library::presets().findChildFiles(File::findFiles, true, "*.glut"))
    {
        if (stop()) break; const auto x = parseXML(f); if (! x) continue; const auto t = ValueTree::fromXml(*x); if (! t.hasType("Glutkern")) continue; auto p = std::make_unique<Patch>(Patch::fromTree(t)); uint32 miss = 0; int64 keys[NumScenes] {}; float v;
        for (int s = 0; s < NumScenes; ++s) if (p->valid[s]) { keys[s] = pegel::key(*p, s, eco, in, [](const String& q, int ty) { return library::resolve(q, library::folderOf(ty)); }); used.push_back(keys[s]); if (! levels.find(keys[s], v)) miss |= 1u << s; }
        if (miss == 0) continue; if (! measure(*p, miss, sr, eco, in, stop)) break; for (int s = 0; s < NumScenes; ++s) if (miss >> s & 1) { levels.put(keys[s], p->trim[s]); ++n; }
        if (const double now = Time::getMillisecondCounterHiRes(); now - saved > 5000) { saved = now; levels.save(); }
    }
    levels.save(stop() ? nullptr : &used); return n;
}
void GlutkernProcessor::Scanner::run()
{
    while (! threadShouldExit()) { const int id = p.scanId; if (p.measureLibrary([&] { return threadShouldExit() || id != p.scanId; }) < 0) { wait(20000); continue; } if (id == p.scanId) wait(-1); }
}
