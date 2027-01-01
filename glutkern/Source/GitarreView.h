// Seite "Gitarren": links die Profile, in der Mitte die Ausstattung, rechts Schalterstellungen und Messwerte. Waehrend der Messung fuehrt sie mit Tabs durch die Uebungen.
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct GuitarPage : juce::Component
{
    explicit GuitarPage(GlutkernProcessor&); ~GuitarPage() override; void open(); void leave(); void tick(); void refresh(); void resized() override { refresh(); } void paint(juce::Graphics&) override; bool keyPressed(const juce::KeyPress&) override; void visibilityChanged() override;
    struct SoundChip : Btn { SoundChip() : Btn("") {} void paintButton(juce::Graphics&, bool, bool) override; juce::String value; bool alert = false; };
    gitarre::Guitar* shown(); void changed(bool store = true); void measure(); void leaveSession(); void erase(); void variantMenu(Btn&);
    Btn* chip(const juce::String& text, juce::Rectangle<int>, bool lit, std::function<void()> click, bool lamp = false); void form(gitarre::Guitar&, juce::Rectangle<int>); void sounds(gitarre::Guitar&, juce::Rectangle<int>);
    void paintSession(juce::Graphics&); void paintTab(juce::Graphics&, juce::Rectangle<float>); void paintBody(juce::Graphics&, juce::Rectangle<float>, const gitarre::Guitar&, int mask, int variant); void paintResult(juce::Graphics&, gitarre::Guitar&); void paintCurves(juce::Graphics&, juce::Rectangle<float>, gitarre::Guitar&); juce::String verdict(gitarre::Guitar&); void menu(juce::Component&, const juce::PopupMenu&, std::function<void(int)>);
    GlutkernProcessor& p; juce::String id, key; int seen = -1; bool stale = true, ended = false; juce::OwnedArray<Btn> chips; struct Label { juce::String text; juce::Rectangle<int> r; int style; }; std::vector<Label> labels; juce::Rectangle<int> result; juce::TextEditor name, note, label;
    Btn close { "Schliessen", Btn::Cross }, go { "Einmessen" }, use { "Diese Gitarre spielen" }, del { U8("Profil löschen") }, add { "Neue Gitarre" }, prev { U8("Zurück") }, again { "Noch einmal" }, skip { U8("Überspringen") }, quit { "Messung abbrechen" }; std::unique_ptr<juce::AlertWindow> dialog;
};
}
