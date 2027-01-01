#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "HandySeite.h"
using namespace juce;

static const char* const handyTexte[] { "Aufnahme", "Loop schließen", "Overdub", "Overdub aus", "Abspielen", "Stopp", "Rückgängig", "Wiederholen", "Löschen", "Halbes Tempo", "Rückwärts", "Ausblenden", "Am Ende stoppen", "Auto-Start", "Ganze Takte", "Sichern", "Laden", "Mehr", "Suchen", "Schließen",
    "Eigene", "Neuer Sound", ", geändert", "halbes Tempo", "rückwärts", "blendet aus", "stoppt am Ende", "läuft bis zum Taktende", "Wartet auf den ersten Ton", "Kein Loop", "Nimmt auf", "Overdub läuft", "Gestoppt", "Spielt", "Favoriten", "Nichts gefunden", "Vorheriges Preset", "Nächstes Preset", "Halten zum Löschen",
    "Handy-Fernbedienung", "Code", "Verbinden", "Der Code stimmt nicht.", "Zu viele Versuche. Warte kurz.", "Keine Verbindung zu Glutkern", "Handy und Mac müssen im selben WLAN sein.", "In Glutkern läuft gerade kein Audio", "Öffne in Glutkern zuerst Mehr → Handy-Fernbedienung.", "Öffne in Glutkern Mehr → Handy-Fernbedienung und tippe den Code ein.",
    "Solo-Boost", "Presets", "Setlist", "Setlist: Schritt vor", "Setlist: Schritt zurück", "Als Nächstes:", "Von vorn starten", "Setlist beenden", "Noch leer" };

Handy::Handy(GlutkernProcessor& pr) : p(pr)
{
    // Diese Funktionen laufen im Server-Thread: nur Dateien lesen und Atomics anfassen.
    server.allowed = [] { return enabled(); }; server.secret = [] { return key(); }; server.stored = [] { return settings::get("handy_geraete"); };
    server.page = [] { auto* o = new DynamicObject(); const var v(o); for (auto* t : handyTexte) { const auto k = String(CharPointer_UTF8(t)); o->setProperty(k, T(k)); } return String(CharPointer_UTF8(handySeite)).replace("@SPRACHE@", lang::ids[lang::current]).replace("@TEXTE@", JSON::toString(v, true).replace("</", "<\\/")); };
    server.presets = [this] { return presetList(); }; server.setlists = [this] { return setLists(); }; server.quick = [this](const var& v) { return loopCommand(v); };
    server.live = [this] { const auto& L = p.engine.looper; const double sr = jmax(1.0, L.sr); return "\"len\":" + String(roundToInt(L.lenA / sr * 1000)) + ",\"pos\":" + String(roundToInt(L.posA / sr * 1000)); };
}
bool Handy::enabled() { return settings::get("handy") == "an"; }
String Handy::key() { return settings::get("handy_schluessel"); }
void Handy::start()
{
    if (server.running() || ! enabled()) return;
    if (server.icon.isEmpty()) { Image im(Image::ARGB, 180, 180, true); { Graphics g(im); g.drawImageAt(ui::makeIcon(180, 1), 0, 0); g.drawImageAt(ui::makeIcon(180, 2), 0, 0); } MemoryOutputStream o(server.icon, false); PNGImageFormat().writeImageToStream(im, o); }
    server.start(port);
}
void Handy::enable(bool on)
{
    if (on && key().isEmpty()) settings::set("handy_schluessel", HandyServer::random(16)); settings::set("handy", on ? "an" : "aus");
    if (on) start(); else { const bool other = server.state == HandyServer::Busy; server.stop(); if (other) HandyServer::release(port, key()); }     // ausschalten gilt fuer alle Fenster
}
void Handy::takeOver() { HandyServer::release(port, key()); }

