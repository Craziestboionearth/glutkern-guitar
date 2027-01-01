#include "PluginProcessor.h"
using namespace juce;
using namespace gk;
static_assert(NumScenes == 8);
static const char* ending = ".setlist";

Setlists::Setlists(GlutkernProcessor& pr) : p(pr) { follow = settings::get("setlist_schalter", "1") != "0"; }
File Setlists::dir() { return library::root().getChildFile("Setlists"); }
File Setlists::fileOf(const String& n) { return dir().getChildFile(n + ending); }
File Setlists::presetFile(const String& rel) { return rel.isEmpty() ? File() : library::presets().getChildFile(rel); }
void Setlists::setFollow(bool on) { follow = on; settings::set("setlist_schalter", on ? "1" : "0"); }

// ---- Dateien
StringArray Setlists::names() { StringArray r; for (auto& f : dir().findChildFiles(File::findFiles, false, "*" + String(ending))) r.add(f.getFileNameWithoutExtension()); r.sortNatural(); return r; }
bool Setlists::read(const File& f, std::vector<Step>& l)
{
    const auto x = parseXML(f); if (! x || ! x->hasTagName("Setlist")) return false; l.clear();
    for (auto* e : x->getChildWithTagNameIterator("Schritt")) { Step s; s.title = e->getStringAttribute("titel"); s.preset = e->getStringAttribute("preset"); s.scene = jlimit(0, NumScenes - 1, e->getIntAttribute("szene", 1) - 1); if (const double b = e->getDoubleAttribute("bpm"); b > 0) s.bpm = jlimit(40.0, 240.0, b); s.part = e->getBoolAttribute("teil") && ! l.empty(); s.song = e->getStringAttribute("song"); s.own = s.song.isNotEmpty() && e->getBoolAttribute("eigen"); if (s.title == s.song) s.title.clear(); l.push_back(s); }
    resolve(l); return true;
}
bool Setlists::write(const File& f, const std::vector<Step>& l)
{
    XmlElement x("Setlist"); x.setAttribute("format", 1); for (auto& s : l) { auto* e = x.createNewChildElement("Schritt"); if (const auto t = s.title.isNotEmpty() ? s.title : s.song; t.isNotEmpty()) e->setAttribute("titel", t); if (s.song.isNotEmpty()) { e->setAttribute("song", s.song); if (s.own) e->setAttribute("eigen", true); }      /* Titel, Preset, Szene und Tempo stehen immer dabei: aeltere Fassungen und fehlende Songs */ e->setAttribute("preset", s.preset); e->setAttribute("szene", s.scene + 1); if (s.bpm > 0) e->setAttribute("bpm", s.bpm); if (s.part) e->setAttribute("teil", true); }
    f.getParentDirectory().createDirectory(); return x.writeTo(f);
}
bool Setlists::resolve(std::vector<Step>& l)      // Schritte mit Song zeigen immer dessen heutigen Stand
{
    bool any = false; for (auto& s : l) { if (s.song.isEmpty()) continue; Songs::Song q; const auto was = s; s.lost = ! Songs::read(Songs::fileOf(s.song), q); s.extra.clear(); if (! s.lost) { if (q.preset.isNotEmpty()) s.preset = q.preset; if (! s.own) { s.scene = q.scene; s.bpm = q.bpm; } s.extra = Songs::about(q); } any = any || s.lost != was.lost || s.extra != was.extra || s.preset != was.preset || s.scene != was.scene || s.bpm != was.bpm; } return any;
}
void Setlists::songsChanged() { if (resolve(list)) ++revision; }
void Setlists::songMoved(const String& from, const String& to) { for (auto& n : names()) { std::vector<Step> l; if (! read(fileOf(n), l)) continue; bool any = false; for (auto& s : l) if (s.song == from) { s.song = to; any = true; } if (any) { resolve(l); write(fileOf(n), l); } } }
void Setlists::save()
{
    if (! list.empty()) list.front().part = false; ++revision; if (title.isEmpty()) return; const auto f = fileOf(title); problem = write(f, list) ? String() : T("Die Setlist ließ sich nicht sichern"); stamp = f.loadFileAsString().hashCode64();
}
void Setlists::refresh()
{
    if (title.isEmpty()) return; songsChanged(); const auto f = fileOf(title); if (! f.existsAsFile()) return; const auto t = f.loadFileAsString().hashCode64(); if (t == stamp) return;      // Inhalt statt Datum: das hat nur Sekunden
    std::vector<Step> l; if (! read(f, l)) return; list = std::move(l); stamp = t; at = jmin(at, size() - 1); ++revision;
}
bool Setlists::open(const String& n)
{
    std::vector<Step> l; const auto f = fileOf(n); if (n.isEmpty() || ! read(f, l)) return false; title = n; list = std::move(l); stamp = f.loadFileAsString().hashCode64(); at = -1; problem.clear(); ++revision; settings::set("setlist", n); return true;
}
String Setlists::create(const String& wish)
{
    auto n = File::createLegalFileName(wish.trim()); if (n.isEmpty()) n = "Setlist"; const auto base = n; for (int i = 2; fileOf(n).exists(); ++i) n = base + " " + String(i); if (! write(fileOf(n), {})) { problem = T("Die Setlist ließ sich nicht sichern"); return {}; } open(n); return n;
}
bool Setlists::rename(const String& wish)
{
    const auto n = File::createLegalFileName(wish.trim()); if (n == title) return true; if (n.isEmpty() || title.isEmpty()) return false; const auto a = fileOf(title), b = fileOf(n); if (b.exists() && ! n.equalsIgnoreCase(title)) return false; if (! a.moveFileTo(b)) return false; title = n; settings::set("setlist", n); ++revision; return true;
}
String Setlists::duplicate() { if (title.isEmpty()) return {}; const auto l = list; const auto n = create(title); if (n.isEmpty()) return {}; list = l; save(); return n; }
bool Setlists::trash() { if (title.isEmpty() || ! fileOf(title).moveToTrash()) return false; title.clear(); list.clear(); at = -1; ++revision; settings::set("setlist", {}); return true; }
void Setlists::recall(const String& n, int i)
{
    std::vector<Step> l; const auto want = n.isNotEmpty() ? n : settings::get("setlist"); const auto f = fileOf(want); if (want.isEmpty() || ! read(f, l)) return;
    title = want; list = std::move(l); stamp = f.loadFileAsString().hashCode64(); at = n.isNotEmpty() && isPositiveAndBelow(i, size()) ? i : -1; ownTempo = at >= 0 && tempoOf(at) > 0; ++revision;
}
void Setlists::presetMoved(const String& from, const String& to) { for (auto& n : names()) { std::vector<Step> l; if (! read(fileOf(n), l)) continue; bool any = false; for (auto& s : l) if (s.preset == from) { s.preset = to; any = true; } if (any) write(fileOf(n), l); } }

