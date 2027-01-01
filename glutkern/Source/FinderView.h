// Seite "Sound-Finder": Anfang (wovon ausgehen, was darf sich aendern), Vergleich (zwei grosse Karten) und Ergebnis
#pragma once
#include "PluginEditor.h"

namespace ui
{
// Grosse Karte zum Anhoeren oder Auswaehlen
struct FinderCard : juce::Button
{
    explicit FinderCard(const juce::String& n) : juce::Button(n) { setWantsKeyboardFocus(false); setMouseClickGrabsKeyboardFocus(false); }
    void paintButton(juce::Graphics&, bool over, bool down) override; void show(const juce::String& big, const juce::String& small, bool on, bool letter); juce::String big, small; bool lit = false, letter = false;
};
struct FinderPage : juce::Component
{
    explicit FinderPage(GlutkernProcessor&); ~FinderPage() override; void open(); void tick(); void begin(); void sync(); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override; void visibilityChanged() override; juce::String line() const;
    GlutkernProcessor& p; SoundFinder& f; FinderCard here { "" }, zero { "" }, a { "A" }, b { "B" }; Btn may[4] { Btn("Amp und Box"), Btn("Zerre"), Btn("Klangfarbe"), Btn("Hall und Echo") }, go { "Suche starten" }, betterA { "A ist besser" }, betterB { "B ist besser" }, same { "Kein Unterschied" }, back { U8("Zurück"), Btn::Undo }, end { "Ergebnis ansehen" };
    Btn save { "Als neues Preset sichern" }, take { U8("In diesen Sound übernehmen") }, more { "Weiter verfeinern" }, fresh { "Neue Suche" }, close { "Schliessen", Btn::Cross }; bool scratch = false; int free = SoundFinder::FreeAll, can[2] {}; juce::StringArray found; juce::String key, last; juce::File file; juce::Rectangle<int> steps, note, list; std::function<void()> saveAs;
};
} // namespace ui
