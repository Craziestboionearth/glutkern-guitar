#include "RueckView.h"
#include "RawView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void write(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }

PastPage::PastPage(GlutkernProcessor& pr) : p(pr)
{
    for (auto* c : std::initializer_list<Component*> { &list, &playB, &loop, &keep, &all, &fresh, &length, &close }) addAndMakeVisible(c); list.setModel(this); list.setRowHeight(38); close.quiet = true; close.onClick = [this] { setVisible(false); }; loop.lamp = true; keep.tint = ember; setWantsKeyboardFocus(true);
    playB.onClick = [this] { if (playing()) p.studio.stopPlay(); else play(); }; loop.onClick = [this] { auto& l = p.studio.player.loop; l = ! l; }; keep.onClick = [this] { save(); }; all.onClick = [this] { if (clip && ! clip->phrases.empty()) p.studio.saveClip(clip, clip->phrases.front().a, clip->phrases.back().b); }; fresh.onClick = [this] { open(); }; length.onClick = length.menu = [this] { lengthMenu(); };
    playB.setTooltip(T("Spielt die Auswahl statt der Gitarre durch den aktuellen Sound")); keep.setTooltip(T("Sichert die Auswahl als trockenen Raw-Take, samt dem Sound von damals")); fresh.setTooltip(T("Holt dazu, was du seit dem Öffnen gespielt hast"));
}
void PastPage::open() { p.studio.past.poll(); show(p.studio.past.freeze()); setVisible(true); toFront(true); grabKeyboardFocus(); }
bool PastPage::open(const File& take) { const auto c = raw::Lookback::open(take); if (! c) return false; show(c); setVisible(true); toFront(true); grabKeyboardFocus(); return true; }
void PastPage::visibilityChanged() { if (! isVisible()) { if (playing()) p.studio.stopPlay(); clip.reset(); heard.reset(); list.updateContent(); } }      // gibt den Speicher wieder frei
void PastPage::show(std::shared_ptr<const raw::Clip> c)
{
    if (playing()) p.studio.stopPlay(); p.studio.say({}, false); clip = std::move(c); viewA = 0; viewB = jmax(1.0, double(clip->length())); selA = selB = 0; list.updateContent(); list.setVerticalPosition(0); if (clip->take != File()) select(0, clip->length()); else if (! clip->phrases.empty()) select(clip->phrases.back().a, clip->phrases.back().b); key.clear(); tick(); repaint();
}
void PastPage::select(int64 a, int64 b) { selA = jlimit((int64) 0, clip->length(), jmin(a, b)); selB = jlimit((int64) 0, clip->length(), jmax(a, b)); repaint(); list.repaint(); }
void PastPage::pick(int row, bool go)
{
    if (! clip || ! isPositiveAndBelow(row, getNumRows())) return; const auto& f = clip->phrases[(size_t) phraseOf(row)]; const bool on = playing(); select(f.a, f.b); list.scrollToEnsureRowIsOnscreen(row); if (const double w = viewB - viewA; double(f.a) < viewA || double(f.b) > viewB) { const double c = double(f.a + f.b) * 0.5, h = jmax(w, double(f.b - f.a) * 1.1) * 0.5; view(c - h, c + h); } if (go || on) play();
}
void PastPage::play(double at) { if (clip && selB > selA && p.studio.playClip(clip, selA, selB, at)) { heard = clip; playA = selA; } }
void PastPage::save() { if (clip && selB > selA) p.studio.saveClip(clip, selA, selB); }
void PastPage::lengthMenu()
{
    PopupMenu m; const int now = p.studio.past.minutes(); m.addSectionHeader(T("So viel Spiel behalten")); m.addItem(100, T("Aus"), true, now == 0); for (int k : { 2, 5, 10, 20 }) m.addItem(100 + k, String(k) + " " + T("Minuten"), true, now == k);
    Component::SafePointer<PastPage> s(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(length), [s](int r) { if (! s || r < 100) return; s->p.studio.past.setMinutes(r - 100); s->key.clear(); s->tick(); });
}

