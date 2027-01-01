#pragma once
#include "PluginEditor.h"

namespace ui
{
// Liegt wie Presets und Setlist ueber der Kette. Links alle Songs, ein Klick laedt alles. Rechts der geladene Song.
struct SongPage : juce::Component, juce::FileDragAndDropTarget, private juce::ListBoxModel
{
    explicit SongPage(GlutkernProcessor&); ~SongPage() override; void open(); void refresh(); void tick(); void resized() override; void paint(juce::Graphics&) override; bool keyPressed(const juce::KeyPress&) override; void visibilityChanged() override { if (! isVisible()) keepNotes(); }
    int getNumRows() override { return list.size(); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int, const juce::MouseEvent&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override; void filesDropped(const juce::StringArray&, int, int) override;
    void ask(const juce::String& head, const juce::String& was, const juce::String& button, std::function<void(juce::String)>); void create(); void songMenu(); void sceneMenu(); void trackMenu(); void setMenu(); void keepNotes(); juce::String clock() const;
    enum { RowSound, RowTempo, RowTrack, RowDrums, RowCues, NumRows }; juce::Rectangle<float> line(int) const;

    GlutkernProcessor& p; Songs& s; juce::StringArray list; juce::ListBox names; juce::TextEditor notes; juce::String notesFor, written, shownClock; int wait = 0, count = 0; bool changed = false;
    Btn presets { "Presets" }, sets { "Setlist" }, tab { "Songs" }, close { "Schliessen", Btn::Cross }, fresh { "Neuer Song" }, keep { U8("Änderungen übernehmen") }, attach { U8("An die Setlist anfügen") }, play { "Start" }, more { U8("…") }, scene { "Szene" }, tempo { "BPM" }, track { "Backing-Track" }, drums { "Mit Drums" }, tune { "Einstellen" }, tuneTrack { "Einstellen" }, autoplay { "Beim Laden gleich starten" }, autoCue { "Automatisch" }, tuneCues { "Einstellen" };
    juce::String note; juce::uint32 seen = 0; std::unique_ptr<juce::AlertWindow> dialog; std::unique_ptr<juce::FileChooser> chooser; std::function<void()> openPresets, openSets; std::function<void(bool drums)> openPractice; juce::Rectangle<int> card, head;
};
} // namespace ui
