#pragma once
#include "nam.h"
#include "../Source/T3kView.h"
// TONE3000 im Glutkern-Fenster: Auswahl, Abbruch, falsche Antwort, Netzfehler, Schliessen mittendrin. Alles gegen den nachgebauten Dienst.
bool fensterbild(const char* ziel);
namespace webtest
{
using namespace namtest;
static bool spin(const std::function<bool()>& f, int ms = 12000) { const auto end = Time::getMillisecondCounter() + (uint32) ms; while (Time::getMillisecondCounter() < end) { if (f()) return true; MessageManager::getInstance()->runDispatchLoopUntil(15); } return f(); }
struct Stage      // Fenster mit dem echten Editor
{
    std::unique_ptr<GlutkernProcessor> p; std::unique_ptr<AudioProcessorEditor> e; int s = 0; auto& view() { return dynamic_cast<GlutkernEditor*>(e.get())->view(); }
    Stage(const String& origin, const File& model, bool real = false) { p = std::make_unique<GlutkernProcessor>(); p->toneService = std::make_unique<t3k::Service>(library::models().getChildFile("TONE3000"), std::make_unique<Memory>(), origin); p->toneService->opener = [](const String&) {}; p->prepareToPlay(48000, 128); p->newPreset(); s = p->addBlock(TNam, Pre, 0, model); p->setTonesKey("t3k_pub_test"); edit(); ignoreUnused(real); }
    void edit() { e.reset(p->createEditor()); e->setTopLeftPosition(40, 60); e->addToDesktop(ComponentPeer::windowIsTemporary | ComponentPeer::windowIgnoresKeyPresses); e->setVisible(true); view().inspector.list.openTones(s); spin([&] { return p->tones().state().ready; }); step(); }
    ui::T3kView& t() { return *view().t3k; } void step() { MessageManager::getInstance()->runDispatchLoopUntil(80); } t3k::State st() { return p->tones().state(); }
    ~Stage() { e.reset(); }
};
static void lauf(const File& model)
{
    lang::set(0); Memory::text = {}; Fake f(model); std::atomic<int> asked { 0 }; String how = "waehlen", query; CriticalSection cs; auto old = f.s->handle;
    f.s->handle = [&](const Ask& a) -> Answer
    {
        if (a.path == "/callback") return { "{}", 500 }; if (a.path != "/api/v1/oauth/authorize") return old(a); const ScopedLock l(cs); query = a.query; f.challenge = a.field("code_challenge"); ++asked; const auto st = a.field("state"), back = a.field("redirect_uri"); String go;
        if (how == "waehlen") go = back + "?code=gut&state=" + st + "&tone_id=555"; if (how == "abbruch") go = back + "?canceled=true&state=" + st; if (how == "abbruch-angemeldet") go = back + "?code=gut&canceled=true&state=" + st; if (how == "falsch") go = back + "?code=gut&state=fremd&tone_id=555"; if (how == "abgelehnt") go = back + "?error=access_denied&state=" + st; if (how == "schlechter-code") go = back + "?code=alt&state=" + st + "&tone_id=555"; if (how == "schema") go = "gibtsnicht:hallo";
        return { "<!doctype html><title>Test</title><body style='background:#123;color:#fff;font:40px sans-serif'>Nachgebaute Seite<script>" + (go.isEmpty() ? String() : "setTimeout(function(){location.href=" + JSON::toString(var(go)) + "},150)") + (how == "fenster" ? String("setTimeout(function(){var a=document.createElement('a');a.href='https://www.tone3000.com/terms';a.target='_blank';document.body.appendChild(a);a.click()},150)") : String()) + "</script></body>", 200, "Content-Type: text/html; charset=utf-8\r\n" };
    };
    const auto set = [&](const String& h) { const ScopedLock l(cs); how = h; asked = 0; }; const auto shown = [&] { const ScopedLock l(cs); return query; };
    Stage g(f.s->origin(), model); check(! g.t().page && ! g.st().signedIn, "Vor dem Oeffnen gibt es keine Ansicht"); std::vector<String> out; const auto start = [&](const String& h) { set(h); g.t().enter(); if (g.t().page) g.t().page->outside = [&](const String& u) { out.push_back(u); }; };
    start("waehlen"); check(g.t().page != nullptr && g.t().page->isShowing() && g.st().inside && g.t().outside.isVisible() && g.t().site.isVisible(), "Ansicht liegt im Fenster, Ausweichknopf und Powered by TONE3000 sichtbar"); check(spin([&] { return g.st().signedIn && g.st().models.size() == 3; }), "Ausgewaehlt: angemeldet, Ton und Modelle da", g.st().note); check(shown().contains("redirect_uri=http://127.0.0.1/callback&") && ! shown().contains("%25") && shown().contains("menubar=true") && shown().contains("preview=true") && shown().contains("architecture=2"), "Adresse kommt nicht doppelt kodiert an", shown().replace(f.challenge, "...")); g.step(); check(! g.t().page && ! g.st().inside && ! g.st().joining, "Danach ist die Ansicht weg"); check(f.s->count("/callback") == 0, "Der Ruecksprung wird abgefangen, nicht geladen");
    const auto kept = Memory::text; check(kept.contains("zugang-1"), "Anmeldung gesichert"); const auto tokens = [&] { return f.s->count("/api/v1/oauth/token"); }; int n = tokens();
    for (const String& h : { String("abbruch"), String("falsch"), String("abgelehnt") }) { start(h); check(spin([&] { return ! g.st().inside; }) && spin([&] { return ! g.t().page; }) && g.st().signedIn && Memory::text == kept && tokens() == n && g.st().error == (h != "abbruch"), "Bisherige Anmeldung bleibt: " + h, g.st().note); }
    start("schlechter-code"); check(spin([&] { return ! g.st().inside && ! g.st().joining; }) && g.st().error && g.st().signedIn && Memory::text == kept, "Code abgelehnt: Meldung, bisherige Anmeldung bleibt", g.st().note); start("abbruch-angemeldet"); n = tokens(); check(spin([&] { return ! g.st().inside && ! g.st().joining; }) && ! g.st().error && g.st().signedIn && tokens() >= n, "Schliessen auf der Seite nach der Anmeldung", g.st().note);
    start("schema"); spin([&] { return asked > 0; }); spin([] { return false; }, 600); check(g.t().page && g.st().inside && ! g.st().error, "Fremde Adressarten werden nicht geoeffnet, die Seite bleibt"); g.t().leave(); start("fenster"); check(spin([&] { return ! out.empty(); }) && out[0] == "https://www.tone3000.com/terms" && g.t().page, "Links in neue Fenster gehen an den normalen Browser");
    {   // Groesse, Verdecken, andere Seiten
        const auto r = g.t().page->getScreenBounds(); g.e->setSize(g.e->getWidth() * 3 / 4, g.e->getHeight() * 3 / 4); g.step(); const auto r2 = g.t().page->getScreenBounds(); check(std::abs(r2.getWidth() - r.getWidth() * 3 / 4) < 4 && g.t().page->isShowing(), "Ansicht folgt der Fenstergroesse", r.toString() + " / " + r2.toString()); Component lid; g.e->addAndMakeVisible(lid); lid.setBounds(g.e->getLocalBounds()); g.step(); check(! g.t().page->isVisible(), "Liegt etwas davor, versteckt sie sich"); g.e->removeChildComponent(&lid); g.step(); check(g.t().page->isVisible() && g.st().inside, "und kommt wieder"); g.view().header.openMidi(); g.step(); check(! g.t().page && ! g.st().inside, "Eine andere Seite beendet die Auswahl"); g.view().midi.setVisible(false); g.view().inspector.list.openTones(g.s);
    }
    {   String u; g.p->tones().opener = [&](const String& x) { const ScopedLock l(cs); u = x; }; start("bleiben"); spin([&] { return asked > 0; }); g.t().outside.onClick(); check(spin([&] { const ScopedLock l(cs); return u.isNotEmpty(); }) && ! g.t().page && g.st().waiting && part(u, "redirect_uri").startsWith("http://127.0.0.1:") && ! u.contains("menubar"), "Im Browser oeffnen nimmt den bisherigen Weg"); g.p->tones().cancelBrowse(); }
    start("bleiben"); spin([&] { return asked > 0; }); g.e.reset(); check(! g.st().inside && g.st().signedIn, "Editor mitten in der Auswahl geschlossen"); g.edit(); check(g.st().signedIn && ! g.t().page, "und wieder geoeffnet"); set("waehlen"); g.t().enter(); spin([&] { return asked > 0; }); g.e.reset(); spin([] { return false; }, 500); check(g.st().signedIn && Memory::text.contains("zugang"), "Geschlossen kurz vor dem Ruecksprung: Anmeldung bleibt");
    { Memory::text = {}; Stage d("http://127.0.0.1:9", model); d.t().enter(); check(spin([&] { return d.st().error; }) && spin([&] { return ! d.t().page; }) && d.st().note == T("TONE3000 ist nicht erreichbar"), "Ohne Netz: Meldung und zurueck", d.st().note); }
}
// Oeffentliche Startseite ohne Anmeldung und ohne Schluessel: nur um zu sehen, ob sie in der Ansicht erscheint
static void bild(const File& model, const File& dir)
{
    dir.createDirectory(); lang::set(0); Memory::text = {}; Stage g("https://www.tone3000.com", model); g.p->tones().browseInside(); g.t().page = std::make_unique<ui::T3kWeb>(g.p->tones()); g.t().addAndMakeVisible(*g.t().page); g.t().seen = 0; g.t().tick(); g.t().page->start("https://www.tone3000.com/"); spin([&] { return g.t().page && g.t().page->loaded; }, 25000); spin([] { return false; }, 6000); std::cout << (g.t().page ? "Ansicht steht" : "Ansicht weg") << ", Meldung: " << g.st().note << "\n"; const auto f = dir.getChildFile("tone3000-im-fenster.png"); std::cout << "Bild " << int(fensterbild(f.getFullPathName().toRawUTF8())) << "\n"; if (g.t().page) g.t().page->evaluateJavascript("location.href + ' | ' + document.title + ' | ' + document.body.innerText.slice(0,500)", [](WebBrowserComponent::EvaluationResult r) { if (auto* v = r.getResult()) std::cout << v->toString() << "\n"; }); spin([] { return false; }, 800);
}
}
