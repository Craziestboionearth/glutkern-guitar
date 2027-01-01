// Freies Feld neben den Reglern der Talkbox: sagt, was die gewaehlte Steuerung tut, und zeigt bei „Kamera“ dein Bild mit erkanntem Mund
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct MouthView : juce::Component
{
    explicit MouthView(GlutkernProcessor&); void show(int slot); void tick(); void resized() override; void paint(juce::Graphics&) override;
    static bool uses(int mode, int knob);      // wirkt dieser Regler bei dieser Steuerung?
    juce::String line(bool& bad) const; int mode() const;
    GlutkernProcessor& p; int slot = -1, seen = -1, last = -2; juce::String said; Btn learn { "Anlernen" }, more { juce::CharPointer_UTF8("…") }; juce::Rectangle<int> area;
private:
    void menu();
};
} // namespace ui