// ---- Verlauf
int64 PastPage::sampleAt(float x) const { return clip ? jlimit((int64) 0, clip->length(), int64(viewA + (viewB - viewA) * double(x - float(area.getX())) / jmax(1, area.getWidth()))) : 0; }
float PastPage::xAt(int64 i) const { return float(area.getX() + (double(i) - viewA) / (viewB - viewA) * area.getWidth()); }
void PastPage::view(double a, double b) { const double n = jmax(1.0, clip ? double(clip->length()) : 1.0), w = jlimit(jmin(n, clip ? clip->rate * 2 : 1.0), n, b - a); viewA = jlimit(0.0, n - w, a); viewB = viewA + w; repaint(area.expanded(2, 20)); }
void PastPage::wave(Graphics& g, Rectangle<float> r, int64 a, int64 b, Colour c) const
{
    g.setColour(c); const int w = int(r.getWidth()); const double step = double(b - a) / jmax(1, w); const float mid = r.getCentreY(), h = r.getHeight() * 0.5f;
    for (int i = 0; i < w; ++i) { const float v = clip->peak(a + int64(i * step), a + int64((i + 1) * step)), y = jmax(0.5f, h * jlimit(0.0f, 1.0f, std::sqrt(v))); g.fillRect(r.getX() + float(i), mid - y, 1.0f, y * 2); }      // Wurzel: leises Spiel bleibt sichtbar
}
void PastPage::mouseMove(const MouseEvent& e) { const bool in = clip && area.contains(e.getPosition()); const auto x = e.position.x; setMouseCursor(in && selB > selA && jmin(std::abs(x - xAt(selA)), std::abs(x - xAt(selB))) < 6 ? MouseCursor::LeftRightResizeCursor : in ? MouseCursor::IBeamCursor : MouseCursor::NormalCursor); }
void PastPage::mouseDown(const MouseEvent& e)
{
    drag = None; if (! clip || clip->length() == 0 || ! area.contains(e.getPosition()) || e.mods.isPopupMenu()) return; const float x = e.position.x, da = std::abs(x - xAt(selA)), db = std::abs(x - xAt(selB)); if (selB > selA && jmin(da, db) < 6) { drag = da < db ? EdgeA : EdgeB; anchor = drag == EdgeA ? selB : selA; } else { drag = New; anchor = sampleAt(x); }
}
void PastPage::mouseDrag(const MouseEvent& e) { if (drag != None && clip && (drag != New || e.getDistanceFromDragStart() > 3)) select(anchor, sampleAt(e.position.x)); }
void PastPage::mouseUp(const MouseEvent& e)
{
    const auto d = std::exchange(drag, None); if (d == None || ! clip) return; const bool on = playing(); if (d != New || e.getDistanceFromDragStart() > 3) { if (on) play(); return; }
    // Einfacher Klick: in der Auswahl springt die Wiedergabe dorthin, sonst waehlt er die Stelle unter der Maus
    if (on && anchor >= selA && anchor < selB) { play(double(anchor - selA) / clip->rate); return; } for (int i = 0; i < getNumRows(); ++i) { const auto& f = clip->phrases[(size_t) phraseOf(i)]; if (anchor >= f.a && anchor < f.b) { pick(i, false); return; } }
}
void PastPage::mouseDoubleClick(const MouseEvent& e) { if (clip && area.contains(e.getPosition()) && ! playing()) play(); }
void PastPage::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w)
{
    if (! clip || ! area.contains(e.getPosition())) return; const double len = viewB - viewA; if (std::abs(w.deltaX) > std::abs(w.deltaY)) { const double d = -double(w.deltaX) * len * 0.6; view(viewA + d, viewB + d); return; }
    const double f = std::exp(-double(w.deltaY) * 1.5), c = viewA + len * double(e.position.x - float(area.getX())) / jmax(1, area.getWidth()); view(c - (c - viewA) * f, c + (viewB - c) * f);
}

