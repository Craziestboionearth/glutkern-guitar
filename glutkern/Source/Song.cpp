#include "PluginProcessor.h"
using namespace juce;
using namespace gk;
namespace
{
const char* ending = ".song";
const int trackIds[Songs::NumTrack] { Practice::TLevel, Practice::TSpeed, Practice::TShift, Practice::TLoop };
const int beatIds[Songs::NumBeat] { Practice::MMeter, Practice::CountIn, Practice::DGroove, Practice::DKit, Practice::DCymbal, Practice::DLevel, Practice::DFill, Practice::DStart };
const char* trackKeys[Songs::NumTrack] { "pegel", "tempo", "halbtoene", "schleife" };
const char* beatKeys[Songs::NumBeat] { "takt", "einzaehlen", "groove", "set", "becken", "pegel", "fills", "start" };
constexpr int CountInAt = 1;      // Takt und Einzaehler gelten auch ohne Drums
const float trackDefaults[Songs::NumTrack] { -6, 100, 0, 0 }, beatDefaults[Songs::NumBeat] { 2, 0, 0, 0, 0, -6, 2, 0 };
float number(const XmlElement& x, const char* key, float def) { const double v = x.getDoubleAttribute(key, def); return std::isfinite(v) ? float(jlimit(-1000.0, 1000.0, v)) : def; }
double seconds(const XmlElement& x, const char* key) { const double v = x.getDoubleAttribute(key); return std::isfinite(v) ? jlimit(0.0, Practice::MaxMinutes * 60.0, v) : 0; }
}

File Songs::dir() { return library::root().getChildFile("Songs"); }
File Songs::fileOf(const String& n) { return dir().getChildFile(n + ending); }
StringArray Songs::names() { StringArray r; for (auto& f : dir().findChildFiles(File::findFiles, false, "*" + String(ending))) r.add(f.getFileNameWithoutExtension()); r.sortNatural(); return r; }

// ---- Dateien
bool Songs::read(const File& f, Song& s)
{
    const auto x = f.existsAsFile() ? parseXML(f) : nullptr; if (! x || ! x->hasTagName("Song")) return false; s = {}; s.preset = x->getStringAttribute("preset"); s.scene = jlimit(0, NumScenes - 1, x->getIntAttribute("szene", 1) - 1); if (const double b = x->getDoubleAttribute("bpm"); b > 0) s.bpm = jlimit(40.0, 240.0, b); s.autoplay = x->getBoolAttribute("sofort");
    for (int i = 0; i < NumTrack; ++i) s.t[(size_t) i] = trackDefaults[i]; for (int i = 0; i < NumBeat; ++i) s.d[(size_t) i] = beatDefaults[i];
    if (const auto* q = x->getChildByName("Track")) { if (const auto path = q->getStringAttribute("datei"); File::isAbsolutePath(path)) s.track = File(path); for (int i = 0; i < NumTrack; ++i) s.t[(size_t) i] = number(*q, trackKeys[i], trackDefaults[i]); s.a = seconds(*q, "a"); s.b = seconds(*q, "b"); }
    if (const auto* q = x->getChildByName("Drums")) { s.drums = q->getBoolAttribute("an"); for (int i = 0; i < NumBeat; ++i) s.d[(size_t) i] = number(*q, beatKeys[i], beatDefaults[i]); }
    if (const auto* q = x->getChildByName("Wechsel"))
    {
        s.autoCue = ! q->getBoolAttribute("aus"); for (const auto* e : q->getChildWithTagNameIterator("W")) { Cue c { seconds(*e, "t"), e->hasAttribute("boost") ? (e->getBoolAttribute("boost") ? int(Cue::BoostOn) : int(Cue::BoostOff)) : e->getIntAttribute("szene") - 1 }; if (c.boost() == e->hasAttribute("boost")) s.cues.push_back(c); } tidy(s.cues);
    }
    if (const auto* q = x->getChildByName("Notizen")) s.notes = q->getAllSubText(); return true;
}
bool Songs::write(const File& f, const Song& s)
{
    XmlElement x("Song"); x.setAttribute("format", 1); x.setAttribute("preset", s.preset); x.setAttribute("szene", s.scene + 1); if (s.bpm > 0) x.setAttribute("bpm", s.bpm); if (s.autoplay) x.setAttribute("sofort", true);
    if (s.track != File()) { auto* q = x.createNewChildElement("Track"); q->setAttribute("datei", s.track.getFullPathName()); for (int i = 0; i < NumTrack; ++i) q->setAttribute(trackKeys[i], s.t[(size_t) i]); q->setAttribute("a", s.a); q->setAttribute("b", s.b); }
    { auto* q = x.createNewChildElement("Drums"); q->setAttribute("an", s.drums); for (int i = 0; i < NumBeat; ++i) q->setAttribute(beatKeys[i], s.d[(size_t) i]); }
    if (! s.cues.empty() || ! s.autoCue) { auto* q = x.createNewChildElement("Wechsel"); if (! s.autoCue) q->setAttribute("aus", true); for (auto& c : s.cues) { auto* e = q->createNewChildElement("W"); e->setAttribute("t", String(c.at, 3)); if (c.boost()) e->setAttribute("boost", c.what == Cue::BoostOn); else e->setAttribute("szene", c.what + 1); } }
    if (s.notes.isNotEmpty()) x.createNewChildElement("Notizen")->addTextElement(s.notes); f.getParentDirectory().createDirectory(); return x.writeTo(f);
}
String Songs::about(const Song& s) { StringArray r; if (s.track != File()) r.add(s.track.getFileNameWithoutExtension()); if (s.drums) r.add("Drums"); return r.joinIntoString(" + "); }

