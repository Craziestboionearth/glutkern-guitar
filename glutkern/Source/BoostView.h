// Solo-Boost einstellen: klappt ueber der Szenenleiste auf
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct BoostView : juce::Component
{
    static constexpr int Wide = 660, High = 206;
    explicit BoostView(GlutkernProcessor& pr) : p(pr)
    {
        const std::pair<int, const char*> k[] { { GBoostDb, "Pegel" }, { GBoostMid, "Mitten" }, { GBoostBass, "Bass" }, { GBoostHall, "Solo-Hall" }, { GBoostFade, "Blende" }, { GBoostPlace, "Position" } };
        for (auto [g, n] : k) { auto* d = dials.add(new Dial(p)); d->set(p.global(g), T(n), nullptr, g + 1, ember); addAndMakeVisible(d); }
        dials[3]->setTooltip(T("So viel lauter werden Delay und Reverb, solange der Boost an ist.")); dials[4]->setTooltip(T("So lange blendet der Boost ein und aus.")); dials[5]->setTooltip(T("Davor: mehr Zerre und Sustain. Danach: mehr Lautstärke."));
        for (auto* b : { &all, &own, &close }) addAndMakeVisible(b); close.quiet = true; close.onClick = [this] { setVisible(false); }; all.onClick = [this] { p.setBoostOwn(false); tick(); }; own.onClick = [this] { p.setBoostOwn(true); tick(); };
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced(16, 12); auto top = r.removeFromTop(30); close.setBounds(top.removeFromRight(30)); top.removeFromRight(10); own.setBounds(top.removeFromRight(170)); top.removeFromRight(4); all.setBounds(top.removeFromRight(170)); r.removeFromBottom(24); r.removeFromTop(10);
        dials.getLast()->setBounds(r.removeFromRight(136)); r.removeFromRight(8); const int w = r.getWidth() / 5; for (int i = 0; i < 5; ++i) dials[i]->setBounds(r.removeFromLeft(w).reduced(3, 0));
    }
    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); g.setColour(juce::Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(r.translated(0, 2), 7); plate(g, r.reduced(1).withTrimmedBottom(2), 7); g.setColour(paper); g.setFont(text(17, 2)); g.drawText(T("Solo-Boost"), getLocalBounds().reduced(18, 12).removeFromTop(30), juce::Justification::centredLeft);
        g.setColour(soft); g.setFont(text(13)); g.drawFittedText(note, getLocalBounds().reduced(18, 10).removeFromBottom(20), juce::Justification::centredLeft, 1, 0.8f);
    }
    void tick()
    {
        for (auto* d : dials) d->refresh(); const bool o = p.boostOwn(); all.look(! o); own.look(o); bool room = false; for (int s = 0; s < gk::NumSlots; ++s) if (const int t = p.chain().slot[s].type; (t == gk::TDelay || t == gk::TReverb) && p.valueNow(gk::onOf(s)) > 0.5f) room = true;
        const auto n = T(o ? "Diese Werte gehören zum Preset. Sichern nicht vergessen." : "Diese Werte gelten in jedem Preset ohne eigenen Boost.") + (room ? juce::String() : "  " + T("Solo-Hall wirkt nur, wenn Delay oder Reverb an ist.")); if (n != note) { note = n; repaint(); }
    }
    GlutkernProcessor& p; juce::OwnedArray<Dial> dials; Btn all { U8("Für alle Presets") }, own { "Nur dieses Preset" }, close { "Schliessen", Btn::Cross }; juce::String note;
};
} // namespace ui
