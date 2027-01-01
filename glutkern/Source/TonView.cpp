#include "TonView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static const char* channels[ToneMatch::NumChannels] { "Alles", "Nur Mitte", "Nur Seiten", "Nur links", "Nur rechts" };
static const Colour mine { 0xff8fc4d6 };
static String mmss(double s) { const int t = jmax(0, int(s)); return String(t / 60) + ":" + String(t % 60).paddedLeft('0', 2); }

ToneView::ToneView(GlutkernProcessor& pr) : p(pr), m(pr.match)
{
    for (auto* b : { &load, &chan, &hear, &own, &go }) addAndMakeVisible(b); hear.lamp = own.lamp = true; for (size_t i = 0; i < info(TMatch).k.size(); ++i) { auto* d = dials.add(new Dial(p)); d->bar = true; addAndMakeVisible(d); }
    load.onClick = [this] { choose(); }; chan.onClick = chan.menu = [this] { channelMenu(); }; hear.onClick = [this] { m.preview(! m.previewing()); tick(); };
    own.onClick = [this] { if (m.listeningTo() < 0) m.listen(slot); else if (m.enough()) m.finish(); else m.cancel(); tick(); }; go.onClick = [this] { m.apply(slot); tick(); };
    chan.setTooltip(T("Welcher Teil der Aufnahme zählt. Seiten blendet Gesang, Bass und Kick in der Mitte aus.")); hear.setTooltip(T("Spielt die gewählte Stelle so, wie sie gemessen wird"));
}
void ToneView::show(int s)
{
    slot = s; if (s >= 0) for (int i = 0; i < dials.size(); ++i) { const auto& k = info(TMatch).k[(size_t) i]; dials[i]->set(p.value(knobOf(s, i)), T(k.name), &k, p.targetForValue(knobOf(s, i)), colourOf(CatTone)); } key = 0; tick();
}
void ToneView::resized()
{
    auto r = getLocalBounds(); auto top = r.removeFromTop(28); load.setBounds(top.removeFromLeft(128)); top.removeFromLeft(12); hear.setBounds(top.removeFromRight(112)); top.removeFromRight(6); chan.setBounds(top.removeFromRight(112)); top.removeFromRight(12); name = top;
    auto low = r.removeFromBottom(40); const int gap = 12, w = (low.getWidth() - gap * (dials.size() - 1)) / dials.size(); for (auto* d : dials) { d->setBounds(low.removeFromLeft(w)); low.removeFromLeft(gap); }
    r.removeFromBottom(8); auto mid = r.removeFromBottom(28); own.setBounds(mid.removeFromLeft(206)); mid.removeFromLeft(6); go.setBounds(mid.removeFromLeft(118)); mid.removeFromLeft(12); line = mid; r.removeFromBottom(8); r.removeFromTop(6); wave = r.removeFromTop(jlimit(26, 52, r.getHeight() / 3)); r.removeFromTop(6); graph = r;
}
float ToneView::xOf(double s) const { const auto a = wave.toFloat().reduced(6, 0); return a.getX() + a.getWidth() * float(s / jmax(0.001, m.length())); }
double ToneView::timeAt(float x) const { const auto a = wave.toFloat().reduced(6, 0); return jlimit(0.0, 1.0, double((x - a.getX()) / a.getWidth())) * m.length(); }
int ToneView::handleAt(Point<float> q) const { if (! m.track() || ! wave.toFloat().contains(q)) return 0; const float x = std::abs(q.x - xOf(m.from())), y = std::abs(q.x - xOf(m.to())); return jmin(x, y) > 7 ? 0 : x < y ? 1 : 2; }