// ---- Verwalten
void Songs::capture(Song& s) const
{
    const auto& u = p.practice; s.preset = p.presetFile.getRelativePathFrom(library::presets()); s.bpm = jlimit(40.0, 240.0, std::round((p.tempoFromHost() ? p.tempo() : double(p.globalNow(GTempo))) * 100) / 100);
    s.track = u.file(); for (int i = 0; i < NumTrack; ++i) s.t[(size_t) i] = u.value(trackIds[i]); s.a = u.loopA(); s.b = u.loopEnd(); for (int i = 0; i < NumBeat; ++i) s.d[(size_t) i] = u.value(beatIds[i]);
}
static bool savedPreset(GlutkernProcessor& p) { return p.presetFile != File() && p.presetFile.isAChildOf(library::presets()) && p.presetFile.existsAsFile(); }
String Songs::create(const String& wish)
{
    if (! savedPreset(p)) { problem = T("Sichere den Sound zuerst als Preset."); return {}; } auto n = File::createLegalFileName(wish.trim()); if (n.isEmpty()) n = "Song"; const auto base = n; for (int i = 2; fileOf(n).exists(); ++i) n = base + " " + String(i);
    Song s; capture(s); s.scene = p.scene(); s.drums = p.practice.drumsOn(); if (! write(fileOf(n), s)) { problem = T("Der Song ließ sich nicht sichern"); return {}; } cur = n; now = s; active = false; problem.clear(); ++revision; return n;
}
bool Songs::update()
{
    if (cur.isEmpty()) return false; if (! savedPreset(p)) { problem = T("Sichere den Sound zuerst als Preset."); return false; }
    return edit(cur, [this](Song& s) { const auto was = s.preset; capture(s); if (s.preset != was) s.scene = p.scene(); });
}
bool Songs::edit(const String& n, const std::function<void(Song&)>& change)
{
    Song s; if (n.isEmpty() || ! read(fileOf(n), s)) { problem = T("Song fehlt:") + " " + n; return false; } change(s); if (! write(fileOf(n), s)) { problem = T("Der Song ließ sich nicht sichern"); return false; }
    if (n == cur) now = s; problem.clear(); ++revision; p.sets.songsChanged(); return true;
}
bool Songs::rename(const String& wish)
{
    const auto n = File::createLegalFileName(wish.trim()); if (n == cur) return true; if (n.isEmpty() || cur.isEmpty()) return false; const auto a = fileOf(cur), b = fileOf(n); if (b.exists() && ! n.equalsIgnoreCase(cur)) return false; if (! a.moveFileTo(b)) return false;
    Setlists::songMoved(cur, n); cur = n; ++revision; p.sets.refresh(); return true;
}
String Songs::duplicate() { if (cur.isEmpty()) return {}; auto n = cur; for (int i = 2; fileOf(n).exists(); ++i) n = cur + " " + String(i); if (! fileOf(cur).copyFileTo(fileOf(n))) { problem = T("Der Song ließ sich nicht sichern"); return {}; } cur = n; ++revision; return n; }
bool Songs::trash() { if (cur.isEmpty() || ! fileOf(cur).moveToTrash()) return false; stop(); cur.clear(); now = {}; ++revision; p.sets.songsChanged(); return true; }
void Songs::setTrack(const File& f) { if (cur.isEmpty()) return; stop(); if (f == File()) p.practice.withoutTrack(); else p.practice.open(f); auto& u = p.practice; edit(cur, [&](Song& s) { s.track = f; for (int i = 0; i < NumTrack; ++i) s.t[(size_t) i] = u.value(trackIds[i]); s.a = u.loopA(); s.b = u.loopEnd(); }); }
void Songs::presetMoved(const String& from, const String& to) { for (auto& n : names()) if (Song s; read(fileOf(n), s) && s.preset == from) { s.preset = to; write(fileOf(n), s); } }
void Songs::reread() { if (cur.isEmpty()) return; if (Song s; read(fileOf(cur), s)) now = s; }      // eine andere Glutkern-Instanz kann die Datei geaendert haben

