// Ansicht "Handy-Fernbedienung": einschalten, QR-Code zum Koppeln, gekoppelte Handys
#pragma once
#include "PluginEditor.h"
#include "Qr.h"

namespace ui
{
struct HandyView : juce::Component
{
    explicit HandyView(GlutkernProcessor&); ~HandyView() override { p.handy.server.closePairing(); }
    void open(); void shut(); void tick(); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override; void visibilityChanged() override { if (! isVisible()) p.handy.server.closePairing(); }
    GlutkernProcessor& p; Btn close { "Schliessen", Btn::Cross }, power { "" }, forget { "Alle Handys trennen" }, take { "Hierher holen" }; juce::StringArray address; juce::String key, code; std::vector<HandyServer::Device> devices; std::unique_ptr<Qr> qr; int state = 0, count = 0, waited = 0; bool on = false;
};
}
