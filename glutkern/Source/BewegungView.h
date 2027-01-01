// Seite "Bewegte Regler": jede Zeile ist eine Bewegung. Liegt wie die anderen Seiten ueber der Kette.
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct MovePage;
struct MoveRow : juce::Component, private juce::AudioProcessorParameter::Listener
{
    MoveRow(MovePage&, int index); ~MoveRow() override; void paint(juce::Graphics&) override; void resized() override; void tick(); void pull(); void push(); void targets(juce::Component&); void sceneMenu(); juce::String text(float way) const;
    void parameterValueChanged(int, float) override { if (! pulling) push(); } void parameterGestureChanged(int, bool start) override { if (start) p.touched(); }
    // Freie Parameter ohne Prozessor: so bedienen sich die Felder wie jeder andere Regler
    MovePage& page; GlutkernProcessor& p; const int index; gk::Move seen; bool pulling = false, hot = false; juce::uint32 key = 0; juce::OwnedArray<juce::RangedAudioParameter> pars; enum { Source, Shape, Beat, Rate, WayLfo, WayPlay, Sens, Lag, Depth, NumPars }; juce::OwnedArray<Dial> dials;
    Btn power { "An" }, target { "" }, scenes { "" }, del { "Entfernen", Btn::Cross }; juce::Rectangle<float> gauge;
};
struct MovePage : juce::Component
{
    explicit MovePage(GlutkernProcessor&); void open(int index); void show(int index); void tick(); void rebuild(); void add(); void resized() override; void paint(juce::Graphics&) override; bool keyPressed(const juce::KeyPress&) override;
    static juce::PopupMenu knobs(GlutkernProcessor&, int current);      // alle bewegbaren Regler der Kette, Nummer = gk::Val + 1
    GlutkernProcessor& p; juce::OwnedArray<MoveRow> rows; juce::Component body; juce::Viewport view; Btn close { "Schliessen", Btn::Cross }, plus { U8("Regler hinzufügen") }; static constexpr int RowH = 62;
};
} // namespace ui