// ---- Automatische Wechsel
static_assert(NumScenes == Cue::BoostOn);
bool Songs::setCues(std::vector<Cue> l) { tidy(l); return edit(cur, [&](Song& s) { s.cues = std::move(l); }); }
String Songs::cueName(const Cue& c) const { if (c.boost()) return T(c.what == Cue::BoostOn ? "Boost an" : "Boost aus"); Setlists::Step x; x.preset = now.preset; x.scene = c.what; return p.sets.sceneName(x); }
bool Songs::cuesFit() const { const auto& u = p.practice; return cur.isNotEmpty() && now.track != File() && u.state() == Practice::State::Ready && u.file() == now.track; }
CuePlan Songs::plan() const
{
    CuePlan r; if (now.cues.empty() || ! now.autoCue || ! cuesFit()) return r; const bool mine = p.presetFile == library::presets().getChildFile(now.preset);      // die Szenen gehoeren zum Preset des Songs, der Boost geht mit jedem
    for (auto& c : now.cues) if (c.boost() || (mine && p.sceneUsed(c.what))) { r.c[r.n++] = c; (c.boost() ? r.boost : r.scenes) = true; if (r.n == Cue::Max) break; } if (r.scenes && p.sceneUsed(now.scene)) r.first = now.scene; return r;
}
bool Songs::differs() const
{
    if (cur.isEmpty()) return false; Song s; capture(s); const auto off = [](double x, double y, double by) { return std::abs(x - y) > by; }; if (s.preset != now.preset || (now.bpm > 0 && off(s.bpm, now.bpm, 0.02)) || s.track != now.track) return true;
    if (s.track != File() && p.practice.state() == Practice::State::Ready) { for (int i = 0; i < NumTrack; ++i) if (off(s.t[(size_t) i], now.t[(size_t) i], 0.01)) return true; if (off(s.a, now.a, 0.002) || off(s.b, now.b, 0.002)) return true; }
    for (int i = 0; i < NumBeat; ++i) if ((now.drums || i <= CountInAt) && off(s.d[(size_t) i], now.d[(size_t) i], 0.01)) return true; return false;
}

// ---- Spielen
bool Songs::take(const String& n)
{
    Song s; if (! read(fileOf(n), s)) { leave(); problem = T("Song fehlt:") + " " + n; ++revision; return false; } stop(); cur = n; now = s; problem.clear(); ++revision; return true;
}
void Songs::equip()      // alles ausser dem Preset
{
    auto& u = p.practice; if (now.bpm > 0) p.setGlobal(GTempo, float(now.bpm)); u.setDrums(false); for (int i = 0; i < NumBeat; ++i) u.set(beatIds[i], now.d[(size_t) i]); u.keepMeter(); u.load(now.track, now.t, now.a, now.b); if (now.autoplay) start();
}
bool Songs::load(const String& n)
{
    if (! take(n)) return false; const auto f = library::presets().getChildFile(now.preset); bool ok = now.preset.isNotEmpty() && f.existsAsFile();
    if (ok && f != p.presetFile) ok = p.loadPreset(f, now.scene); else if (ok && p.sceneUsed(now.scene)) p.setScene(now.scene);
    if (! ok) problem = T("Preset fehlt:") + " " + File::createFileWithoutCheckingPath("/" + now.preset).getFileNameWithoutExtension(); equip(); return ok;
}
bool Songs::follow(const String& n) { if (! take(n)) return false; equip(); return true; }
void Songs::leave() { if (cur.isEmpty()) return; stop(); p.practice.withoutTrack(); cur.clear(); now = {}; problem.clear(); ++revision; }
void Songs::start()
{
    if (cur.isEmpty()) return; auto& u = p.practice; withTrack = u.file() != File(); if (! withTrack && ! now.drums) return; u.begin(now.drums); active = true;
}
void Songs::stop() { if (! std::exchange(active, false)) return; p.practice.pause(); if (now.drums) p.practice.setDrums(false); }
void Songs::tick()
{
    const auto& u = p.practice; if (active && (withTrack ? ! u.playing() : ! u.drumsOn())) stop();      // Track zu Ende oder von Hand angehalten: die Drums hoeren mit auf
    if (const bool f = cur.isNotEmpty() && now.track != File() && u.file() == now.track && u.state() == Practice::State::Failed; f != failed) { failed = f; ++revision; ++p.sets.revision; }
}
String Songs::trouble() const { return problem.isNotEmpty() ? problem : failed ? p.practice.error() : String(); }
void Songs::recall(const String& n)      // nach dem Neustart: der Uebungsbereich hat seinen Stand selbst behalten
{
    Song s; active = false; problem.clear(); ++revision; if (n.isEmpty() || ! read(fileOf(n), s)) { cur.clear(); now = {}; return; } cur = n; now = s; if (s.track == File()) p.practice.withoutTrack(); else if (p.practice.file() != s.track) p.practice.load(s.track, s.t, s.a, s.b);
}
