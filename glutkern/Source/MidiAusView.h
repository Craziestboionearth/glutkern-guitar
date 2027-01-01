// Gitarre als MIDI-Keyboard einstellen: klappt unter der Kopfzeile auf
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct KeysView : juce::Component
{
    static constexpr int Wide = 720, High = 268, First = 24, Last = 96;      // gezeigt werden C1 bis C7
    explicit KeysView(GlutkernProcessor& pr) : p(pr), o(pr.keyboard), dyn(pr)
    {
        for (auto* b : { &power, &many, &one, &bend, &down, &up, &close }) addAndMakeVisible(b); close.quiet = true; close.onClick = [this] { setVisible(false); }; power.lamp = bend.lamp = true;
        power.onClick = [this] { p.perform(action::MidiOut); tick(); }; power.menu = [this] { midiMenu(p, power, action::MidiOut); }; many.onClick = [this] { o.chords = true; keep(); }; one.onClick = [this] { o.chords = false; keep(); }; bend.onClick = [this] { o.bend = ! o.bend; keep(); }; down.onClick = [this] { o.octave = juce::jmax(-2, o.octave - 1); keep(); }; up.onClick = [this] { o.octave = juce::jmin(2, o.octave + 1); keep(); };
        many.setTooltip(T("Mehrere Töne auf einmal. Akkorde kommen etwas später als einzelne Töne.")); one.setTooltip(T("Immer nur ein Ton: schneller und sicherer, für Soli und Läufe.")); bend.setTooltip(T("Ziehst du einen einzelnen Ton, geht das Instrument mit, bis zu einem Ganzton."));
        par = std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("x", 1), "x", juce::NormalisableRange<float>(0, 100, 1), 100.0f, juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return juce::String(juce::roundToInt(v)) + " %"; })); dyn.bar = true; dyn.set(par.get(), T("Anschlagdynamik"), nullptr, 0, ember); dyn.setTooltip(T("Bei 0 % sind alle Töne gleich laut.")); addAndMakeVisible(dyn); seen = -1; tick();
    }
    void keep() { o.save(); tick(); }
    void resized() override
    {
        auto r = getLocalBounds().reduced(18, 12); auto top = r.removeFromTop(30); close.setBounds(top.removeFromRight(30)); top.removeFromRight(12); power.setBounds(top.removeFromRight(112)); r.removeFromTop(10); auto row = r.removeFromTop(40); const auto mid = [](juce::Rectangle<int> q) { return q.withSizeKeepingCentre(q.getWidth(), 30); };
        many.setBounds(mid(row.removeFromLeft(104))); row.removeFromLeft(4); one.setBounds(mid(row.removeFromLeft(116))); row.removeFromLeft(14); bend.setBounds(mid(row.removeFromLeft(104))); row.removeFromLeft(14); up.setBounds(mid(row.removeFromRight(32))); oct = row.removeFromRight(96); down.setBounds(mid(row.removeFromRight(32))); row.removeFromRight(14); dyn.setBounds(row); r.removeFromTop(12); board = r.removeFromTop(84); r.removeFromTop(10); foot = r;
    }
    static bool black(int k) { return (1 << (k % 12) & 0x54a) != 0; }
    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); g.setColour(juce::Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(r.translated(0, 2), 7); plate(g, r.reduced(1).withTrimmedBottom(2), 7); const auto say = [&g](const juce::String& s, juce::Rectangle<int> a, float h, int w, juce::Colour c, juce::Justification j) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, a, j, true); };
        say(T("Gitarre als MIDI-Keyboard"), getLocalBounds().reduced(20, 12).removeFromTop(30), 17, 2, paper, juce::Justification::centredLeft); const int q = o.octave; say(T("Oktave") + " " + (q > 0 ? "+" : "") + juce::String(q), oct, 14, 1, q != 0 ? glow : paper, juce::Justification::centred);
        recess(g, board.toFloat(), 5); const auto b = board.toFloat().reduced(8, 7); const float w = b.getWidth() / 43; const float dim = o.isOn() ? 1.0f : 0.45f; int n = 0;      // 43 weisse Tasten
        for (int k = First; k <= Last; ++k) if (! black(k)) { const juce::Rectangle<float> a(b.getX() + w * float(n++), b.getY(), w - 1.5f, b.getHeight()); g.setColour((o.playing(k) ? ember : ivory).withMultipliedAlpha(dim)); g.fillRoundedRectangle(a, 2); }
        n = 0; for (int k = First; k <= Last; ++k) if (black(k)) { const juce::Rectangle<float> a(b.getX() + w * float(n) - w * 0.32f, b.getY(), w * 0.62f, b.getHeight() * 0.6f); g.setColour(o.playing(k) ? ember : night); g.fillRoundedRectangle(a, 2); } else ++n;
        g.setColour(o.error.isNotEmpty() || held ? warn : soft); g.setFont(text(14)); g.drawFittedText(note, foot, juce::Justification::topLeft, 4, 0.9f);
    }
    void tick()
    {
        const int v = juce::roundToInt(par->get()); if (v != seen && seen >= 0) { seen = v; o.touch = float(v) / 100; o.save(); } else if (const int t = juce::roundToInt(o.touch * 100); t != v || seen < 0) { seen = t; par->setValueNotifyingHost(par->convertTo0to1(float(t))); } dyn.refresh();
        power.look(o.isOn()); power.setButtonText(o.isOn() ? T("An") : T("Aus")); many.look(o.chords); one.look(! o.chords); bend.look(o.bend); down.setEnabled(o.octave > -2); up.setEnabled(o.octave < 2);
        const auto why = o.waiting(p.keyboardResting()); held = why.isNotEmpty(); const auto s = o.error.isNotEmpty() ? o.error : ! o.isOn() ? T("Damit spielst du mit der Gitarre Software-Instrumente in GarageBand, Logic und anderen Programmen. Schalte es hier ein.") : why.isNotEmpty() ? why : T("Öffne in GarageBand oder Logic eine Spur mit einem Software-Instrument und spiel. Willst du nur das Instrument hören, schalte Glutkern stumm.") + (o.chords ? " " + T("Spiel Akkorde mit klarem Anschlag. Oktaven im Akkord und tiefe, enge Griffe kommen nicht sicher an.") : juce::String());
        juce::uint64 k = juce::uint64(o.octave + 2) * 7 + (o.isOn() ? 1 : 0); for (int i = First; i <= Last; ++i) k = k * 31 + (o.playing(i) ? 1 : 0); if (s != note || k != key) { note = s; key = k; repaint(); }
    }
    GlutkernProcessor& p; midiout::Keyboard& o; Btn power { "Aus" }, many { "Akkorde" }, one { U8("Einzeltöne") }, bend { "Bendings" }, down { U8("−") }, up { "+" }, close { "Schliessen", Btn::Cross }; std::unique_ptr<juce::AudioParameterFloat> par; Dial dyn; juce::Rectangle<int> oct, board, foot; juce::String note; bool held = false; int seen = -1; juce::uint64 key = 0;
};
} // namespace ui