void Handy::tick()
{
    for (auto& a : server.take()) act(a);
    if (server.devicesChanged.exchange(false)) settings::set("handy_geraete", server.store());
    if (const uint32 now = Time::getMillisecondCounter(), a = p.remote.alive; a != seen) { seen = a; seenAt = now; }
    if (++count % 4 == 0 && server.state == HandyServer::Ready) server.publish(snapshot());
}
String Handy::snapshot() const
{
    auto* o = new DynamicObject(); const var v(o); o->setProperty("preset", p.presetName); o->setProperty("id", p.ownKey()); o->setProperty("bank", p.presetFile == File() ? String() : p.bank); o->setProperty("dirty", p.dirty); o->setProperty("boost", p.boostOn()); o->setProperty("audio", seenAt != 0 && Time::getMillisecondCounter() - seenAt < 800); o->setProperty("scene", p.scene());
    Array<var> s; for (int i = 0; i < GlutkernProcessor::NumScenes; ++i) { auto* q = new DynamicObject(); q->setProperty("name", p.sceneName(i)); q->setProperty("used", p.sceneUsed(i) || i == p.scene()); s.add(var(q)); } o->setProperty("scenes", s);
    const auto& L = p.engine.looper; auto* l = new DynamicObject(); o->setProperty("loop", var(l)); l->setProperty("state", L.state.load()); l->setProperty("undos", L.undos.load()); l->setProperty("redos", L.redos.load()); l->setProperty("half", L.half.load()); l->setProperty("rev", L.reverse.load()); l->setProperty("armed", L.armed.load()); l->setProperty("wait", L.closing.load()); l->setProperty("out", L.ending.load());
    l->setProperty("snap", p.globalNow(GLoopSnap) > 0.5f); l->setProperty("busy", p.loops.busy.load()); l->setProperty("saved", p.loops.saved()); l->setProperty("files", p.loops.any.load());
    const auto n = p.sets.now(); auto* q = new DynamicObject(); o->setProperty("sets", var(q)); q->setProperty("rev", (int64) p.sets.revision); q->setProperty("open", n.list); q->setProperty("run", p.sets.running()); q->setProperty("i", n.index); q->setProperty("n", n.count); q->setProperty("next", n.next); q->setProperty("bad", p.sets.problem); return JSON::toString(v, true);
}
String Handy::presetList() const
{
    Array<var> banks, fav; for (auto& b : p.banks()) { Array<var> names; for (auto& f : p.bankFiles(b)) names.add(f.getFileNameWithoutExtension()); if (names.isEmpty()) continue; auto* o = new DynamicObject(); o->setProperty("n", b); o->setProperty("p", names); banks.add(var(o)); }
    StringArray l; l.addLines(library::root().getChildFile("favoriten.txt").loadFileAsString()); l.removeEmptyStrings(); for (auto& x : l) fav.add(x);
    auto* o = new DynamicObject(); const var v(o); o->setProperty("banks", banks); o->setProperty("fav", fav); return JSON::toString(v, true);
}
// Server-Thread: liest die Dateien in ein eigenes Setlists-Objekt, das des Fensters bleibt unberuehrt. recall merkt sich die Liste nicht, open taete es.
String Handy::setLists() const
{
    Array<var> all; Setlists q(p); for (auto& name : Setlists::names())
    {
        q.recall(name, -1); if (name.isEmpty() || q.name() != name) continue; Array<var> steps;      // unlesbare Datei: auslassen
        for (int i = 0; i < q.size(); ++i) { const auto& s = q.steps()[(size_t) i]; auto* e = new DynamicObject(); e->setProperty("t", q.label(i)); e->setProperty("id", s.preset); e->setProperty("scene", q.sceneName(s)); e->setProperty("nr", q.songNumber(i)); e->setProperty("part", s.part); e->setProperty("bad", q.trouble(i)); e->setProperty("gone", ! q.info(s.preset).there); steps.add(var(e)); }
        auto* o = new DynamicObject(); o->setProperty("n", name); o->setProperty("s", steps); all.add(var(o));
    }
    auto* o = new DynamicObject(); const var v(o); o->setProperty("sets", all); return JSON::toString(v, true);
}
// Erst an einer Probe pruefen, dann umschalten: ein falscher Befehl darf die laufende Setlist nicht beenden.
void Handy::playSet(const var& v)
{
    const auto name = v["list"].toString(); if (name.isEmpty() || ! Setlists::names().contains(name)) return; Setlists q(p); q.recall(name, -1); if (q.name() != name || q.size() == 0) return; int i = 0;
    if (v["cmd"].toString() == "set_go") { if (! v["n"].isInt()) return; i = v["n"]; if (! isPositiveAndBelow(i, q.size()) || q.steps()[(size_t) i].preset != v["id"].toString() || ! q.info(q.steps()[(size_t) i].preset).there) return; }      // id: die Liste kann sich am Mac inzwischen geaendert haben
    if (p.sets.name() == name || p.sets.open(name)) p.sets.go(i);
}
// Looper-Befehle gehen ohne Umweg an den Audio-Thread, wie beim Stream Deck: hier zaehlt jede Millisekunde.
bool Handy::loopCommand(const var& v)
{
    const auto c = v["cmd"].toString(); using L = gk::Looper; for (const auto& [name, cmd] : { std::pair { "main", L::Main }, { "stop", L::Stop }, { "undo", L::Undo }, { "redo", L::Redo }, { "clear", L::Clear }, { "half", L::Half }, { "reverse", L::Reverse }, { "fade", L::Fade }, { "end", L::End }, { "arm", L::Arm } }) if (c == name) { p.engine.looper.cmd = cmd; return true; } return false;
}
void Handy::act(const var& v)
{
    const auto c = v["cmd"].toString(); if (c == "preset_prev") p.stepPreset(-1); else if (c == "preset_next") p.stepPreset(1); else if (c == "snap") p.setGlobal(GLoopSnap, p.globalNow(GLoopSnap) > 0.5f ? 0.0f : 1.0f); else if (c == "save") p.perform(action::LoopSave); else if (c == "load") p.perform(action::LoopLoad);
    else if (c == "scene") { const int n = v["n"]; if (isPositiveAndBelow(n, GlutkernProcessor::NumScenes) && p.sceneUsed(n)) p.setScene(n); }     // leere Szenen legt man am Mac an
    else if (c == "boost_down" || c == "boost_up") p.boostKey(GlutkernProcessor::KeyPhone, c == "boost_down"); else if (c == "boost") p.perform(action::Boost);
    else if (c == "set_next" || c == "set_prev") { if (p.sets.running()) p.perform(c == "set_next" ? action::SetNext : action::SetPrev); } else if (c == "set_go" || c == "set_start") playSet(v); else if (c == "set_stop") { if (p.sets.running()) p.sets.stop(); }
    else if (c == "preset") { const auto id = v["id"].toString(); const auto f = library::presets().getChildFile(id); if (id.isNotEmpty() && f.isAChildOf(library::presets()) && f.hasFileExtension("glut") && f.existsAsFile()) p.loadPreset(f); }
}
