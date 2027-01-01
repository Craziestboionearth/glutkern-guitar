#include "T3kView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static bool web(const String& u) { return u.startsWithIgnoreCase("https://") || u.startsWithIgnoreCase("http://"); }

T3kWeb::T3kWeb(t3k::Service& s) : WebBrowserComponent(Options {}.withKeepPageLoadedWhenBrowserIsHidden()), service(s) { outside = [](const String& u) { URL::createWithoutParsing(u).launchInDefaultBrowser(); }; }
void T3kWeb::start(const String& address)
{
   #if JUCE_MAC
    goToURL(URL::removeEscapeChars(address));      // JUCE kodiert auf dem Mac selbst, sonst kaeme die Adresse doppelt kodiert an. Die Werte enthalten nie & = + oder %
   #else
    goToURL(address);
   #endif
}
bool T3kWeb::pageAboutToLoad(const String& u)
{
    if (service.returned(u) || ! (web(u) || u.startsWith("about:") || u.startsWith("blob:") || u.startsWith("data:"))) { refused = true; return false; } refused = false; return true;
}
void T3kWeb::pageFinishedLoading(const String&) { loaded = true; }
bool T3kWeb::pageLoadHadNetworkError(const String&)      // ein abgelehnter Aufruf meldet sich hier auch, das ist kein Fehler
{
    if (std::exchange(refused, false)) return false; if (! loaded) service.cancelBrowse(); service.say(loaded ? T("Diese Seite ließ sich nicht laden.") : T("TONE3000 ist nicht erreichbar"), true); return false;
}
void T3kWeb::newWindowAttemptingToLoad(const String& u) { if (web(u) && ! service.returned(u)) outside(u); }
void T3kWeb::makeRoom()
{
    auto* parent = getParentComponent(); auto* top = getTopLevelComponent(); if (! parent || ! top) return; bool free = true; const auto r = getBounds().reduced(4);
    for (const auto pt : { r.getCentre(), r.getTopLeft(), r.getTopRight(), r.getBottomLeft(), r.getBottomRight() }) if (auto* c = top->getComponentAt(top->getLocalPoint(parent, pt)); c && c != parent && ! parent->isParentOf(c)) free = false;
    if (isVisible() != free) setVisible(free);
}
} // namespace ui
