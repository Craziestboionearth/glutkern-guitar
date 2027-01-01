// Seite mit allen frueheren Fassungen des geladenen Presets
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct HistoryPage : juce::Component, private juce::ListBoxModel
{
    explicit HistoryPage(GlutkernProcessor&); ~HistoryPage() override { list.setModel(nullptr); p.stopHearing(); }
    void open(); void refresh(); void tick(); void choose(int row); void take(); int row() const;
    void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override; void visibilityChanged() override { if (! isVisible()) p.stopHearing(); }
    int getNumRows() override { return rows.empty() ? 0 : (int) rows.size() + 1; } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int r, const juce::MouseEvent&) override { choose(r); }
    juce::String getNameForRow(int r) override { return r == 0 ? T("Jetziger Stand") : juce::isPositiveAndBelow(r - 1, (int) rows.size()) ? rows[(size_t) r - 1].date + ", " + rows[(size_t) r - 1].what : juce::String(); }
    struct Row { juce::File file; juce::String date, what; }; GlutkernProcessor& p; std::vector<Row> rows; juce::File preset; juce::ListBox list; Btn back { U8("Diese Fassung zurückholen") }, close { "Schliessen", Btn::Cross }; juce::String note; int seen = -1;
};
}
