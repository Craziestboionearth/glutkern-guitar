#pragma once
#include "PluginEditor.h"

namespace ui
{
// Bedienung des Tone-Match im Regelfeld: oben die Aufnahme mit der gewaehlten Stelle, darunter die drei Kurven, unten Messen und Regler.
struct ToneView : juce::Component, juce::FileDragAndDropTarget, juce::SettableTooltipClient
{
    explicit ToneView(GlutkernProcessor&); void show(int slot); void tick(); void paint(juce::Graphics&) override; void resized() override;
    void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; juce::String getTooltip() override;
    bool isInterestedInFileDrag(const juce::StringArray&) override; void filesDropped(const juce::StringArray&, int, int) override; void fileDragEnter(const juce::StringArray&, int, int) override { over = true; repaint(); } void fileDragExit(const juce::StringArray&) override { over = false; repaint(); }
    void choose(); void channelMenu(); juce::String hint(bool& bad) const; float xOf(double) const; double timeAt(float) const; int handleAt(juce::Point<float>) const;
    GlutkernProcessor& p; ToneMatch& m; int slot = -1; Btn load { "Aufnahme laden" }, chan { "Alles" }, hear { "Vorhören" }, own { "Eigenen Klang messen" }, go { "Angleichen" }; juce::OwnedArray<Dial> dials; juce::Rectangle<int> name, wave, graph, line; int grab = 0; double start = 0; bool over = false; juce::uint32 key = 0; int headX = -1; std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace ui
