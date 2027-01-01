// Preset-Verlauf: jede Fassung eines Presets bleibt als eigene Datei in Musik/Glutkern/Verlauf/<Bank>/<Name>/<Datum>.glut liegen.
#pragma once
#include "PluginProcessor.h"

namespace history
{
constexpr int Most = 100;      // so viele Fassungen je Preset, danach faellt die aelteste weg

inline juce::File folder(const juce::File& preset)
{
    if (! preset.isAChildOf(library::presets()) || ! preset.hasFileExtension("glut")) return {};
    return library::root().getChildFile("Verlauf").getChildFile(preset.getRelativePathFrom(library::presets()).dropLastCharacters(preset.getFileExtension().length()));
}
inline juce::Array<juce::File> versions(const juce::File& preset)      // neueste zuerst
{
    const auto d = folder(preset); if (d == juce::File()) return {}; auto f = d.findChildFiles(juce::File::findFiles, false, "*.glut");
    std::sort(f.begin(), f.end(), [](const juce::File& a, const juce::File& b) { return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension()) > 0; }); return f;
}
inline juce::String dateText(const juce::File& version) { const auto n = version.getFileNameWithoutExtension(); return n.substring(0, 10) + "  " + n.substring(11, 16).replaceCharacter('-', ':'); }
inline bool read(const juce::File& f, gk::Patch& p) { const auto x = juce::parseXML(f); if (! x) return false; const auto t = juce::ValueTree::fromXml(*x); if (! t.hasType("Glutkern")) return false; p = gk::Patch::fromTree(t); return true; }

// Gleicher Klang? Name, gewaehlte Szene und die gemessene Lautheit zaehlen nicht.
inline bool same(const gk::Patch& a, const gk::Patch& b)
{
    using namespace gk; if (a.chain.split != b.chain.split || std::abs(a.bpm - b.bpm) > 0.05) return false; for (int l = 0; l < NumLanes; ++l) if (a.chain.lane[l] != b.chain.lane[l]) return false;
    for (int s = 0; s < NumSlots; ++s) if (a.chain.slot[s].type != b.chain.slot[s].type || a.chain.slot[s].file != b.chain.slot[s].file || a.chain.slot[s].file2 != b.chain.slot[s].file2) return false;
    if (a.boostOwn != b.boostOwn) return false; if (a.boostOwn) for (int i = 0; i < NumBoost; ++i) if (std::abs(a.boost[i] - b.boost[i]) > 0.01f) return false;
    if (! (a.tune == b.tune)) return false; for (int i = 0; i < NumMoves; ++i) if (! (a.move[i] == b.move[i])) return false;
    for (int c = 0; c < NumScenes; ++c)
    {
        if (a.valid[c] != b.valid[c] || a.sceneName[c] != b.sceneName[c]) return false; if (! a.valid[c]) continue;
        for (int s = 0; s < NumSlots; ++s) if (a.chain.slot[s].type >= 0) for (int i = 0; i < PerSlot; ++i) if (std::abs(a.v[c][onOf(s) + i] - b.v[c][onOf(s) + i]) > 1e-4f) return false;
        for (int i = MixBase; i < NumVals; ++i) if (std::abs(a.v[c][i] - b.v[c][i]) > 0.01f) return false;
    }
    return true;
}
// Was an "then" anders ist als an "now", in Worten
inline juce::StringArray differences(const gk::Patch& now, const gk::Patch& then)
{
    using namespace gk; juce::StringArray r; const auto nm = [](int t) { return T(info(t).name); }; const auto file = [](const juce::String& f) { return f.isEmpty() ? T("eingebaut") : library::prettyName(juce::File(juce::File::isAbsolutePath(f) ? f : "/" + f)); };
    for (int s = 0; s < NumSlots; ++s)
    {
        const auto &a = now.chain.slot[s], &b = then.chain.slot[s];
        if (a.type != b.type) { if (b.type >= 0) r.addIfNotAlreadyThere(T("mit") + " " + nm(b.type)); if (a.type >= 0) r.addIfNotAlreadyThere(T("ohne") + " " + nm(a.type)); continue; } if (a.type < 0) continue;
        if (a.file != b.file) r.addIfNotAlreadyThere(nm(a.type) + ": " + file(b.file)); if (a.file2 != b.file2) r.addIfNotAlreadyThere(nm(a.type) + " B: " + (b.file2.isEmpty() ? T("Kein zweites Modell") : file(b.file2)));
        const auto& k = info(a.type).k; std::vector<bool> told(k.size() + 1, false);
        for (int c = 0; c < NumScenes; ++c) if (now.valid[c] && then.valid[c]) for (size_t i = 0; i <= k.size(); ++i)      // 0: an/aus
        {
            const int x = onOf(s) + (int) i; if (told[i] || std::abs(now.v[c][x] - then.v[c][x]) <= 1e-4f) continue; told[i] = true;
            r.add(i == 0 ? nm(a.type) + " " + T(then.v[c][x] > 0.5f ? "an" : "aus") : nm(a.type) + " " + T(k[i - 1].name) + " " + k[i - 1].text(then.v[c][x]));
        }
    }
    bool order = false, mix = false, scenes = false, names = false; float level = 0; bool lv = false; for (int l = 0; l < NumLanes; ++l) { std::vector<int> a, b; for (int s : now.chain.lane[l]) if (then.chain.slot[s].type == now.chain.slot[s].type) a.push_back(s); for (int s : then.chain.lane[l]) if (then.chain.slot[s].type == now.chain.slot[s].type) b.push_back(s); order = order || a != b; }
    for (int c = 0; c < NumScenes; ++c) { scenes = scenes || now.valid[c] != then.valid[c]; names = names || now.sceneName[c] != then.sceneName[c]; if (now.valid[c] && then.valid[c]) for (int i = MixBase; i < NumVals; ++i) if (std::abs(now.v[c][i] - then.v[c][i]) > 0.01f) { if (i == SceneLvl) { if (! lv) { lv = true; level = then.v[c][i]; } } else mix = true; } }
    if (now.chain.split != then.chain.split) r.add(T("Zwei Wege") + ": " + T(then.chain.split ? "An" : "Aus")); else if (order) r.add(T("andere Reihenfolge")); if (mix && now.chain.split && then.chain.split) r.add(T("andere Mischung")); if (lv) r.add(T("Szenen-Pegel") + " " + juce::String(level, 1) + " dB");
    { bool solo = now.boostOwn != then.boostOwn; if (now.boostOwn && then.boostOwn) for (int i = 0; i < NumBoost; ++i) solo = solo || std::abs(now.boost[i] - then.boost[i]) > 0.01f; if (solo) r.add(T(then.boostOwn ? "anderer Solo-Boost" : "ohne eigenen Solo-Boost")); }
    if (! (now.tune == then.tune)) r.add(T("anderes virtuelles Tuning"));
    for (int i = 0; i < NumMoves; ++i) if (! (now.move[i] == then.move[i])) { r.add(T("andere Bewegungen")); break; }
    if (scenes) r.add(T("andere Szenen")); else if (names) r.add(T("andere Szenennamen")); if (std::abs(now.bpm - then.bpm) > 0.05) r.add(T("Songtempo") + " " + juce::String(then.bpm, 1)); return r;
}