String ToneView::hint(bool& bad) const
{
    bad = false; if (m.listeningTo() == slot && slot >= 0) return m.quiet() ? T("Es kommt nichts an. Spielt die Gitarre?") : T("Spiel etwas Ähnliches wie in der Aufnahme") + "  " + String(int(m.heard())) + " / " + String(int(ToneMatch::Wanted)) + " s";
    bad = true; if (m.state() == ToneMatch::State::Failed) return m.error(); if (m.silent()) return T("An dieser Stelle ist nichts zu messen. Andere Stelle oder anderen Kanal wählen."); if (const int x = m.misplaced(slot); x >= 0) return T("Schieb den Baustein hinter Verzerrer, Amp und Box.");
    bad = false; const auto v = m.view(slot); if (! v.target) return m.state() == ToneMatch::State::Loading || m.measuring() ? T("Misst …") : T("Lade zuerst eine Aufnahme, an die du dich angleichen willst."); if (! v.own) return T("Jetzt den eigenen Klang messen: 20 Sekunden spielen."); if (m.canApply(slot)) return T("Aufnahme geändert. Angleichen übernimmt sie."); return T("Angeglichen. Aus und An zeigt den Unterschied.");
}
void ToneView::paint(Graphics& g)
{
    if (slot < 0 || p.chain().slot[slot].type != TMatch) return; const auto w = wave.toFloat(); const auto& q = m.stored(slot); const bool has = m.file() != File();
    put(g, has ? m.file().getFileNameWithoutExtension() : q.valid ? q.source : T("Noch keine Aufnahme"), name.toFloat(), 16, 1, has || q.valid ? paper : soft); if (m.track()) put(g, mmss(m.from()) + " – " + mmss(m.to()), name.toFloat(), 13, 1, soft, Justification::centredRight); recess(g, w, 3);
    if (const auto* t = m.track())
    {
        const auto in = w.reduced(6, 5); const float a = xOf(m.from()), b = xOf(m.to()); g.setColour(glow.withAlpha(0.10f)); g.fillRect(a, w.getY() + 1, b - a, w.getHeight() - 2); const int n = int(in.getWidth() / 3);
        for (int i = 0; i < n; ++i) { float k = 0; const int k0 = i * Track::Bars / n, k1 = jmax(k0 + 1, (i + 1) * Track::Bars / n); for (int j = k0; j < k1; ++j) k = jmax(k, t->peak[(size_t) j]); const float x = in.getX() + 3 * float(i), h = jmax(1.5f, in.getHeight() * k); g.setColour(x >= a && x <= b ? ember.withAlpha(0.9f) : soft.withAlpha(0.3f)); g.fillRect(x, in.getCentreY() - h / 2, 2.0f, h); }
        for (float x : { a, b }) { g.setColour(glow); g.fillRect(x - 1, w.getY() + 1, 2.0f, w.getHeight() - 2); g.fillRoundedRectangle(Rectangle<float>(7, 14).withCentre({ x, w.getCentreY() }), 2); } if (m.previewing()) { g.setColour(paper); g.fillRect(xOf(m.position()) - 0.75f, w.getY() + 2, 1.5f, w.getHeight() - 4); }
    }
    else put(g, m.state() == ToneMatch::State::Loading ? T("Lädt …") : T("Audiodatei hierher ziehen oder laden"), w.reduced(12, 0), 14, 0, soft, Justification::centred);
    if (over) { g.setColour(glow); g.drawRoundedRectangle(w.reduced(1), 3, 1.5f); }

    // Kurven: Aufnahme und eigener Klang um ihre Mitte, die Korrektur als Flaeche um die Nulllinie
    const auto r = graph.toFloat(); recess(g, r, 3); const auto in = r.reduced(8, 4); const auto X = [&](double f) { return in.getX() + in.getWidth() * float(std::log2(f / 45) / std::log2(18000.0 / 45)); };
    for (double f : { 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 }) { g.setColour(Colours::white.withAlpha(0.08f)); g.fillRect(X(f), in.getY(), 1.0f, in.getHeight()); if (in.getHeight() > 60) put(g, f < 1000 ? String(int(f)) : String(int(f / 1000)) + "k", { X(f) + 3, in.getBottom() - 13, 40, 12 }, 10.5f, 0, soft.withAlpha(0.7f)); } g.setColour(Colours::white.withAlpha(0.16f)); g.fillRect(in.getX(), in.getCentreY(), in.getWidth(), 1.0f);
    const auto v = m.view(slot); const auto trace = [&](const Tone& t, float centre, float range) { Path k; for (int i = 0; i < ToneBands; ++i) { const Point<float> c(X(toneHz(i)), jlimit(in.getY(), in.getBottom(), in.getCentreY() - (t[(size_t) i] - centre) / range * in.getHeight() * 0.5f)); if (i) k.lineTo(c); else k.startNewSubPath(c); } return k.createPathWithRoundedCorners(5); }; const auto level = [](const Tone& t) { float s = 0; int n = 0; for (int i = 0; i < ToneBands; ++i) if (toneHz(i) > 150 && toneHz(i) < 5000) { s += t[(size_t) i]; ++n; } return s / float(n); };
    if (v.target && v.own) { ToneProfile z; z.target = v.t; z.own = v.o; float k[NumKnobs]; for (size_t i = 0; i < info(TMatch).k.size(); ++i) k[i] = info(TMatch).k[i].value(p.valueNow(knobOf(slot, (int) i))); Tone c; z.curve(MatchBlock::shape(k), c); auto fill = trace(c, 0, 20); const auto edge = fill; fill.lineTo(X(toneHz(ToneBands - 1)), in.getCentreY()); fill.lineTo(X(toneHz(0)), in.getCentreY()); fill.closeSubPath(); g.setColour(ember.withAlpha(0.28f)); g.fillPath(fill); g.setColour(ember); g.strokePath(edge, PathStrokeType(1.6f)); }
    if (v.own) { g.setColour(mine); g.strokePath(trace(v.o, level(v.o), 30), PathStrokeType(1.8f)); } if (v.target) { g.setColour(paper); g.strokePath(trace(v.t, level(v.t), 30), PathStrokeType(1.8f)); }
    { float x = in.getRight(); const std::tuple<String, Colour, bool> keys[] { { T("Korrektur"), ember, v.target && v.own }, { T("Dein Klang"), mine, v.own }, { T("Vorbild"), paper, v.target } }; for (auto& [s, c, on] : keys) if (on) { const float tw = GlyphArrangement::getStringWidth(text(12, 1), s) + 4; put(g, s, { x - tw, in.getY(), tw, 14 }, 12, 1, c); x -= tw + 12; } }
    bool bad = false; const auto h = hint(bad); g.setColour(bad ? warn : soft); g.setFont(text(13)); g.drawFittedText(h, line, Justification::centredLeft, 2, 0.85f);
    if (m.listeningTo() == slot) { auto b = line.toFloat().removeFromBottom(3); g.setColour(night); g.fillRect(b); g.setColour(ember); g.fillRect(b.withWidth(b.getWidth() * float(jlimit(0.0, 1.0, m.heard() / ToneMatch::Wanted)))); }
}
void ToneView::tick()
{
    if (! isVisible() || slot < 0 || p.chain().slot[slot].type != TMatch) return; for (auto* d : dials) d->refresh(); const bool on = m.listeningTo() == slot; chan.setButtonText(channels[m.channel()]); hear.look(m.previewing()); hear.setButtonText(m.previewing() ? "Stopp" : U8("Vorhören")); hear.setEnabled(m.track() != nullptr); own.look(on); own.setButtonText(! on ? "Eigenen Klang messen" : m.enough() ? "Fertig" : "Abbrechen"); go.setEnabled(m.canApply(slot)); go.look(m.canApply(slot));
    uint32 k = 7; const auto add = [&k](double v) { k = k * 31 + uint32(int64(v * 100)); }; bool bad; k += uint32(hint(bad).hashCode()); add(int(m.state())); add(m.from()); add(m.to()); add(m.channel()); add(m.haveTarget()); add(m.heard()); add(m.previewing()); add(double(p.blockFile(slot).hashCode())); for (int i = 0; i < NumKnobs; ++i) add(p.valueNow(knobOf(slot, i)) * 100); if (k != key) { key = k; repaint(); }
    if (m.previewing()) if (const int x = roundToInt(xOf(m.position()) * 2); x != headX) { headX = x; repaint(wave); }
}

