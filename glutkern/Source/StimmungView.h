// Virtuelles Tuning einstellen: klappt unter dem Knopf in der Kette auf
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct TuneView : juce::Component
{
    static constexpr int Wide = 660, High = 236;
    explicit TuneView(GlutkernProcessor& pr) : p(pr), limit(pr)
    {
        for (int m = 0; m < gk::Tune::Modes; ++m) { auto* b = modes.add(new Btn(T(gk::Tune::name(m)))); addAndMakeVisible(b); b->onClick = [this, m] { auto t = p.tune(); t.mode = m; p.setTune(t); tick(); }; }
        par = std::make_unique<juce::AudioParameterInt>(juce::ParameterID("x", 1), "x", int(gk::Tune::Unique), int(gk::Tune::Highest), int(gk::Tune::Unique)); limit.bar = true; limit.set(par.get(), T("Tiefe Saite bis Bund"), nullptr, 0, ember); limit.setTooltip(T("Bis Bund 4 gibt es die Töne nur auf der tiefen Saite. Stellst du höher, werden dieselben Töne auch auf der A-Saite tiefer.")); addAndMakeVisible(limit);
        chords.lamp = true; chords.setTooltip(T("Ein Finger über die drei tiefen Saiten gilt bis Bund 12 als Powerchord der tiefen Saite.")); chords.onClick = [this] { auto t = p.tune(); t.chords = ! t.chords; p.setTune(t); tick(); }; close.quiet = true; close.onClick = [this] { setVisible(false); }; addAndMakeVisible(chords); addAndMakeVisible(close); tick();
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced(16, 12); auto top = r.removeFromTop(30); close.setBounds(top.removeFromRight(30)); r.removeFromTop(8); auto row = r.removeFromTop(30); for (auto* b : modes) { b->setBounds(row.removeFromLeft(74)); row.removeFromLeft(4); } row.removeFromLeft(12); chords.setBounds(row.removeFromRight(148).withTrimmedBottom(2)); row.removeFromRight(12); limit.setBounds(row); r.removeFromTop(10); board = r.removeFromTop(82); r.removeFromTop(6); foot = r;
    }
    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); g.setColour(juce::Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(r.translated(0, 2), 7); plate(g, r.reduced(1).withTrimmedBottom(2), 7); const auto say = [&g](const juce::String& s, juce::Rectangle<int> a, float h, int w, juce::Colour c, juce::Justification j) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, a, j, true); };
        say(T("Virtuelles Tuning"), getLocalBounds().reduced(18, 12).removeFromTop(30), 17, 2, paper, juce::Justification::centredLeft); recess(g, board.toFloat(), 5); auto b = board.reduced(14, 8); auto head = b.removeFromLeft(74); say(T("Gespielt"), head.removeFromTop(24), 13, 0, soft, juce::Justification::centredLeft); say(T("Klingt"), head, 13, 1, paper, juce::Justification::centredLeft); const int w = b.getWidth() / 6;
        for (int s = 0; s < 6; ++s) { auto c = b.removeFromLeft(w); const int was = GlutkernProcessor::playedNote(s), is = p.soundingNote(s); say(gitarre::noteName(was), c.removeFromTop(24), 14, 0, soft, juce::Justification::centred); say(gitarre::noteName(is), c, 24, 2, is != was ? glow : paper, juce::Justification::centred); }
        g.setColour(p.tuneResting() ? warn : soft); g.setFont(text(13)); g.drawFittedText(note, foot, juce::Justification::topLeft, 2, 0.85f);
    }
    void tick()
    {
        auto t = p.tune(); const int v = par->get(); if (v != shown) { t.limit = shown = v; p.setTune(t); } else if (t.limit != shown) { shown = t.limit; par->setValueNotifyingHost(par->convertTo0to1(float(shown))); }      // vom Regler zum Preset und umgekehrt
        for (int m = 0; m < modes.size(); ++m) modes[m]->look(m == t.mode); chords.look(t.chords); limit.refresh();
        const auto n = T(p.tuneResting() ? "Ruht: Deine Gitarre ist laut Profil nicht in E-Standard gestimmt." : t.mode == 0 ? "Stimme die Gitarre in E-Standard. Der Tuner zeigt immer die echte Gitarre." : "Akkorde und gedämpfte Powerchords mit tiefer Saite klingen nicht ganz sauber, vor allem beim Anschlag. Einzelne Töne der tiefen Saite bleiben über dem eingestellten Bund unverschoben."); int k = t.mode; for (int s = 0; s < 6; ++s) k = k * 131 + p.soundingNote(s); if (n != note || k != key) { note = n; key = k; repaint(); }
    }
    GlutkernProcessor& p; juce::OwnedArray<Btn> modes; std::unique_ptr<juce::AudioParameterInt> par; Dial limit; Btn chords { U8("Barré-Powerchords") }, close { "Schliessen", Btn::Cross }; juce::Rectangle<int> board, foot; juce::String note; int shown = gk::Tune::Unique, key = -1;
};
} // namespace ui
