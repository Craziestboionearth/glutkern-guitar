#include "GriffbrettView.h"
using namespace juce;
using namespace griffbrett;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static float widthOf(const String& s, float h, int w) { return GlyphArrangement::getStringWidth(text(h, w), s); }
static constexpr int Quick = 9;      // so viele Akkordarten stehen als Taste da, alle anderen im Menue

NeckView::NeckView(GlutkernProcessor& pr) : p(pr), s(pr.neck)
{
    for (auto* b : { &scale, &chord, &root, &kind, &prev, &next, &listen, &names, &tune, &close }) addAndMakeVisible(b); close.quiet = prev.quiet = next.quiet = true; listen.lamp = true;
    scale.onClick = [this] { setMode(false); }; chord.onClick = [this] { setMode(true); }; root.onClick = root.menu = [this] { choose(root, rootMenu(), [this](int r) { setRoot(r - 1); }); }; kind.onClick = kind.menu = [this] { choose(kind, kindMenu(), [this](int r) { setKind(r - 1); }); }; tune.onClick = tune.menu = [this] { choose(tune, tuningMenu(), [this](int r) { setTuning(r); }); };
    prev.onClick = [this] { s.step(-1); refresh(); }; next.onClick = [this] { p.perform(action::NeckNext); refresh(); }; next.menu = [this] { midiMenu(p, next, action::NeckNext); }; names.onClick = [this] { s.degrees = ! s.degrees; s.changed(); refresh(); }; listen.onClick = [this] { s.listen = ! s.listen; s.changed(); hear(-1); refresh(); }; close.onClick = [this] { p.showNeck = false; };
    next.setTooltip(T("Nächste Lage oder nächster Griff. Rechtsklick → MIDI lernen.")); names.setTooltip(T("Umschalten zwischen Notennamen und Intervallen")); listen.setTooltip(T("Zeigt, wo der Ton liegt, den du gerade spielst. Geht mit einzelnen Tönen.")); tune.setTooltip(T("Stimmung und Linkshänder")); root.setTooltip(T("Grundton. Du kannst ihn auch auf dem Griffbrett anklicken.")); refresh();
}
void NeckView::choose(Btn& b, PopupMenu m, std::function<void(int)> f) { Component::SafePointer<NeckView> v(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(b), [v, f](int r) { if (v && r > 0) f(r); }); }
PopupMenu NeckView::rootMenu() const { PopupMenu m; const auto ts = tonesOf((s.chordMode ? chords()[(size_t) s.chord] : scales()[(size_t) s.scale]).tones); for (int i = 0; i < 12; ++i) m.addItem(i + 1, spell(i, ts).root(), true, i == s.root); return m; }
PopupMenu NeckView::kindMenu() const { PopupMenu m; if (s.chordMode) for (int i = 0; i < (int) chords().size(); ++i) m.addItem(i + 1, chordLabel(i), true, i == s.chord); else for (int i = 0; i < (int) scales().size(); ++i) m.addItem(i + 1, T(scales()[(size_t) i].name), true, i == s.scale); return m; }
PopupMenu NeckView::tuningMenu() const
{
    PopupMenu m; auto* g = p.guitars.active(); m.addItem(1, g ? T("Wie die Gitarre:") + " " + p.guitars.fullName(*g) : T("Standard, solange kein Gitarren-Profil aktiv ist"), true, s.own.empty()); m.addSeparator(); int i = 0; const auto& all = gitarre::tunings();
    for (int n : { 6, 7, 8 }) { PopupMenu x; i = 0; bool here = false; for (auto& t : all) { ++i; if ((int) t.notes.size() == n) { const bool on = s.own == t.notes; here = here || on; x.addItem(100 + i, T(t.name), true, on); } } m.addSubMenu(String(n) + " " + T("Saiten"), x, true, nullptr, here); }
    m.addSeparator(); m.addItem(2, T("Linkshänder"), true, s.left); return m;
}
void NeckView::setRoot(int r) { if (s.root == r) return; s.root = r; s.pick = -1; if (s.chordMode) s.at = jmin(s.at, s.count() - 1); s.changed(); refresh(); }
void NeckView::setKind(int k) { if (s.chordMode) { s.chord = k; s.at = s.at < 0 ? -1 : 0; } else { s.scale = k; s.pick = -1; s.at = jmin(s.at, s.count() - 1); } s.changed(); refresh(); }
void NeckView::setMode(bool c)
{
    if (s.chordMode == c) return; if (c && s.pick >= 0) { const auto t = triads(s.root, s.scale); if (s.pick < (int) t.size()) { s.root = t[(size_t) s.pick].root; s.chord = t[(size_t) s.pick].chord; } }      // der hervorgehobene Dreiklang wird zum Akkord, dessen Griffe man sieht
    s.pick = -1; s.chordMode = c; s.at = c && s.count() > 0 ? 0 : -1; s.changed(); refresh();
}
void NeckView::setTuning(int r) { if (r == 1) s.own.clear(); else if (r == 2) s.left = ! s.left; else if (isPositiveAndBelow(r - 101, (int) gitarre::tunings().size())) s.own = gitarre::tunings()[size_t(r - 101)].notes; s.at = jmin(s.at, s.count() - 1); s.changed(); refresh(); }
void NeckView::pickChip(int i) { if (s.chordMode) setKind(i); else { s.pick = s.pick == i ? -1 : i; refresh(); } }

