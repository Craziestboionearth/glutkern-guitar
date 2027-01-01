// Seite der automatischen Sicherung: Ordner und Takt links, rechts die vorhandenen Staende und was ein Zurueckholen aendern wuerde
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct BackupPage : juce::Component, private juce::ListBoxModel
{
    explicit BackupPage(GlutkernProcessor&); ~BackupPage() override { list.setModel(nullptr); }
    void open(); void tick(); void choose(int row); void chooseFolder(); void askAll(); int mask() const;
    void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override;
    int getNumRows() override { return (int) state.list.size(); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int r, const juce::MouseEvent&) override { choose(r); } juce::String getNameForRow(int r) override { return juce::isPositiveAndBelow(r, getNumRows()) ? when(state.list[(size_t) r].time) : juce::String(); }
    static juce::String when(juce::Time);
    GlutkernProcessor& p; Backups::State state; juce::File chosen; juce::ListBox list; bool disk = false; juce::String key;
    Btn close { "Schliessen", Btn::Cross }, folder { U8("Ordner wählen …") }, show { "Im Finder zeigen" }, often[4] { Btn(U8("Stündlich")), Btn(U8("Täglich")), Btn(U8("Wöchentlich")), Btn("Nur von Hand") }, models { "Modelle und Boxen mitsichern" }, now { "Jetzt sichern" };
    Btn part[backup::NumParts] { Btn("Presets"), Btn("Setlists und Songs"), Btn("Gitarren-Profile"), Btn("MIDI-Belegung"), Btn("Einstellungen") }, missing { U8("Fehlendes zurückholen") }, all { U8("Alles zurückholen …") }; std::unique_ptr<juce::FileChooser> chooser;
};
}
