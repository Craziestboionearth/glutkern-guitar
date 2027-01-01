// Seite der Video-Aufnahme: Vorschau, Kamera, Aufnahme und Pegel. Die Kamera ist nur an, solange die Seite offen ist.
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct VideoPage : juce::Component
{
    explicit VideoPage(GlutkernProcessor&); ~VideoPage() override { shut(); } void open() { setVisible(true); toFront(true); grabKeyboardFocus(); } void shut(); void tick(); void cameraMenu(); juce::PopupMenu cameraItems(std::vector<kamera::Geraet>&); std::pair<juce::String, bool> note() const;
    void paint(juce::Graphics&) override; void resized() override; void visibilityChanged() override; bool keyPressed(const juce::KeyPress&) override;
    GlutkernProcessor& p; Btn close { "Schliessen", Btn::Cross }, rec { "Aufnahme" }, camera { "" }, allow { U8("Systemeinstellungen öffnen") }, finder { "Im Finder zeigen" }, less { U8("−") }, more { "+" };
    juce::Rectangle<int> picture, side, clockArea, meters, noteArea, savedArea, offsetArea; int shown = -1, count = 0; float level[2] {}; juce::String key; bool awake = false, liveWas = false;
};
}