void NeckView::refresh()
{
    tuning = s.tuning(); frets = s.frets(); shift = s.shift(); const auto sounding = s.sounding(); for (auto& m : marks) m = {}; const auto ts = tonesOf((s.chordMode ? chords()[(size_t) s.chord] : scales()[(size_t) s.scale]).tones); const auto sp = spell(s.root, ts); const auto tr = s.chordMode ? std::vector<Triad>() : triads(s.root, s.scale); if (s.pick >= (int) tr.size()) s.pick = -1;
    info.clear(); for (auto& t : ts) { auto& m = marks[(s.root + t.semi) % 12]; m.text = s.degrees ? degree(t) : sp.name(t); m.role = t.semi == 0 ? 3 : 1; info << (info.isEmpty() ? "" : "  ") << (s.degrees ? degree(t) : sp.name(t)); }
    if (s.pick >= 0) { for (auto& m : marks) m.role = jmin(1, m.role); const auto& c = tr[(size_t) s.pick]; const auto ct = tonesOf(chords()[(size_t) c.chord].tones); const auto cs = spell(c.root, ct); for (auto& t : ct) { auto& m = marks[(c.root + t.semi) % 12]; if (m.text.isEmpty() || s.degrees) m.text = s.degrees ? degree(t) : cs.name(t); m.role = t.semi == 0 ? 3 : 2; } }
    place = { 0, frets }; shape = {}; where = T("Ganzes Griffbrett");
    if (s.chordMode) { const auto l = shapes(sounding, frets, s.root, s.chord); if (s.at >= (int) l.size()) s.at = (int) l.size() - 1; if (s.at >= 0) { shape = l[(size_t) s.at]; where = T("Griff") + " " + String(s.at + 1) + " / " + String((int) l.size()); } else if (l.empty()) where = T("Kein bequemer Griff"); prev.setEnabled(! l.empty()); }
    else { const auto l = places(sounding, frets, s.root, s.scale, s.tuned() ? -p.tune().low() : 0, p.tune().limit); if (s.at >= (int) l.size()) s.at = (int) l.size() - 1; if (s.at >= 0) { place = l[(size_t) s.at]; place.to = jmin(place.to, frets); where = T("Lage") + " " + String(s.at + 1) + " / " + String((int) l.size()); } prev.setEnabled(! l.empty()); } next.setEnabled(prev.isEnabled());
    scale.look(! s.chordMode); chord.look(s.chordMode); listen.look(s.listen); root.setButtonText(sp.root()); kind.setButtonText(s.chordMode ? chordLabel(s.chord) : T(scales()[(size_t) s.scale].name)); names.setButtonText(s.degrees ? "Intervalle" : "Notennamen"); auto* g = p.guitars.active(); tune.setButtonText((s.own.empty() && g ? g->name + ", " : String()) + gitarre::tuningName(tuning) + (tuning.size() != 6 ? ", " + String((int) tuning.size()) + " " + T("Saiten") : String()));
    if (shift != 0) info << "      " << T("Transponieren ist eingerechnet:") << " " << (shift > 0 ? "+" : "") << String(shift).replaceCharacter('-', 0x2212); if (s.tuned()) info << "      Tuning: " << gk::Tune::name(p.tune().mode);
    const int want = s.chordMode ? Quick : (int) tr.size(); while (chips.size() > want) chips.removeLast(); while (chips.size() < want) { const int i = chips.size(); auto* b = chips.add(new Btn("")); addAndMakeVisible(b); b->onClick = [this, i] { pickChip(i); }; }
    for (int i = 0; i < want; ++i) { chips[i]->setButtonText(s.chordMode ? chordLabel(i) : tr[(size_t) i].name); chips[i]->look(s.chordMode ? i == s.chord : i == s.pick); chips[i]->setTooltip(s.chordMode ? String() : T("Töne dieses Akkords in der Tonleiter hervorheben")); }
    key = p.guitars.activeId + "/" + String(p.guitars.changes) + "/" + String(shift) + "/" + tuneKey() + "/" + String(s.at) + "/" + String(s.loads); resized(); repaint();
}
void NeckView::resized()
{
    auto r = getLocalBounds().reduced(14, 9); if (r.getWidth() < 200) return; const bool tight = r.getHeight() < 250; auto top = r.removeFromTop(tight ? 26 : 30); const auto take = [&](Component& c, int w, int gap) { c.setBounds(top.removeFromLeft(w)); top.removeFromLeft(gap); };
    take(scale, 100, 4); take(chord, 84, 14); take(root, 52, 4); take(kind, 178, 14); take(prev, 28, 2); spotText = top.removeFromLeft(138); top.removeFromLeft(2); take(next, 28, 14); close.setBounds(top.removeFromRight(30)); top.removeFromRight(6); const auto right = [&](Component& c, int w) { c.setBounds(top.removeFromRight(w)); top.removeFromRight(6); }; right(tune, jmin(260, top.getWidth() - 210)); right(names, 104); right(listen, jmin(112, top.getWidth()));
    r.removeFromTop(tight ? 4 : 8); auto row = r.removeFromTop(tight ? 22 : 26); int w = s.chordMode ? 96 : 66; auto c = row.removeFromRight(chips.size() * (w + 4)); for (auto* b : chips) { b->setBounds(c.removeFromLeft(w)); c.removeFromLeft(4); } infoText = row.withTrimmedLeft(4); r.removeFromTop(tight ? 4 : 10); board = r.toFloat();
}