// ---- Seite
void PastPage::tick()
{
    if (! isVisible() || ! clip) return; auto& s = p.studio; const auto& m = s.past.memory; const bool take = clip->take != File(), pl = playing(), have = selB > selA; loop.look(s.player.loop);
    const bool more = ! take && double(m.total() - clip->from - clip->length()) > clip->rate; fresh.look(more); playB.setButtonText(pl ? "Stopp" : "Abspielen"); playB.look(pl); playB.setEnabled(have && ! s.rec.recording()); keep.setEnabled(have && ! s.past.saving()); all.setEnabled(! take && ! clip->phrases.empty() && ! s.past.saving()); all.setVisible(! take); fresh.setVisible(! take); length.setVisible(! take);
    const int min = s.past.minutes(); const auto t = min == 0 ? T("Aus") : String(min) + " " + T("Minuten"); if (t != length.getButtonText()) length.setButtonText(t);
    if (const auto k = s.message + String(int(pl)) + String(int(m.on())) + String(int(more)); k != key) { key = k; repaint(); } else if (pl) repaint(area);
}
void PastPage::resized()
{
    auto r = getLocalBounds().reduced(24, 18); close.setBounds(r.removeFromTop(40).removeFromRight(36)); auto foot = r.removeFromBottom(34); r.removeFromBottom(10); length.setBounds(foot.removeFromRight(130)); foot.removeFromRight(8); fresh.setBounds(foot.removeFromRight(150)); for (auto [b, w] : { std::pair<Btn*, int> { &playB, 120 }, { &loop, 80 }, { &keep, 190 }, { &all, 160 } }) { b->setBounds(foot.removeFromLeft(w)); foot.removeFromLeft(8); }
    r.removeFromTop(44); area = r.removeFromTop(jmin(130, r.getHeight() / 3)); r.removeFromTop(48); list.setBounds(r);
}
static constexpr float colWave = 0.17f, colLen = 0.60f, colSound = 0.70f;
void PastPage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); if (! clip) return; auto& s = p.studio; const bool take = clip->take != File(), on = s.past.memory.on(); write(g, take ? T("Take zuschneiden") : T("Riff-Rückblick"), { 26, 18, 500, 40 }, 24, 2, paper);
    if (take) write(g, clip->take.getFileNameWithoutExtension(), { 530, 18, float(getWidth()) - 610, 40 }, 14, 0, soft, Justification::centredRight); else if (clip->length() > 0) write(g, T("Festgehalten:") + " " + clockText(clip->seconds()), { 530, 18, float(getWidth()) - 610, 40 }, 14, 0, soft, Justification::centredRight);
    auto b = Rectangle<float>(24, 62, float(getWidth()) - 48, 32); recess(g, b, 3); const bool said = s.message.isNotEmpty(), late = fresh.lit && ! take;
    write(g, said ? s.message : late ? T("Du hast weitergespielt. „Aktualisieren“ holt es dazu.") : take ? T("Ziehen wählt ein Stück, Scrollen vergrößert. Der ganze Take bleibt erhalten.") : T("Klick wählt eine Stelle, Ziehen ein eigenes Stück, Scrollen vergrößert. Lange Pausen fehlen."), b.reduced(12, 0), 14, 1, said && s.warning ? warn : paper);
    const auto t = area.toFloat(); recess(g, t, 3);
    if (clip->phrases.empty() && ! take) { write(g, on ? T("Noch nichts da. Spiel los, Glutkern hält es von selbst fest.") : T("Der Riff-Rückblick ist ausgeschaltet."), t, 16, 0, soft, Justification::centred); if (! on) return; }
    if (clip->length() > 0)
    {
        Graphics::ScopedSaveState keepState(g); g.reduceClipRegion(area); const auto w = t.reduced(0, 6); wave(g, w, (int64) viewA, (int64) viewB, soft.withAlpha(0.55f));
        if (selB > selA) { const float a = xAt(selA), e = jmax(a + 2, xAt(selB)); g.setColour(ember.withAlpha(0.20f)); g.fillRect(a, t.getY(), e - a, t.getHeight()); { Graphics::ScopedSaveState q(g); g.reduceClipRegion(Rectangle<float>(a, t.getY(), e - a, t.getHeight()).getSmallestIntegerContainer()); wave(g, w, (int64) viewA, (int64) viewB, glow); } g.setColour(ember); g.fillRect(a, t.getY(), 2.0f, t.getHeight()); g.fillRect(e - 2, t.getY(), 2.0f, t.getHeight()); }
        if (playing()) { g.setColour(paper); g.fillRect(xAt(playA + int64(s.player.position() * clip->rate)), t.getY(), 2.0f, t.getHeight()); }
    }
    if (clip->length() > 0 && ! take) { const auto low = Rectangle<float>(t.getX(), t.getBottom() + 3, t.getWidth(), 16); const auto at = [&](double i) { return Time(clip->timeAt((int64) i)).formatted("%H:%M"); }; write(g, at(viewA), low, 12, 0, soft); write(g, at(jmax(viewA, viewB - 1)), low, 12, 0, soft, Justification::centredRight); }
    if (getNumRows() > 0) { const float w = float(list.getVisibleRowWidth()), x = float(list.getX()), y = float(list.getY()) - 22; for (auto [n, c] : { std::pair<const char*, float> { "Gespielt um", 0.0f }, { "Stelle", colWave }, { "Dauer", colLen }, { "Gespielt mit", colSound } }) if (! take || c < colSound) write(g, T(n), { x + 12 + w * c, y, 240, 20 }, 12, 1, soft); }
}
void PastPage::paintListBoxItem(int row, Graphics& g, int w0, int h, bool)
{
    if (! clip || ! isPositiveAndBelow(row, getNumRows())) return; const auto& f = clip->phrases[(size_t) phraseOf(row)]; const bool c = selB > selA && f.a < selB && f.b > selA; const float w = float(w0); g.setColour(c ? ivory : Colours::black.withAlpha(0.20f)); g.fillRoundedRectangle({ 0, 1, w, float(h) - 3 }, 3); const auto ink = c ? night : paper, low = c ? night : soft;
    const auto cell = [&](const String& s, float a, float b, float size, int bold, Colour k) { write(g, s, { 12 + w * a, 0, w * (b - a) - 20, float(h) - 1 }, size, bold, k); }; cell(Time(clip->timeAt(f.a)).formatted("%H:%M:%S"), 0, colWave, 15, 1, ink); wave(g, { 12 + w * colWave, 5, w * (colLen - colWave) - 40, float(h) - 11 }, f.a, f.b, low.withAlpha(0.75f)); cell(clockText(jmax(1.0, double(f.b - f.a) / clip->rate)), colLen, colSound, 14, 1, ink);
    if (clip->take == File()) { const auto* m = clip->soundOf(f.a, f.b); cell(m == nullptr ? String() : m->sound.isEmpty() ? T("Neuer Sound") : m->sound, colSound, 1.0f, 13.5f, 0, low); }
}
String PastPage::getNameForRow(int r) { return clip && isPositiveAndBelow(r, getNumRows()) ? Time(clip->timeAt(clip->phrases[(size_t) phraseOf(r)].a)).formatted("%H:%M:%S") : String(); }
void PastPage::listBoxItemClicked(int r, const MouseEvent&) { pick(r, false); }
void PastPage::listBoxItemDoubleClicked(int r, const MouseEvent&) { pick(r, true); }
bool PastPage::keyPressed(const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { setVisible(false); return true; } if (k == KeyPress::spaceKey) { playB.onClick(); return true; } if (k == KeyPress::returnKey) { save(); return true; }
    if ((k == KeyPress::upKey || k == KeyPress::downKey) && getNumRows() > 0) { int now = -1; for (int i = 0; i < getNumRows() && now < 0; ++i) if (const auto& f = clip->phrases[(size_t) phraseOf(i)]; f.a < selB && f.b > selA) now = i; pick(jlimit(0, getNumRows() - 1, now + (k == KeyPress::downKey ? 1 : -1)), false); return true; } return false;
}
}