// ---- Bearbeiten
int Setlists::add(Step s, int before)
{
    if (title.isEmpty() && create("Setlist").isEmpty()) return -1; const int i = isPositiveAndBelow(before, size()) ? before : size(); if (at >= i) ++at; list.insert(list.begin() + i, std::move(s)); save(); return i;
}
bool Setlists::addPreset(const File& f)
{
    if (! f.isAChildOf(library::presets())) return false; Step s; s.preset = f.getRelativePathFrom(library::presets()); const auto& k = info(s.preset); if (! k.there) return false; s.scene = k.scene; return add(s) >= 0;
}
bool Setlists::addSong(const String& n) { Step s; s.song = n; std::vector<Step> l { s }; resolve(l); return ! l[0].lost && add(l[0]) >= 0; }
bool Setlists::addCurrent()
{
    if (p.presetFile == File() || ! p.presetFile.isAChildOf(library::presets()) || ! p.presetFile.existsAsFile()) return false;
    Step s; s.preset = p.presetFile.getRelativePathFrom(library::presets()); s.scene = p.scene(); s.part = ! list.empty() && list.back().preset == s.preset && list.back().scene != s.scene; return add(s) >= 0;       // naechste Szene desselben Presets: gleicher Song
}
void Setlists::expandScenes(int i)
{
    if (! isPositiveAndBelow(i, size())) return; const auto s = list[(size_t) i]; const auto k = info(s.preset); std::vector<Step> more; for (int c = 0; c < NumScenes; ++c) if ((k.scenes >> c & 1) && c != s.scene) { Step x; x.preset = s.preset; x.scene = c; x.part = true; more.push_back(x); }
    if (more.empty()) return; if (at > i) at += (int) more.size(); list.insert(list.begin() + i + 1, more.begin(), more.end()); save();
}
void Setlists::remove(int i)
{
    if (! isPositiveAndBelow(i, size())) return; const auto s = list[(size_t) i]; if (! s.part && i + 1 < size() && list[(size_t) i + 1].part) { auto& n = list[(size_t) i + 1]; n.part = false; if (s.title.isNotEmpty()) n.title = s.title; if (n.bpm <= 0) n.bpm = s.bpm; if (n.song.isEmpty() && s.song.isNotEmpty() && n.preset == s.preset) { n.song = s.song; n.own = true; } }     // der Song behaelt Titel und Tempo
    list.erase(list.begin() + i); if (at >= i) --at; save();      // faellt der laufende Schritt weg, kommt beim naechsten Tritt sein Nachfolger
}
void Setlists::move(int from, int gap)
{
    if (! isPositiveAndBelow(from, size()) || gap < 0 || gap > size()) return; int end = from + 1; if (! list[(size_t) from].part) { while (end < size() && list[(size_t) end].part) ++end; while (gap < size() && list[(size_t) gap].part) ++gap; }      // ein Song wandert mit allen Schritten und landet nie mitten in einem anderen
    if (gap >= from && gap <= end) return; std::vector<int> o; for (int i = 0; i <= size(); ++i) { if (i == gap) for (int k = from; k < end; ++k) o.push_back(k); if (i < size() && (i < from || i >= end)) o.push_back(i); }
    std::vector<Step> l; int now = -1; for (int k : o) { if (k == at) now = (int) l.size(); l.push_back(list[(size_t) k]); } list = std::move(l); at = now; save();
}
void Setlists::change(int i, const Step& to)      // Szene, Tempo und Sound gehoeren zum Song und gelten damit ueberall, wo er vorkommt
{
    if (! isPositiveAndBelow(i, size())) return; auto s = to; const auto was = list[(size_t) i]; if (s.song.isNotEmpty() && s.own && s.preset != was.preset) { s.song.clear(); s.own = false; }
    if (s.song.isNotEmpty() && ! s.own && (s.preset != was.preset || s.scene != was.scene || s.bpm != was.bpm)) { if (s.bpm <= 0) s.bpm = info(s.preset).bpm; p.songs.edit(s.song, [&](Songs::Song& q) { q.preset = s.preset; q.scene = s.scene; q.bpm = s.bpm; }); }
    list[(size_t) i] = s; resolve(list); save();
}
bool Setlists::useCurrent(int i)
{
    if (! isPositiveAndBelow(i, size()) || p.presetFile == File() || ! p.presetFile.isAChildOf(library::presets())) return false; auto s = list[(size_t) i]; s.preset = p.presetFile.getRelativePathFrom(library::presets()); s.scene = p.scene(); change(i, s); return true;
}