// Freier Name fuer eine Fassung aus dieser Sekunde. Immer hinter der hoechsten vergebenen Nummer: ein durch Loeschen
// frei gewordener Name stuende in der Liste an alter Stelle.
inline juce::File freeName(const juce::File& dir, const juce::String& second)
{
    int top = 0; for (auto& f : dir.findChildFiles(juce::File::findFiles, false, second + "*.glut")) top = juce::jmax(top, f.getFileNameWithoutExtension().substring(second.length() + 1).getIntValue(), 1);
    return dir.getChildFile(second + (top > 0 ? "-" + juce::String(top + 1) : juce::String()) + ".glut");
}
// Legt den jetzigen Inhalt der Preset-Datei in den Verlauf, falls er dort noch fehlt. Vor und nach dem Sichern sowie beim Laden:
// so bleibt auch erhalten, was ausserhalb von Glutkern ersetzt wurde.
inline void keep(const juce::File& preset)
{
    const auto d = folder(preset); if (d == juce::File() || ! preset.existsAsFile()) return; const auto have = versions(preset); for (auto& v : have) if (v.hasIdenticalContentTo(preset)) return;
    auto now = std::make_unique<gk::Patch>(), was = std::make_unique<gk::Patch>(); if (! read(preset, *now)) return; for (auto& v : have) if (read(v, *was) && same(*now, *was)) { preset.copyFileTo(v); return; }      // gleicher Klang, nur neu gemessen
    d.createDirectory(); const auto to = freeName(d, preset.getLastModificationTime().formatted("%Y-%m-%d %H-%M-%S"));
    if (preset.copyFileTo(to)) for (int i = Most - 1; i < have.size(); ++i) have.getReference(i).deleteFile();
}
inline void moved(const juce::File& from, const juce::File& to)      // Preset umbenannt: der Verlauf zieht mit
{
    const auto a = folder(from), b = folder(to); if (a == juce::File() || b == juce::File() || a == b || ! a.isDirectory()) return; b.createDirectory();
    for (auto& f : a.findChildFiles(juce::File::findFiles, false, "*.glut")) { auto t = b.getChildFile(f.getFileName()); if (t.existsAsFile()) t = freeName(b, f.getFileName().substring(0, 19)); f.moveFileTo(t); } if (a.getNumberOfChildFiles(juce::File::findFilesAndDirectories) == 0) a.deleteFile();
}
}
