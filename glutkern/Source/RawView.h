// Oberflaeche der Raw-Aufnahme: Leiste unter den Szenen und die Liste aller Takes
#pragma once
#include "PluginEditor.h"

namespace ui
{
juce::String clockText(double seconds);
struct RecBtn : Btn { RecBtn() : Btn("Aufnahme") {} void paintButton(juce::Graphics&, bool, bool) override; double seconds = -1; };   // seconds < 0: bereit
struct RawBar : juce::Component
{
    explicit RawBar(GlutkernProcessor&); void paint(juce::Graphics&) override; void resized() override; void tick(); void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; bool active() const;
    GlutkernProcessor& p; RecBtn rec; Btn play { "Abspielen" }, loop { "Loop" }, exp { "Exportieren" }, list { "Takes" }, finder { "Im Finder zeigen" }, past { U8("Rückblick") }; juce::Rectangle<int> track; juce::String key; std::function<void()> openList, openPast;
};
struct RawPage : juce::Component, private juce::ListBoxModel
{
    explicit RawPage(GlutkernProcessor&); ~RawPage() override { list.setModel(nullptr); } void open(); void refresh(); void tick(); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override;
    int getNumRows() override { return (int) takes.size(); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int, const juce::MouseEvent&) override; void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override; juce::String getNameForRow(int r) override { return juce::isPositiveAndBelow(r, (int) takes.size()) ? takes[(size_t) r].name : juce::String(); }
    void act(int); void rename(); void trash(); void folderMenu(); void tell(raw::Studio::Outcome); int row() const;
    enum { Play = 1, Sound, Export, Rename, Reveal, Trash, Cut }; GlutkernProcessor& p; std::vector<raw::Take> takes; juce::ListBox list; Btn play { "Abspielen" }, sound { "Originalsound laden" }, exp { "Exportieren" }, ren { "Umbenennen" }, cut { "Zuschneiden" }, finder { "Im Finder zeigen" }, del { "In den Papierkorb" }, folder { "Ordner" }, close { "Schliessen", Btn::Cross };
    std::function<bool(const juce::File&)> openCut; int seen = -1; juce::String key; std::unique_ptr<juce::AlertWindow> dialog; std::unique_ptr<juce::FileChooser> chooser;
};
}
