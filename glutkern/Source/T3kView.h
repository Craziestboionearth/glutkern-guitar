#pragma once
#include "PluginEditor.h"
#include "T3kWeb.h"

namespace ui
{
// TONE3000 im Programm: links die Listen, rechts der gewaehlte Ton mit seinen Modellen. Vor der ersten Anmeldung steht hier, was dafuer noetig ist.
struct T3kView : juce::Component
{
    explicit T3kView(GlutkernProcessor&); ~T3kView() override { leave(); } void visibilityChanged() override { if (! isVisible()) leave(); } void enter(); void leave(); void open(int slot); void tick(); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override; void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override;
    void load(bool second); void saveKey(); bool welcome() const { return ! now.signedIn; } juce::Rectangle<float> creatorLine() const;
    struct Rows : juce::ListBoxModel { std::function<int()> count; std::function<void(int, juce::Graphics&, int, int)> draw; std::function<void(int)> click; std::function<void()> end; int getNumRows() override { return count(); } void paintListBoxItem(int i, juce::Graphics& g, int w, int h, bool) override { if (i < count()) draw(i, g, w, h); } void listBoxItemClicked(int i, const juce::MouseEvent&) override { if (i < count()) click(i); } void listWasScrolled() override { if (end) end(); } };
    GlutkernProcessor& p; t3k::State now; juce::uint32 seen = 0; int slot = -1, chosen = 0; juce::int64 typed = 0; Rows toneRows, modelRows; juce::ListBox tones, models; juce::TextEditor search, key;
    Btn tabs[t3k::NumLists] { Btn("Favoriten"), Btn("Geladen"), Btn("Von mir"), Btn("Beliebt"), Btn("Neu") }, browse { "TONE3000 durchsuchen" }, older { U8("Ältere Modelle (A1)") }, close { "Schliessen", Btn::Cross }, out { "Abmelden" }, loadA { "Als A laden" }, loadB { "Als B laden" }, site { "Powered by TONE3000" }, store { "Sichern" }, keys { U8("Schlüssel erstellen") }, other { U8("Schlüssel ändern") }, outside { U8("Im Browser öffnen") }; std::unique_ptr<T3kWeb> page;      // page: die Seite von TONE3000, nur waehrend der Auswahl
    bool editing = false; float turn = 0;
};
} // namespace ui
