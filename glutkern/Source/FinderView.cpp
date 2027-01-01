#include "FinderView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }

void FinderCard::show(const String& x, const String& y, bool on, bool l) { if (x == big && y == small && on == lit && l == letter) return; big = x; small = y; lit = on; letter = l; setTitle(big + ", " + small); repaint(); }
void FinderCard::paintButton(Graphics& g, bool over, bool down)      // wie eine grosse Taste: elfenbeinfarben, wenn sie gilt, darunter der Gluehfaden
{
    auto r = getLocalBounds().toFloat().reduced(2); if (down) r = r.translated(0, 1); const float alpha = isEnabled() ? 1.0f : 0.45f; g.setColour(Colours::black.withAlpha(0.30f * alpha)); g.fillRoundedRectangle(r.translated(0, 2), 7);
    if (lit) { g.setGradientFill(ColourGradient(ivory.brighter(0.15f), 0, r.getY(), ivory.darker(0.08f), 0, r.getBottom(), false)); g.fillRoundedRectangle(r, 7); } else { g.setGradientFill(ColourGradient(raised.brighter(over ? 0.18f : 0.07f).withAlpha(alpha), 0, r.getY(), raised.darker(0.12f).withAlpha(alpha), 0, r.getBottom(), false)); g.fillRoundedRectangle(r, 7); } g.setColour(Colours::white.withAlpha(lit ? 0.4f : 0.10f)); g.drawRoundedRectangle(r.reduced(0.5f), 7, 1);
    const auto ink = lit ? night : paper.withMultipliedAlpha(alpha), low = lit ? night.withAlpha(0.8f) : soft.withMultipliedAlpha(alpha); const float h = letter ? jmin(big.length() > 1 ? 64.0f : 130.0f, r.getHeight() * 0.5f) : 26; auto t = r.withSizeKeepingCentre(r.getWidth() - 40, h + 34); put(g, big, t.removeFromTop(h + 4), h, 2, ink, Justification::centred); g.setColour(low); g.setFont(ui::text(15, letter ? 1 : 0)); g.drawFittedText(small, t.toNearestInt(), Justification::centred, 2, 0.9f);
    if (letter) { const float w = 56, y = r.getBottom() - 16; Path q; q.startNewSubPath(r.getCentreX() - w / 2, y); q.lineTo(r.getCentreX() + w / 2, y); if (lit) { g.setColour(ember); g.strokePath(q, PathStrokeType(3, PathStrokeType::curved, PathStrokeType::rounded)); } else { g.setColour(Colours::black.withAlpha(0.5f)); g.strokePath(q, PathStrokeType(3, PathStrokeType::curved, PathStrokeType::rounded)); } }
}