// ---- Spielen
bool Setlists::go(int i)
{
    refresh(); if (! isPositiveAndBelow(i, size())) return false; const int was = isPositiveAndBelow(at, size()) ? songFrom(at) : -1, from = songFrom(i); const bool ok = sound(i);
    if (from < 0) p.songs.leave(); else if (const auto n = songOf(i); from != was || p.songs.name() != n) p.songs.follow(n); return ok;      // im selben Song laeuft der Track weiter
}
bool Setlists::sound(int i)
{
    at = i; ++revision; problem = trouble(i); const auto s = list[(size_t) i]; const auto f = presetFile(s.preset); if (! info(s.preset).there) return false;      // der Platz zaehlt trotzdem weiter, der Sound bleibt
    bool fresh = false; if (f != p.presetFile) { if (! p.loadPreset(f, s.scene)) { problem = T("Dieses Preset ist nicht lesbar."); return false; } fresh = true; } else if (p.sceneUsed(s.scene)) p.setScene(s.scene);
    if (const double b = tempoOf(i); b > 0) { p.setGlobal(GTempo, float(b)); ownTempo = true; } else { if (! fresh && ownTempo && info(s.preset).bpm > 0) p.setGlobal(GTempo, float(jlimit(40.0, 240.0, info(s.preset).bpm))); ownTempo = false; }
    return true;
}
void Setlists::next(int d) { if (at < 0) { if (d > 0) go(0); return; } const int i = at + d; if (isPositiveAndBelow(i, size())) go(i); }      // an den Enden stehen bleiben, nie im Kreis
void Setlists::song(int d)
{
    if (at < 0) { if (d > 0) go(0); return; } if (d > 0) { for (int i = at + 1; i < size(); ++i) if (! list[(size_t) i].part) { go(i); return; } return; }
    const int s = songStart(at); if (at > s) go(s); else if (s > 0) go(songStart(s - 1));      // erst zum Anfang des Songs, dann zum vorigen
}
Setlists::Now Setlists::now() const
{
    Now n; n.list = title; n.count = size(); n.index = at; if (at < 0 || at >= size()) return n; const int s = songStart(at); n.title = label(s); if (at > s) n.part = label(at); else if (at + 1 < size() && list[(size_t) at + 1].part) n.part = sceneName(list[(size_t) at]); if (at + 1 < size()) n.next = label(at + 1); return n;
}

