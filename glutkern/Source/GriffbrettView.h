// Griffbrett-Anzeige: liegt an der Stelle der Kette, darunter bleiben Metronom, Drums und Backing-Track bedienbar.
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct NeckView : juce::Component, juce::SettableTooltipClient
{
    explicit NeckView(GlutkernProcessor&); void paint(juce::Graphics&) override; void resized() override; void tick(); void refresh(); void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; juce::String getTooltip() override;
    juce::PopupMenu rootMenu() const, kindMenu() const, tuningMenu() const; void choose(Btn&, juce::PopupMenu, std::function<void(int)>); void setRoot(int); void setKind(int); void setMode(bool chord); void setTuning(int); void pickChip(int);
    float xOf(int fret) const; juce::Point<float> spot(int string, int fret) const; std::pair<int, int> at(juce::Point<float>) const; void hear(int note);     // spot: Mitte des Felds, Bund 0 liegt vor dem Sattel. hear: gespielter Ton ohne Transponieren, -1 Stille
    struct Mark { juce::String text; int role = 0; };      // role: 1 Ton, 2 Akkordton, 3 Grundton
    GlutkernProcessor& p; griffbrett::State& s; std::vector<int> tuning; int frets = 22, shift = 0, heard = -1, wait = 0, last = -1, beat = 0; Mark marks[12]; griffbrett::Shape shape; griffbrett::Place place { 0, 99 }; bool ghost = false; juce::String info, where, key; juce::String tuneKey() const { return s.tuned() ? juce::String(p.tune().mode * 100 + p.tune().limit) : juce::String(); }
    Btn scale { "Tonleiter" }, chord { "Akkord" }, root { "" }, kind { "" }, prev { U8("Zurück"), Btn::Left }, next { "Weiter", Btn::Right }, listen { U8("Mithören") }, names { "" }, tune { "" }, close { "Schliessen", Btn::Cross }; juce::OwnedArray<Btn> chips; juce::Rectangle<int> spotText, infoText; juce::Rectangle<float> board;
};
} // namespace ui
