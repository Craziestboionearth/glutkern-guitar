// Ansicht des Riff-Rueckblicks: Verlauf der letzten Minuten, einzelne Stellen anhoeren und als Raw-Take sichern. Schneidet auch vorhandene Takes zu.
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct PastPage : juce::Component, private juce::ListBoxModel
{
    explicit PastPage(GlutkernProcessor&); ~PastPage() override { list.setModel(nullptr); } void open(); bool open(const juce::File& take); void tick(); void paint(juce::Graphics&) override; void resized() override; void visibilityChanged() override; bool keyPressed(const juce::KeyPress&) override;
    void mouseMove(const juce::MouseEvent&) override; void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    int getNumRows() override { return clip ? (int) clip->phrases.size() : 0; } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int, const juce::MouseEvent&) override; void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override; juce::String getNameForRow(int) override;
    void show(std::shared_ptr<const raw::Clip>); void pick(int row, bool play); void select(juce::int64 a, juce::int64 b); void play(double atSeconds = 0); void save(); void lengthMenu(); int phraseOf(int row) const { return (clip ? (int) clip->phrases.size() : 0) - 1 - row; }      // neueste Stelle oben
    juce::int64 sampleAt(float x) const; float xAt(juce::int64 i) const; void wave(juce::Graphics&, juce::Rectangle<float>, juce::int64 a, juce::int64 b, juce::Colour) const; void view(double a, double b); bool playing() const { return p.studio.clipPlaying() && heard == clip; }
    GlutkernProcessor& p; std::shared_ptr<const raw::Clip> clip, heard; juce::int64 selA = 0, selB = 0, playA = 0; double viewA = 0, viewB = 1; enum { None, New, EdgeA, EdgeB } drag = None; juce::int64 anchor = 0; juce::Rectangle<int> area; juce::ListBox list; juce::String key;
    Btn playB { "Abspielen" }, loop { "Loop" }, keep { "Als Take sichern" }, all { "Alles sichern" }, fresh { "Aktualisieren" }, length { "" }, close { "Schliessen", Btn::Cross };
};
}