// ---- Anzeige
const Setlists::Info& Setlists::info(const String& rel) const
{
    auto& k = cache[rel]; const auto f = presetFile(rel); const auto t = f.existsAsFile() ? f.getLastModificationTime().toMilliseconds() : 0; if (k.stamp == t) return k; k = {}; k.stamp = t; const auto x = t != 0 ? parseXML(f) : nullptr; if (! x) return k; const auto v = ValueTree::fromXml(*x); if (! v.hasType("Glutkern")) return k;
    const auto q = Patch::fromTree(v); k.there = true; k.scene = q.scene; k.bpm = q.bpm; for (int i = 0; i < NumScenes; ++i) { if (q.valid[i]) k.scenes |= 1u << i; k.names[i] = q.sceneName[i]; } return k;
}
String Setlists::trouble(int i) const { if (! isPositiveAndBelow(i, size())) return {}; const auto& s = list[(size_t) i]; const auto& k = info(s.preset); return s.lost ? T("Song fehlt:") + " " + s.song : ! k.there ? T("Preset fehlt:") + " " + File::createFileWithoutCheckingPath("/" + s.preset).getFileNameWithoutExtension() : ! (k.scenes >> s.scene & 1) ? T("Diese Szene gibt es im Preset nicht mehr") : String(); }
String Setlists::sceneName(const Step& s) const { const auto& n = info(s.preset).names[s.scene]; return n.isEmpty() ? T("Szene ") + String(s.scene + 1) : n; }
String Setlists::label(int i) const { if (! isPositiveAndBelow(i, size())) return {}; const auto& s = list[(size_t) i]; return s.title.isNotEmpty() ? s.title : s.song.isNotEmpty() && ! (s.own && s.part) ? s.song : s.part ? sceneName(s) : File::createFileWithoutCheckingPath("/" + s.preset).getFileNameWithoutExtension(); }
int Setlists::songStart(int i) const { while (i > 0 && list[(size_t) i].part) --i; return i; }
int Setlists::songFrom(int i) const { for (; isPositiveAndBelow(i, size()); --i) { if (list[(size_t) i].song.isNotEmpty()) return i; if (! list[(size_t) i].part) break; } return -1; }      // Schritt, dessen Song hier gilt
String Setlists::songOf(int i) const { const int k = songFrom(i); return k >= 0 ? list[(size_t) k].song : String(); }
int Setlists::songNumber(int i) const { int n = 0; for (int k = 0; k <= i && k < size(); ++k) n += ! list[(size_t) k].part; return n; }
double Setlists::tempoOf(int i) const { for (; i >= 0; --i) { if (list[(size_t) i].bpm > 0) return list[(size_t) i].bpm; if (! list[(size_t) i].part) break; } return 0; }      // gilt bis zum Ende des Songs
