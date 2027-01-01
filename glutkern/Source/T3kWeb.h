#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "Tone3000.h"

namespace ui
{
// Die Seite von TONE3000 als Flaeche im Glutkern-Fenster. Entsteht beim Oeffnen, faengt den Ruecksprung ab und wird danach geloescht, aber nie aus ihren eigenen Rueckrufen heraus.
// Sie ist eine Ansicht des Systems und liegt ueber allem, was JUCE zeichnet. makeRoom versteckt sie deshalb, sobald etwas anderes davor liegt.
struct T3kWeb : juce::WebBrowserComponent
{
    explicit T3kWeb(t3k::Service&); static Options setup(); static bool possible() { return areOptionsSupported(setup()); }      // false: Windows ohne WebView2
    void start(const juce::String& address); void makeRoom();
    bool pageAboutToLoad(const juce::String&) override; void pageFinishedLoading(const juce::String&) override; bool pageLoadHadNetworkError(const juce::String&) override; void newWindowAttemptingToLoad(const juce::String&) override;
    std::function<void(const juce::String&)> outside;                    // Links in neue Fenster: normaler Browser; Tests setzen etwas eigenes ein
    t3k::Service& service; bool loaded = false, refused = false;
};
} // namespace ui
