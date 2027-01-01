#include "BewegungView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }

MoveRow::MoveRow(MovePage& pg, int i) : page(pg), p(pg.p), index(i)
{
    const auto pick = [this](const char* list) { pars.add(new AudioParameterChoice(ParameterID("x", 1), "x", StringArray::fromTokens(U8(list), "|", ""), 0)); };
    const auto num = [this](float lo, float hi, float def, float centre, std::function<String(float)> t) { NormalisableRange<float> r(lo, hi); if (centre > 0) r.setSkewForCentre(centre); pars.add(new AudioParameterFloat(ParameterID("x", 1), "x", r, def, AudioParameterFloatAttributes().withStringFromValueFunction([t](float v, int) { return t(v); }))); };
    pick(moveSources()); pick(moveShapes()); pick(moveBeats()); num(0.02f, 12, 1, 1, [](float v) { return String(v, v < 1 ? 2 : 1) + " Hz"; }); pick("Auf und ab|Nur hoch|Nur runter"); pick("Lauter = mehr|Leiser = mehr"); num(0, 10, 5, 0, [](float v) { return String(v, 1); }); num(5, 2000, 80, 150, [](float v) { return String(roundToInt(v)) + " ms"; }); num(0, 1, 0.3f, 0, [](float v) { return String(roundToInt(v * 100)) + " %"; });
    const char* names[NumPars] { "Quelle", "Form", "Takt", "Rate", "Richtung", "Richtung", "Empfindl.", "Trägheit", "Stärke" };
    for (int k = 0; k < NumPars; ++k) { pars[k]->addListener(this); auto* d = dials.add(new Dial(p)); d->bar = true; d->set(pars[k], T(names[k]), nullptr, 0, ember); addChildComponent(d); }
    dials[Sens]->setTooltip(T("Höher stellen, wenn auch ein fester Anschlag kaum etwas bewegt")); dials[Lag]->setTooltip(T("Wie gemächlich der Regler folgt")); dials[Depth]->setTooltip(T("Wie weit sich der Regler um seine Stellung bewegt"));
    for (auto* b : { &power, &target, &scenes, &del }) addAndMakeVisible(b); power.lamp = true; del.quiet = true; power.onClick = [this] { p.touched(); auto m = p.move(index); m.on = ! m.on; p.setMove(index, m); }; target.onClick = [this] { targets(target); }; scenes.onClick = [this] { sceneMenu(); }; del.onClick = [this] { p.removeMove(index); };      // die Seite raeumt die Zeile beim naechsten tick weg
    pull();
}
MoveRow::~MoveRow() { for (auto* x : pars) x->removeListener(this); }
void MoveRow::pull()
{
    const ScopedValueSetter<bool> quiet(pulling, true); seen = p.move(index); const auto& m = seen; if (! m.used()) return; const auto set = [this](int k, float v) { pars[k]->setValueNotifyingHost(pars[k]->convertTo0to1(v)); }; const bool lfo = m.source == Move::Lfo;
    set(Source, float(m.source)); set(Shape, float(m.shape)); set(Beat, float(m.beat)); set(Rate, m.rate); if (lfo) set(WayLfo, float(m.way)); else set(WayPlay, float(m.way)); set(Sens, m.sens); set(Lag, m.lag); set(Depth, m.depth);
    for (int k : { (int) Shape, (int) Beat, (int) WayLfo }) dials[k]->setVisible(lfo); dials[Rate]->setVisible(lfo && m.beat == 0); for (int k : { (int) WayPlay, (int) Sens, (int) Lag }) dials[k]->setVisible(! lfo); dials[Source]->setVisible(true); dials[Depth]->setVisible(true);
    power.look(m.on); power.setButtonText(m.on ? "An" : "Aus"); target.setButtonText(p.targetName(p.targetForValue(m.val))); String s; int n = 0; for (int k = 0; k < NumScenes; ++k) if (m.scenes >> k & 1) { s << " " << k + 1; ++n; } scenes.setButtonText(n == NumScenes ? T("Alle Szenen") : n == 0 ? T("Keine Szene") : T(n == 1 ? "Szene" : "Szenen") + s); for (auto* d : dials) d->repaint(); resized(); repaint();
}
void MoveRow::push()
{
    auto m = p.move(index); if (! m.used()) return; const auto get = [this](int k) { return pars[k]->convertFrom0to1(pars[k]->getValue()); }; const auto whole = [&](int k) { return roundToInt(get(k)); }; const int was = m.source; m.source = whole(Source); m.shape = whole(Shape); m.beat = whole(Beat); m.rate = get(Rate); m.sens = get(Sens); m.lag = get(Lag); m.depth = get(Depth);
    m.way = whole(m.source == Move::Lfo ? WayLfo : WayPlay); p.setMove(index, m); if (const auto now = p.move(index); now.source != was || now.beat != seen.beat) pull(); else seen = now;
}
void MoveRow::targets(Component& c)
{
    Component::SafePointer<MoveRow> s(this); MovePage::knobs(p, seen.val).showMenuAsync(PopupMenu::Options().withTargetComponent(&c), [s](int r) { if (! s || r == 0) return; s->p.touched(); auto m = s->p.move(s->index); if (! m.used()) return; m.val = r - 1; s->p.setMove(s->index, m); s->pull(); });
}
void MoveRow::sceneMenu()
{
    PopupMenu m; m.addItem(100, T("Alle Szenen"), true, seen.scenes == 0xff); m.addItem(101, T("Nur die jetzige Szene"), true, seen.scenes == 1 << p.scene()); m.addSeparator(); for (int k = 0; k < NumScenes; ++k) { const auto n = p.sceneName(k); m.addItem(k + 1, T("Szene") + " " + String(k + 1) + (n == String(k + 1) ? String() : ": " + n), true, seen.scenes >> k & 1); }
    Component::SafePointer<MoveRow> s(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(&scenes), [s](int r) { if (! s || r == 0) return; s->p.touched(); auto q = s->p.move(s->index); if (! q.used()) return; q.scenes = r == 100 ? 0xff : r == 101 ? 1 << s->p.scene() : q.scenes ^ 1 << (r - 1); s->p.setMove(s->index, q); s->pull(); });
}
String MoveRow::text(float w) const { auto* q = p.value(seen.val); if (seen.val >= MixBase) return q->getText(q->convertTo0to1(fromWay(seen.val, w)), 0); const int t = p.chain().slot[seen.val / PerSlot].type, k = seen.val % PerSlot - 1; return t >= 0 && isPositiveAndBelow(k, (int) info(t).k.size()) ? info(t).k[(size_t) k].text(w) : String(); }
void MoveRow::tick()
{
    if (! (p.move(index) == seen)) pull(); if (! seen.used()) return; for (auto* d : dials) if (d->isVisible()) d->refresh();
    const auto name = p.targetName(p.targetForValue(seen.val)); if (name != target.getButtonText()) target.setButtonText(name); const float base = toWay(seen.val, p.valueNow(seen.val)), now = p.movedTo(seen.val); const auto k = uint32(roundToInt(base * 500)) * 1000u + uint32(roundToInt((now + 1) * 250)); if (k != key) { key = k; repaint(gauge.toNearestInt().expanded(4)); }
}
void MoveRow::resized()
{
    auto r = getLocalBounds().reduced(10, 9); r.removeFromBottom(2); const auto take = [&r](Component& c, int w, int h = 0) { auto a = r.removeFromLeft(w); c.setBounds(h ? a.removeFromBottom(h) : a); r.removeFromLeft(10); };
    take(power, 50, 28); take(target, 190, 28); take(*dials[Source], 104); auto five = r.removeFromLeft(552); r.removeFromLeft(10); const auto lay = [&](std::initializer_list<std::pair<int, int>> l) { auto a = five; for (auto [k, w] : l) { if (k >= 0) dials[k]->setBounds(a.removeFromLeft(w)); else a.removeFromLeft(w); a.removeFromLeft(10); } };
    if (seen.source == Move::Lfo) lay({ { Shape, 124 }, { Beat, 72 }, { Rate, 98 }, { WayLfo, 110 }, { Depth, 108 } }); else lay({ { WayPlay, 134 }, { Sens, 120 }, { Lag, 120 }, { -1, 30 }, { Depth, 108 } });
    take(scenes, 100, 28); del.setBounds(r.removeFromRight(28).removeFromBottom(28)); r.removeFromRight(8); gauge = r.toFloat();
}
void MoveRow::paint(Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(0, 2); g.setColour(Colours::black.withAlpha(0.20f)); g.fillRoundedRectangle(r, 3); if (hot) { g.setColour(glow.withAlpha(0.55f)); g.drawRoundedRectangle(r.reduced(0.5f), 3, 1); } if (! seen.used()) return;
    // Wo der Regler steht (Strich) und wo er gerade klingt (Faden und Licht)
    const float base = toWay(seen.val, p.valueNow(seen.val)), now = p.movedTo(seen.val); const bool live = now >= 0; auto a = gauge; put(g, text(live ? now : base), a.removeFromTop(17), 13, 1, live ? paper : soft, Justification::centred); const auto t = a.withSizeKeepingCentre(a.getWidth(), 4); recess(g, t, 2); const auto X = [&](float w) { return t.getX() + 5 + (t.getWidth() - 10) * jlimit(0.0f, 1.0f, w); };
    g.setColour(soft); g.fillRect(X(base) - 0.75f, t.getY() - 5, 1.5f, 14.0f); if (! live) return; if (std::abs(X(now) - X(base)) > 1.5f) { Path q; q.startNewSubPath(X(base), t.getCentreY()); q.lineTo(X(now), t.getCentreY()); strand(g, q, 1.8f, 0.9f); } lampDot(g, { X(now), t.getCentreY() }, 3.2f, true, glow);
}

