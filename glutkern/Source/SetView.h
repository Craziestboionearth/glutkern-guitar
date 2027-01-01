#pragma once
#include "PluginEditor.h"

namespace ui
{
struct SetPage;
struct SetRows : juce::Component      // die Schritte der offenen Setlist
{
    explicit SetRows(SetPage& pg) : page(pg) {} void paint(juce::Graphics&) override; void layout(int width); juce::Rectangle<int> row(int i) const { return { 0, i * RowH, getWidth(), RowH }; } int at(juce::Point<int>) const; int gapAt(int y) const;
    enum Part { Body, Scene, Tempo, More }; Part partAt(juce::Point<int>) const; juce::Rectangle<float> cell(int i, Part) const;
    void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    SetPage& page; int hover = -1, held = -1, drop = -1; bool moved = false; static constexpr int RowH = 46;
};

// Liegt wie der Preset-Browser ueber der Kette. Links die Listen, rechts die Schritte.
struct SetPage : juce::Component, private juce::ListBoxModel
{
    explicit SetPage(GlutkernProcessor&); ~SetPage() override; void open(); void refresh(); void tick(); void resized() override; void paint(juce::Graphics&) override; bool keyPressed(const juce::KeyPress&) override;
    int getNumRows() override { return lists.size(); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int, const juce::MouseEvent&) override;
    void stepMenu(int); void sceneMenu(int); void tempo(int); void titleOf(int); void listMenu(); void presetMenu(); void songMenu(); void ask(const juce::String& head, const juce::String& text, const juce::String& button, std::function<void(juce::String)>); void append();
    GlutkernProcessor& p; Setlists& s; juce::StringArray lists; juce::ListBox names; SetRows rows; juce::Viewport view; Btn presets { "Presets" }, tab { "Setlist" }, songs { "Songs" }, song { U8("Song anfügen") }, close { "Schliessen", Btn::Cross }, check { "Auftritts-Check" }, fresh { "Neue Setlist" }, sound { U8("Aktuellen Sound anfügen") }, preset { U8("Preset anfügen") }, run { "Von vorn starten" }, pedal { "Preset-Schalter folgen der Setlist" };
    juce::String note; juce::uint32 seen = 0; juce::File sounding; std::unique_ptr<juce::AlertWindow> dialog; std::function<void()> openPresets, openSongs, openCheck;
};
} // namespace ui
