// Ansicht des Uebungs-Coachs: wie weit die letzten Toene vor oder hinter dem Klick lagen, und wie es ueber Tage und Wochen besser wird.
#pragma once
#include "PluginEditor.h"

namespace ui
{
void timingScale(juce::Graphics&, juce::Rectangle<float>, const coach::Coach&, float reachMs, int dots);      // Mitte = Klick, links davor, rechts dahinter
juce::String timingWords(const coach::Coach&, bool brief);

// Schmale Anzeige im Uebungsbereich. Klick oeffnet die ganze Seite.
struct TimingStrip : juce::Component, juce::SettableTooltipClient
{
    explicit TimingStrip(GlutkernProcessor&); void paint(juce::Graphics&) override; void tick(); void mouseUp(const juce::MouseEvent&) override; GlutkernProcessor& p; juce::uint32 seen = 0; bool on = false; std::function<void()> open;
};

struct CoachPage : juce::Component, juce::SettableTooltipClient
{
    explicit CoachPage(GlutkernProcessor&); void open(); void tick(); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override; void mouseMove(const juce::MouseEvent&) override; void mouseExit(const juce::MouseEvent&) override;
    void fill(); void tempoMenu(); void moreMenu(); void act(int); void chart(juce::Graphics&, int which) const; juce::Rectangle<float> plot(int which) const; float valueOf(int which, const coach::Bucket&) const; juce::String wordOf(int which, float) const; juce::String dayName(juce::int64, bool brief) const; juce::String summary() const;
    static constexpr int Days = 14, Weeks = 12; enum { Tight, Spread, Time, NumCharts };
    GlutkernProcessor& p; Btn close { "Schliessen", Btn::Cross }, start { "Start" }, keep { "Verlauf merken" }, days { "Tage" }, weeks { "Wochen" }, tempo { "" }, more { U8("…") }; Stepper bpm; Dial raster, adjust; juce::Rectangle<int> meter, tiles, charts; std::vector<coach::Bucket> data; bool byWeek = true; int range = 0, hover = -1; juce::uint32 seen = 0; juce::String key; std::unique_ptr<juce::AlertWindow> dialog;
};
} // namespace ui