// ---- Seite
MovePage::MovePage(GlutkernProcessor& pr) : p(pr)
{
    for (auto* c : std::initializer_list<Component*> { &view, &close, &plus }) addAndMakeVisible(c); view.setViewedComponent(&body, false); view.setScrollBarsShown(true, false); close.quiet = true; close.onClick = [this] { setVisible(false); }; plus.onClick = [this] { add(); }; setWantsKeyboardFocus(true);
}
void MovePage::open(int i) { rebuild(); show(i); setVisible(true); toFront(true); grabKeyboardFocus(); }
void MovePage::show(int i) { for (auto* r : rows) { r->hot = i >= 0 && r->index == i; r->repaint(); if (r->hot) view.setViewPosition(0, jmax(0, r->getY() - RowH)); } }
bool MovePage::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { setVisible(false); return true; } return false; }
void MovePage::rebuild()
{
    int hot = -1; for (auto* r : rows) if (r->hot) hot = r->index; rows.clear(); for (int i = 0; i < NumMoves; ++i) if (p.move(i).used()) { auto* r = rows.add(new MoveRow(*this, i)); r->hot = i == hot; body.addAndMakeVisible(r); } resized(); repaint();
}
void MovePage::tick()
{
    if (! isVisible()) return; int n = 0; bool same = true; for (int i = 0; i < NumMoves; ++i) if (p.move(i).used()) { same = same && n < rows.size() && rows[n]->index == i; ++n; } if (! same || n != rows.size()) rebuild(); for (auto* r : rows) r->tick(); plus.setEnabled(n < NumMoves);
}
PopupMenu MovePage::knobs(GlutkernProcessor& p, int current)
{
    PopupMenu m; const auto& c = p.chain(); for (int l = 0; l < (c.split ? (int) NumLanes : 1); ++l) for (int s : c.lane[l])
    {
        const int t = c.slot[s].type; PopupMenu x; bool any = false; for (int k = 0; k < (int) info(t).k.size(); ++k) if (const int v = knobOf(s, k); p.movable(v) && ! (t == TNam && k == NamBlend && c.slot[s].file2.isEmpty())) { x.addItem(v + 1, T(info(t).k[(size_t) k].name), true, v == current); any = true; }
        if (any) m.addSubMenu(p.targetName(p.targetForValue(onOf(s))).upToLastOccurrenceOf(T(" an/aus"), false, false), x, true, nullptr, current >= onOf(s) && current < onOf(s) + PerSlot);
    }
    m.addSeparator(); if (c.split) { PopupMenu x; for (int v = MixBase + 1; v < SceneLvl; ++v) if (p.movable(v)) x.addItem(v + 1, p.targetName(p.targetForValue(v)), true, v == current); m.addSubMenu(T("Mischung"), x); } m.addItem(SceneLvl + 1, T("Szenen-Pegel"), true, current == SceneLvl); return m;
}
void MovePage::add() { Component::SafePointer<MovePage> s(this); knobs(p, -1).showMenuAsync(PopupMenu::Options().withTargetComponent(&plus), [s](int r) { if (! s || r == 0) return; const int i = s->p.addMove(r - 1, Move::Lfo); s->rebuild(); s->show(i); }); }
void MovePage::resized()
{
    auto r = getLocalBounds().reduced(24, 18); auto top = r.removeFromTop(40); close.setBounds(top.removeFromRight(36)); top.removeFromRight(12); plus.setBounds(top.removeFromRight(180).reduced(0, 4)); r.removeFromTop(34); view.setBounds(r); const int w = r.getWidth() - (rows.size() * RowH > r.getHeight() ? view.getScrollBarThickness() : 0); body.setSize(w, rows.size() * RowH); for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds(0, i * RowH, w, RowH);
}
void MovePage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); put(g, T("Bewegte Regler"), { 26, 18, 500, 40 }, 24, 2, paper);
    put(g, T("Die Bewegung kommt zur Stellung des Reglers dazu. Pedale, Szenen und Morph steuern ihn weiter wie gewohnt."), { 26, 60, float(getWidth()) - 60, 22 }, 14, 0, soft);
    if (rows.isEmpty()) put(g, T("Noch bewegt sich nichts. Füge einen Regler hinzu oder klicke ihn unter der Kette mit rechts an."), view.getBounds().toFloat(), 16, 0, soft, Justification::centred);
}
} // namespace ui
