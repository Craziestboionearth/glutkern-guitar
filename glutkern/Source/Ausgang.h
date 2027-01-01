// Zweiter Ausgang ohne Boxensimulation, fuer einen echten Gitarrenverstaerker. Nur in der App: in einer DAW legt das Projekt die Ausgaenge fest.
#pragma once
#include "PluginEditor.h"

namespace ampout
{
struct Device { juce::String name; int there = 0, active = 0; };        // Ausgaenge des Audiogeraets: vorhandene und geoeffnete
Device device();
void open(int mode);                                                     // oeffnet die Ausgaenge 3 und 4 oder gibt sie wieder frei
}
namespace ui
{
struct OutView : juce::Component
{
    explicit OutView(GlutkernProcessor&); void open(); void shut() { setVisible(false); } void tick(); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override;
    GlutkernProcessor& p; Btn close { "Schliessen", Btn::Cross }, off { "Aus" }, sides { "Links und rechts" }, pair { "Ausgang 3 und 4" }; Dial level; ampout::Device dev; int count = 0, mode = 0; float peak = 0; bool box = false; juce::String key;
};
}
