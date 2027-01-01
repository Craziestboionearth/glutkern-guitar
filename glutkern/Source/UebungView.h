#pragma once
#include "PluginEditor.h"
#include "CoachView.h"

namespace ui
{
// Links das Metronom oder die Drums (Reiter), rechts der Backing-Track. Oeffnet mit "Ueben" in der Kopfzeile an der Stelle der Bausteinregler.
struct PracticeView : juce::Component, juce::FileDragAndDropTarget, juce::SettableTooltipClient
{
    explicit PracticeView(GlutkernProcessor&); void paint(juce::Graphics&) override; void resized() override; void tick();
    void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; juce::String getTooltip() override;
    bool isInterestedInFileDrag(const juce::StringArray&) override; void filesDropped(const juce::StringArray&, int, int) override; void fileDragEnter(const juce::StringArray&, int, int) override { over = true; repaint(wave); } void fileDragExit(const juce::StringArray&) override { over = false; repaint(wave); }
    void choose(); void recentMenu(); void mark(bool end); void wholeLoop(); void setTab(bool drums); void paintGrid(juce::Graphics&); void loopMenu(); void placeStrip();
    // Wechsel von Szene und Solo-Boost: Marken unten in der Wellenform, gespeichert im geladenen Song
    const std::vector<gk::Cue>& cues() const { return grab == 5 ? marks : p.songs.song().cues; } int cueAt(juce::Point<float>) const; bool cueLane(bool boost) const; juce::Rectangle<float> laneOf(bool boost) const, tagOf(int) const; void paintCues(juce::Graphics&); void cueMenu(double at, int index, juce::Component* target); void cueTime(int index);
    void putCue(double at, int what, int index); void dropCue(int index); juce::String tagText(int) const;
    juce::Rectangle<float> beatCell(int) const; float xOf(double seconds) const; double timeAt(float x) const; int handleAt(juce::Point<float>) const; juce::String clockText() const;

    GlutkernProcessor& p; Practice& u; Btn start { "Start" }, train { "Tempo steigern" }, load { "Datei laden" }, last { "Zuletzt" }, play { "Abspielen" }, again { "Von vorn" }, setA { "A" }, setB { "B" }, loop { "Schleife" }, beat { "Start" }, neck { "Griffbrett" }, cue { "Wechsel" }, fillIn { "Fill" }, bars { "" }; Stepper bpm; TimingStrip timing;
    juce::OwnedArray<Dial> dials; juce::Rectangle<int> strip, lamps, wave, clock, grid, tabs[2]; bool drumTab = false; int gridStep = -2, gridKey = -1; int grab = 0, seenHits = 0; float flash = 0; bool over = false; juce::String key, shownClock, now; int headX = -1; std::unique_ptr<juce::FileChooser> chooser; std::unique_ptr<juce::AlertWindow> dialog;
    std::vector<gk::Cue> marks; int pick = -1; double pickAt = 0; float pickX = 0; bool moved = false; juce::uint32 songSeen = 0; std::function<void()> openSongs;      // marks, pick: nur waehrend eine Marke gezogen wird
};
} // namespace ui