// ---- Bedienung
void ToneView::mouseDown(const MouseEvent& e) { grab = 0; if (! wave.contains(e.getPosition())) return; if (! m.track()) { if (m.state() != ToneMatch::State::Loading) grab = 4; return; } grab = handleAt(e.position); start = timeAt(e.position.x); if (grab == 0) grab = 3; }
void ToneView::mouseDrag(const MouseEvent& e)      // Griffe verschieben den Rand, in der Flaeche zieht man eine neue Stelle auf
{
    const double t = timeAt(e.position.x); if (grab == 1) m.setRegion(jmin(t, m.to() - ToneMatch::MinRegion), m.to()); else if (grab == 2) m.setRegion(m.from(), jmax(t, m.from() + ToneMatch::MinRegion)); else if (grab == 3 && std::abs(e.getDistanceFromDragStartX()) > 4) m.setRegion(jmin(start, t), jmax(start, t)); tick();
}
void ToneView::mouseUp(const MouseEvent& e) { if (std::exchange(grab, 0) == 4 && wave.contains(e.getPosition())) choose(); }
void ToneView::mouseMove(const MouseEvent& e) { setMouseCursor(handleAt(e.position) ? MouseCursor::LeftRightResizeCursor : wave.contains(e.getPosition()) ? (m.track() ? MouseCursor::IBeamCursor : MouseCursor::PointingHandCursor) : MouseCursor::NormalCursor); }
String ToneView::getTooltip() { return m.track() && wave.contains(getMouseXYRelative()) ? T("Ziehen wählt die Stelle, die gemessen wird. Am besten eine, an der die Gitarre allein spielt.") : String(); }
void ToneView::channelMenu() { PopupMenu q; for (int i = 0; i < ToneMatch::NumChannels; ++i) q.addItem(i + 1, T(channels[i]), true, i == m.channel()); Component::SafePointer<ToneView> s(this); q.showMenuAsync(PopupMenu::Options().withTargetComponent(chan), [s](int r) { if (s && r > 0) { s->m.setChannel(r - 1); s->tick(); } }); }
void ToneView::choose()
{
    const auto at = m.file().existsAsFile() ? m.file().getParentDirectory() : File::getSpecialLocation(File::userMusicDirectory); chooser = std::make_unique<FileChooser>(T("Audiodatei wählen"), at, "*." + String(Practice::extensions()).replace(";", ";*.")); Component::SafePointer<ToneView> s(this);
    chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [s](const FileChooser& c) { if (s && c.getResult() != File()) { s->m.load(c.getResult()); s->tick(); } });
}
bool ToneView::isInterestedInFileDrag(const StringArray& f) { return f.size() == 1 && File(f[0]).hasFileExtension(Practice::extensions()); }
void ToneView::filesDropped(const StringArray& f, int, int) { over = false; m.load(File(f[0])); tick(); }
} // namespace ui