// ---- Masse: die Buende werden zum Korpus hin enger, aber weniger als am echten Hals, sonst passt oben kein Ton mehr hinein
float NeckView::xOf(int f) const
{
    const float names = 30, open = 36, a = board.getX() + names + open, w = board.getWidth() - names - open - 4; const double k = 1.0 / 30, q = (1 - std::exp2(-k * f)) / (1 - std::exp2(-k * frets)); const float x = f < 0 ? board.getX() + names : a + w * float(q); return s.left ? board.getX() + board.getRight() - x : x;
}
Point<float> NeckView::spot(int str, int f) const { const float top = board.getY() + 2, h = (board.getHeight() - 18) / float(jmax(1, (int) tuning.size())); return { (xOf(f - 1) + xOf(f)) / 2, top + h * (float((int) tuning.size() - 1 - str) + 0.5f) }; }
std::pair<int, int> NeckView::at(Point<float> q) const { if (! board.withTrimmedBottom(16).contains(q)) return { -1, -1 }; const int n = (int) tuning.size(), str = n - 1 - jlimit(0, n - 1, int((q.y - board.getY() - 2) / (board.getHeight() - 18) * float(n))); for (int f = 0; f <= frets; ++f) if (Range<float>::between(xOf(f - 1), xOf(f)).contains(q.x)) return { str, f }; return { -1, -1 }; }
void NeckView::mouseMove(const MouseEvent& e) { const bool on = at(e.position).first >= 0; setMouseCursor(on ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }
void NeckView::mouseUp(const MouseEvent& e) { if (const auto [str, f] = at(e.position); str >= 0 && ! e.mods.isPopupMenu()) setRoot((((tuning[(size_t) str] + shift + s.extra(str, f) + f) % 12) + 12) % 12); }
String NeckView::getTooltip() { return at(getMouseXYRelative().toFloat()).first >= 0 ? T("Klick macht diesen Ton zum Grundton") : String(); }

void NeckView::hear(int n) { if (n == heard) return; heard = n; repaint(board.toNearestInt().expanded(2)); }
void NeckView::tick()
{
    if (! isVisible()) return; if (key != p.guitars.activeId + "/" + String(p.guitars.changes) + "/" + String(s.shift()) + "/" + tuneKey() + "/" + String(s.at) + "/" + String(s.loads)) refresh(); if (! s.listen || ++beat % 2 != 0) return;
    const int n = p.engine.tuner.analyse().note; if (n >= 0 && n == last) { wait = 0; hear(n); } else if (n < 0 && ++wait > 7) hear(-1); last = n;      // erst zweimal derselbe Ton zaehlt, kurze Luecken loeschen ihn nicht
}

// ---- Zeichnen
void NeckView::paint(Graphics& g)
{
    recess(g, getLocalBounds().toFloat().withTrimmedBottom(1), 6); put(g, where, spotText.toFloat(), 14, 1, s.at >= 0 ? glow : soft, Justification::centred); put(g, info, infoText.toFloat(), 14.5f, 1, soft);
    const int n = (int) tuning.size(); if (n == 0 || board.getHeight() < 60) return; const float h = (board.getHeight() - 18) / float(n), y0 = board.getY() + 2, y1 = y0 + h * float(n); const auto wood = Rectangle<float>::leftTopRightBottom(jmin(xOf(0), xOf(frets)), y0, jmax(xOf(0), xOf(frets)), y1);
    g.setColour(raised); g.fillRoundedRectangle(wood, 2); g.setColour(Colours::white.withAlpha(0.03f)); g.fillRect(wood.withHeight(wood.getHeight() / 2));
    if (s.at >= 0 && ! s.chordMode) { const float a = xOf(place.from - 1), b = xOf(place.to); g.setColour(ember.withAlpha(0.10f)); g.fillRect(Rectangle<float>::leftTopRightBottom(jmin(a, b), y0, jmax(a, b), y1)); }
    const auto dot = [&](int f, float y) { g.setColour(soft.withAlpha(0.22f)); g.fillEllipse(Rectangle<float>(9, 9).withCentre({ (xOf(f - 1) + xOf(f)) / 2, y })); }; for (int f = 1; f <= frets; ++f) { const int k = f % 12; if (k == 0) { dot(f, y0 + (y1 - y0) / 3); dot(f, y0 + (y1 - y0) * 2 / 3); } else if (k == 3 || k == 5 || k == 7 || k == 9) dot(f, (y0 + y1) / 2); if (k == 0 || k == 3 || k == 5 || k == 7 || k == 9) put(g, String(f), { (xOf(f - 1) + xOf(f)) / 2 - 20, y1 + 1, 40, 15 }, 12, 1, soft, Justification::centred); }
    for (int f = 1; f <= frets; ++f) { g.setColour(soft.withAlpha(0.35f)); g.fillRect(xOf(f) - 0.75f, y0, 1.5f, y1 - y0); } g.setColour(ivory); g.fillRect(xOf(0) - 2, y0, 4.0f, y1 - y0);
    for (int i = 0; i < n; ++i) { const float y = spot(i, 0).y, w = 0.9f + 0.25f * float(n - 1 - i); g.setColour(ivory.withAlpha(0.45f)); g.fillRect(jmin(xOf(-1), xOf(frets)), y - w / 2, std::abs(xOf(frets) - xOf(-1)), w); const float x = xOf(-1); put(g, gitarre::noteName(tuning[(size_t) i]), { s.left ? x + 2 : x - 30, y - 9, 28, 18 }, 14, 1, soft, Justification::centred); }
    const float size = jmin(h - 3, 25.0f); const auto badge = [&](Point<float> c, const String& t, Colour fill, Colour ink, float a) { const auto r = Rectangle<float>(jmax(size, jmin(size * 1.35f, widthOf(t, size * 0.56f, 2) + 8)), size).withCentre(c); g.setColour(fill.withMultipliedAlpha(a)); g.fillRoundedRectangle(r, size / 2); if (a > 0.5f || fill == raised) put(g, t, r, size * 0.56f, 2, ink.withMultipliedAlpha(a), Justification::centred); };
    for (int i = 0; i < n; ++i) for (int f = 0; f <= frets; ++f)
    {
        const auto& m = marks[(((tuning[(size_t) i] + shift + s.extra(i, f) + f) % 12) + 12) % 12]; if (m.role == 0) continue; const bool grip = ! shape.fret.empty(), in = grip ? shape.fret[(size_t) i] == f : f >= place.from && f <= place.to; const float a = ! in ? (grip ? 0.16f : 0.22f) : s.pick >= 0 && m.role == 1 ? 0.35f : 1.0f; badge(spot(i, f), m.text, m.role == 3 ? ember : m.role == 2 ? glow : ivory, night, a);
    }
    if (! shape.fret.empty()) for (int i = 0; i < n; ++i) if (shape.fret[(size_t) i] < 0) { const auto c = spot(i, 0); const float k = size * 0.22f; Path q; q.startNewSubPath(c.x - k, c.y - k); q.lineTo(c.x + k, c.y + k); q.startNewSubPath(c.x + k, c.y - k); q.lineTo(c.x - k, c.y + k); g.setColour(night); g.fillEllipse(Rectangle<float>(size, size).withCentre(c)); g.setColour(soft); g.strokePath(q, PathStrokeType(2)); }
    // Gespielter Ton: ein Ring an jeder Stelle, an der er liegt. Gehoert er nicht dazu, steht sein Name im Ring
    if (heard >= 0) for (int i = 0; i < n; ++i) { const int f = heard - tuning[(size_t) i]; if (f < 0 || f > frets) continue; const auto c = spot(i, f); const int rings = heard + shift + s.extra(i, f); const bool good = marks[((rings % 12) + 12) % 12].role > 0; if (! good) badge(c, gitarre::noteName(rings), raised, warn, 1); const auto ring = Rectangle<float>(size + 5, size + 5).withCentre(c); g.setColour((good ? glow : warn).withAlpha(0.25f)); g.drawEllipse(ring.expanded(2), 4); g.setColour(good ? Colours::white : warn); g.drawEllipse(ring, 2); }
}
} // namespace ui