FinderPage::FinderPage(GlutkernProcessor& pr) : p(pr), f(pr.finder)
{
    for (auto* c : std::initializer_list<Component*> { &here, &zero, &a, &b, &may[0], &may[1], &may[2], &may[3], &go, &betterA, &betterB, &same, &back, &end, &save, &take, &more, &fresh, &close }) addChildComponent(c); close.setVisible(true); close.quiet = true; close.onClick = [this] { setVisible(false); }; setWantsKeyboardFocus(true);
    here.onClick = [this] { scratch = false; sync(); }; zero.onClick = [this] { scratch = true; sync(); }; for (int i = 0; i < 4; ++i) { may[i].lamp = true; may[i].onClick = [this, i] { free ^= 1 << i; sync(); }; } go.onClick = [this] { begin(); };
    a.onClick = [this] { f.hear(f.stage() == SoundFinder::Done ? SoundFinder::Own : SoundFinder::A); sync(); }; b.onClick = [this] { f.hear(f.stage() == SoundFinder::Done ? SoundFinder::A : SoundFinder::B); sync(); };      // am Ende steht links der Sound von vorher
    betterA.onClick = [this] { f.answer(suche::First); sync(); }; betterB.onClick = [this] { f.answer(suche::Second); sync(); }; same.onClick = [this] { f.answer(suche::Same); sync(); }; back.onClick = [this] { f.back(); sync(); }; end.onClick = [this] { f.finish(); sync(); };
    save.onClick = [this] { f.hear(SoundFinder::A); if (saveAs) saveAs(); }; take.onClick = [this] { f.adopt(); setVisible(false); }; more.onClick = [this] { f.more(); sync(); }; fresh.onClick = [this] { f.reset(); open(); };
    for (auto* x : { &betterA, &betterB }) x->menu = [this, x] { midiMenu(p, *x, action::FinderTake); }; back.setTooltip(T("Zurück")); same.setTooltip(T("Auch wenn dir beide gleich gut oder gleich schlecht gefallen")); take.setTooltip(T("Ändert den geladenen Sound, aber keine Datei. Rückgängig holt ihn zurück."));
}
FinderPage::~FinderPage() { if (isVisible()) { f.pause(); p.showFinder = false; } }
void FinderPage::visibilityChanged() { if (! isVisible()) f.pause(); p.showFinder = isVisible(); }      // zu heisst: der eigene Sound klingt wieder
void FinderPage::open()
{
    if (f.stale()) f.reset(); file = p.presetFile; last = p.presetName; can[0] = f.possible(false); can[1] = f.possible(true); if (can[0] == 0) scratch = true; key.clear(); setVisible(true); toFront(true); if (isShowing()) grabKeyboardFocus(); sync();
}
void FinderPage::begin() { f.start(scratch, free & can[scratch ? 1 : 0]); sync(); }
String FinderPage::line() const
{
    if (! f.active()) return T("Du hörst immer zwei gleich laute Sounds und wählst den besseren. So findet Glutkern Schritt für Schritt zu deinem Wunschklang."); if (! f.ready()) return T("Die nächsten Sounds werden vorbereitet …");
    if (f.stage() == SoundFinder::Done) return T("Das ist der Fund. Vergleiche ihn mit vorher. Gesichert ist noch nichts.");
    return T("Spiel beide Male dasselbe und klick zum Umschalten auf A oder B. Dein eigener Sound bleibt unverändert.");
}
void FinderPage::sync()
{
    const auto st = f.stage(); const bool idle = st == SoundFinder::Idle, done = st == SoundFinder::Done, duel = ! idle && ! done, ready = f.ready(); const int c = can[scratch ? 1 : 0]; const auto h = f.hearing();
    for (auto* x : std::initializer_list<Component*> { &here, &zero, &go, &may[0], &may[1], &may[2], &may[3] }) x->setVisible(idle); a.setVisible(! idle); b.setVisible(! idle); for (auto* x : { &betterA, &betterB, &same, &end }) x->setVisible(duel); for (auto* x : { &save, &take, &more }) x->setVisible(done); back.setVisible(! idle); fresh.setVisible(! idle);
    here.setEnabled(can[0] != 0); here.show(T("Vom jetzigen Sound"), can[0] == 0 ? T("In diesem Sound ist nichts, was sich suchen lässt") : p.presetName.isEmpty() ? T("Neuer Sound") : p.presetName, ! scratch, false); zero.show(T("Von Grund auf"), T("Neuer Amp mit Box, Klangfarbe, Hall und Echo"), scratch, false); for (int i = 0; i < 4; ++i) { may[i].setEnabled(c >> i & 1); may[i].look((free & c) >> i & 1); } go.setEnabled((free & c) != 0);
    const auto word = [&](bool on) { return ! ready ? String(U8("…")) : on ? T("Klingt gerade") : T("Anhören"); }; if (done) { const bool own = h == SoundFinder::Own || h == SoundFinder::None; a.show(T("Vorher"), word(own), own, true); b.show(T("Gefunden"), word(h == SoundFinder::A), h == SoundFinder::A, true); } else { a.show("A", word(h == SoundFinder::A), h == SoundFinder::A, true); b.show("B", word(h == SoundFinder::B), h == SoundFinder::B, true); }
    for (auto* x : { &a, &b }) x->setEnabled(ready); for (auto* x : { &betterA, &betterB, &same, &save, &take, &more, &end }) x->setEnabled(ready); back.setEnabled(f.canGoBack()); betterA.look(false);
    const auto k = String(int(st)) + "|" + String(f.asked()) + "|" + String(int(ready)) + "|" + String(f.mostLeft()) + "|" + String(int(scratch)); if (k == key) return; key = k; found = f.changes(); resized(); repaint();
}
void FinderPage::tick()
{
    if (! isVisible()) return; if (p.presetFile != file || p.presetName != last) { f.reset(); setVisible(false); return; } sync();      // gesichert oder ein anderes Preset geladen
}
bool FinderPage::keyPressed(const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { setVisible(false); return true; } if (! f.active()) { if (k == KeyPress::returnKey && go.isEnabled()) { begin(); return true; } return false; } const auto c = CharacterFunctions::toLowerCase(k.getTextCharacter()); const bool duel = f.stage() != SoundFinder::Done;
    if (k == KeyPress::leftKey || c == 'a') a.onClick(); else if (k == KeyPress::rightKey || c == 'b') b.onClick(); else if (k == KeyPress::spaceKey) f.flip(); else if (k == KeyPress::returnKey && duel) f.take(); else if (c == '0' && duel) f.answer(suche::Same); else if (k == KeyPress::backspaceKey) f.back(); else return false; sync(); return true;
}
void FinderPage::resized()
{
    auto r = getLocalBounds().reduced(24, 18); auto top = r.removeFromTop(40); close.setBounds(top.removeFromRight(36)); top.removeFromRight(12); fresh.setBounds(top.removeFromRight(130).reduced(0, 4)); note = r.removeFromTop(26); r.removeFromTop(14); steps = r.removeFromTop(26);
    auto foot = r.removeFromBottom(44); const int gap = 20;
    if (f.stage() == SoundFinder::Idle)
    {
        auto w = getLocalBounds().withSizeKeepingCentre(jmin(900, getWidth() - 60), 380).translated(0, 40); auto c = w.removeFromTop(150); here.setBounds(c.removeFromLeft((c.getWidth() - gap) / 2)); c.removeFromLeft(gap); zero.setBounds(c); w.removeFromTop(28); steps = w.removeFromTop(24); w.removeFromTop(8); auto m = w.removeFromTop(44); const int mw = (m.getWidth() - 3 * 10) / 4; for (auto& x : may) { x.setBounds(m.removeFromLeft(mw)); m.removeFromLeft(10); } w.removeFromTop(36); go.setBounds(w.removeFromTop(48).withSizeKeepingCentre(260, 48)); return;
    }
    r.removeFromTop(12); const bool done = f.stage() == SoundFinder::Done; r.removeFromBottom(14); list = {}; if (done) { list = r.removeFromBottom(jlimit(60, 170, r.getHeight() / 3)); r.removeFromBottom(16); } auto choice = r.removeFromBottom(done ? 0 : 48); r.removeFromBottom(done ? 0 : 14);
    auto left = r.removeFromLeft((r.getWidth() - gap) / 2); r.removeFromLeft(gap); a.setBounds(left); b.setBounds(r); const int cw = (choice.getWidth() - 2 * gap) / 3; betterA.setBounds(choice.removeFromLeft(cw)); choice.removeFromLeft(gap); betterB.setBounds(choice.removeFromRight(cw)); choice.removeFromRight(gap); same.setBounds(choice);
    back.setBounds(foot.removeFromLeft(44).reduced(0, 3)); foot.removeFromLeft(12); if (done) { save.setBounds(foot.removeFromRight(260)); foot.removeFromRight(12); take.setBounds(foot.removeFromRight(260)); foot.removeFromRight(12); more.setBounds(foot.removeFromRight(210)); } else end.setBounds(foot.removeFromRight(220));
}
void FinderPage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); put(g, "Sound-Finder", { 26, 18, 500, 40 }, 24, 2, paper); put(g, line(), note.toFloat().translated(2, 0), 15, 0, soft);
    if (! f.active()) { put(g, T("Das darf sich ändern"), steps.toFloat(), 15, 1, paper); return; }
    // Abschnitte: Amp, Box, Feinschliff. Der laufende traegt den Gluehfaden.
    float x = float(steps.getX()) + 2; const std::pair<SoundFinder::Stage, const char*> st[] { { SoundFinder::Amp, "Amp" }, { SoundFinder::Box, "Box" }, { SoundFinder::Fine, "Feinschliff" } };
    for (auto [s, n] : st) if (f.stageUsed(s)) { const auto t = T(n); const float w = GlyphArrangement::getStringWidth(text(15, 1), t); const bool now = f.stage() == s; put(g, t, { x, float(steps.getY()), w + 4, 20 }, 15, 1, now ? paper : f.stage() > s ? soft : soft.withAlpha(0.5f)); Path q; q.startNewSubPath(x, float(steps.getBottom()) - 2); q.lineTo(x + w, float(steps.getBottom()) - 2); if (now) strand(g, q, 2); else if (f.stage() > s) { g.setColour(ember.withAlpha(0.45f)); g.strokePath(q, PathStrokeType(2)); } x += w + 26; }
    if (f.stage() != SoundFinder::Done) { put(g, T("Vergleich") + " " + String(f.asked() + 1) + ", " + T("höchstens noch") + " " + String(jmax(0, f.mostLeft() - 1)), steps.toFloat(), 14, 0, soft, Justification::centredRight); return; }
    put(g, String(f.asked()) + " " + T("Antworten"), steps.toFloat(), 14, 0, soft, Justification::centredRight); auto r = list.toFloat(); recess(g, r, 3); r = r.reduced(14, 8); put(g, T(f.fromScratch() ? "So ist der Fund eingestellt" : "Das ist anders als vorher"), r.removeFromTop(20), 13, 1, soft); g.setColour(paper); g.setFont(text(15)); g.drawFittedText(found.isEmpty() ? T("Nichts. Dein Sound war schon der beste.") : found.joinIntoString(",  "), r.toNearestInt(), Justification::topLeft, jmax(1, int(r.getHeight() / 19)), 0.85f);
}
} // namespace ui
