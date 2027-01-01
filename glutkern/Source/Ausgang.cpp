#include "Ausgang.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif
using namespace juce;

ampout::Device ampout::device()
{
   #if JucePlugin_Build_Standalone
    if (auto* h = StandalonePluginHolder::getInstance()) if (auto* d = h->deviceManager.getCurrentAudioDevice()) return { d->getName(), d->getOutputChannelNames().size(), d->getActiveOutputChannels().countNumberOfSetBits() };
   #endif
    return {};
}
void ampout::open(int mode)
{
   #if JucePlugin_Build_Standalone
    auto* h = StandalonePluginHolder::getInstance(); if (h == nullptr) return; const auto d = device(); const bool four = mode == GlutkernProcessor::AmpPair; if (four ? d.there < 4 || d.active == 4 : d.active != 4) return;
    auto s = h->deviceManager.getAudioDeviceSetup(); s.useDefaultOutputChannels = ! four; s.outputChannels.clear(); s.outputChannels.setRange(0, four ? 4 : 2, true); h->deviceManager.setAudioDeviceSetup(s, true); h->saveAudioDeviceState();
   #else
    ignoreUnused(mode);
   #endif
}

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static void wrap(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c) { g.setColour(c); g.setFont(text(h, w)); g.drawFittedText(s, r.toNearestInt(), Justification::topLeft, 5, 1.0f); }

OutView::OutView(GlutkernProcessor& pr) : p(pr), level(pr)
{
    for (auto* b : { &close, &off, &sides, &pair }) addAndMakeVisible(b); close.quiet = true; close.onClick = [this] { shut(); }; setWantsKeyboardFocus(true); level.bar = true; level.set(p.ampLevel.get(), T("Pegel Verstärker"), nullptr, 0, glow); addAndMakeVisible(level);
    const std::pair<Btn*, int> b[] { { &off, GlutkernProcessor::AmpOff }, { &sides, GlutkernProcessor::AmpSides }, { &pair, GlutkernProcessor::AmpPair } };
    for (auto [x, m] : b) { x->lamp = true; x->onClick = [this, m = m] { p.setAmpOut(m); ampout::open(m); count = 0; tick(); }; }
}
void OutView::open() { count = 0; setVisible(true); toFront(true); grabKeyboardFocus(); tick(); }
bool OutView::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { shut(); return true; } return false; }
void OutView::resized() { auto r = getLocalBounds().reduced(24, 18); close.setBounds(r.removeFromTop(40).removeFromRight(36)); off.setBounds(26, 150, 90, 38); sides.setBounds(122, 150, 170, 38); pair.setBounds(298, 150, 162, 38); level.setBounds(26, 214, 200, 48); }
void OutView::tick()
{
    if (! isVisible()) return; level.refresh(); const float now = jmax(p.engine.outPeak2.exchange(0), peak * 0.86f); if (std::abs(now - peak) > 0.0005f) { peak = now; repaint(246, 214, 220, 48); } if (count++ % 10 != 0) return;
    dev = ampout::device(); mode = p.ampOut(); box = false; for (int s = 0; s < gk::NumSlots; ++s) box = box || p.chain().slot[s].type == gk::TCab;
    off.look(mode == GlutkernProcessor::AmpOff); sides.look(mode == GlutkernProcessor::AmpSides); pair.look(mode == GlutkernProcessor::AmpPair); pair.setEnabled(dev.there >= 4 || mode == GlutkernProcessor::AmpPair); level.setVisible(mode != GlutkernProcessor::AmpOff);
    const auto k = dev.name + String(dev.there) + "," + String(dev.active) + "," + String(mode) + String(int(box)); if (k != key) { key = k; repaint(); }
}
void OutView::paint(Graphics& g)
{
    const auto all = getLocalBounds().toFloat(); plate(g, all, 0); put(g, T("Zweiter Ausgang"), { 26, 18, 500, 40 }, 24, 2, paper); const float mid = 500, w = mid - 60;
    wrap(g, T("Schickt deinen Sound zusätzlich ohne Boxensimulation an einen echten Gitarrenverstärker. Am besten in dessen Eingang Return oder Power Amp In."), { 26, 66, w, 74 }, 15, 0, soft);
    if (mode != GlutkernProcessor::AmpOff) { const Rectangle<float> b(250, 244, 210, 5); const float l = jlimit(0.0f, 1.0f, (Decibels::gainToDecibels(peak + 1e-6f) + 60) / 60); g.setColour(night); g.fillRoundedRectangle(b, 2); g.setColour(l > 0.97f ? Colour(0xffff3b2a) : l > 0.8f ? glow : Colour(0xff7fc79a)); g.fillRoundedRectangle(b.withWidth(b.getWidth() * l), 2); }
    float y = 282; const auto note = [&](const String& s, Colour c) { wrap(g, s, { 26, y, w, 58 }, 15, 0, c); y += 62; };
    if (mode == GlutkernProcessor::AmpPair && dev.active < 4) note(T("Die Ausgänge 3 und 4 sind gerade nicht offen. Der zweite Ausgang bleibt stumm."), glow); else if (dev.there > 0 && dev.there < 4) note(T("Dein Interface hat nur ein Ausgangspaar. Nimm „Links und rechts“."), soft);
    if (mode != GlutkernProcessor::AmpOff) { if (! box) note(T("In diesem Sound ist kein Baustein Box. Beide Ausgänge klingen gleich."), glow); note(T("Steckt die Box schon in der NAM-Aufnahme, lässt sie sich nicht herausnehmen."), soft); }
    if (mode == GlutkernProcessor::AmpSides) note(T("Ein Kopfhörer am Interface spielt dann auch links mit und rechts ohne Box."), soft);

    auto area = Rectangle<float>(mid, 70, all.getWidth() - mid - 26, all.getHeight() - 94); recess(g, area, 5); auto r = area.reduced(28, 24); put(g, dev.name.isEmpty() ? T("So ist es verkabelt") : dev.name, r.removeFromTop(26), 14, 2, glow); r.removeFromTop(12);
    const bool two = mode == GlutkernProcessor::AmpSides; const auto line = [&](const String& plug, const String& to, const String& what, bool on) { auto q = r.removeFromTop(jmin(112.0f, r.getHeight() * 0.5f)); lampDot(g, { q.getX() + 7, q.getY() + 18 }, 4, on); q.removeFromLeft(30); put(g, plug, q.removeFromTop(34), 21, 2, on ? paper : soft); put(g, to, q.removeFromTop(26), 17, 1, on ? paper : soft); wrap(g, what, q.removeFromTop(44), 15, 0, soft); };
    line(two ? T("Ausgang links") : T("Ausgang 1 und 2"), T("PA, Boxen oder Kopfhörer"), T("Mit Boxensimulation, dazu Drums, Metronom und Backing-Track") + (two ? ". " + T("In Mono.") : String()), true);
    if (mode == GlutkernProcessor::AmpOff) line(T("Kein zweiter Ausgang"), T("Gitarrenverstärker"), T("Alles klingt wie bisher."), false); else line(two ? T("Ausgang rechts") : T("Ausgang 3 und 4"), T("Gitarrenverstärker"), T("Ohne Boxensimulation, nur Gitarre und Looper") + (two ? ". " + T("In Mono.") : String()), two || dev.active >= 4);
}
}
