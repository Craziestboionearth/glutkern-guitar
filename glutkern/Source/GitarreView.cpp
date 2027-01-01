#include "GitarreView.h"
using namespace juce;
using namespace gitarre;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static void rule(Graphics& g, float x, float y0, float y1) { g.setColour(Colours::black.withAlpha(0.38f)); g.fillRect(x, y0, 1.0f, y1 - y0); g.setColour(Colours::white.withAlpha(0.12f)); g.fillRect(x + 1, y0, 1.0f, y1 - y0); }
static String signedDb(float v) { return (v > 0 ? "+" : "") + String(v, 1).replaceCharacter('-', 0x2212) + " dB"; }
static constexpr int Row = 38, Side = 208, FormW = 420;

GuitarPage::GuitarPage(GlutkernProcessor& pr) : p(pr)
{
    for (auto* c : std::initializer_list<Component*> { &close, &go, &use, &del, &add, &prev, &again, &skip, &quit, &name, &note, &label }) addChildComponent(c);
    close.quiet = true; close.setVisible(true); close.onClick = [this] { leave(); }; go.look(true); use.lamp = true; go.onClick = [this] { if (p.guitars.session) leaveSession(); else measure(); }; use.onClick = [this] { p.guitars.use(id == p.guitars.activeId ? String() : id); }; del.onClick = [this] { erase(); };
    add.onClick = [this] { auto& a = p.guitars.all; int n = (int) a.size() + 1; const auto taken = [&](const String& s) { for (auto& g : a) if (g.name == s) return true; return false; }; while (taken(T("Gitarre") + " " + String(n))) ++n; a.push_back(Guitar::fresh(T("Gitarre") + " " + String(n))); id = a.back().id; p.guitars.save(a.back()); stale = true; tick(); name.grabKeyboardFocus(); name.selectAll(); };
    prev.onClick = [this] { if (auto& s = p.guitars.session) s->back(); }; again.onClick = [this] { if (auto& s = p.guitars.session) s->repeat(); }; skip.onClick = [this] { if (auto& s = p.guitars.session) s->next(); }; quit.onClick = [this] { leaveSession(); };
    for (auto* e : { &name, &note, &label }) { e->setColour(TextEditor::backgroundColourId, night); e->setColour(TextEditor::outlineColourId, Colours::transparentBlack); e->setColour(TextEditor::focusedOutlineColourId, glow); e->setColour(TextEditor::textColourId, paper); e->setSelectAllWhenFocused(false); e->setJustification(Justification::centredLeft); e->onReturnKey = [this] { grabKeyboardFocus(); }; e->onEscapeKey = [this] { grabKeyboardFocus(); }; e->onFocusLost = [this] { if (auto* g = shown()) { const auto n = name.getText().trim(), o = note.getText().trim(), v = label.getText().trim(), w = v == g->variantText() ? g->label : v; if ((n.isNotEmpty() && n != g->name) || o != g->note || w != g->label) { if (n.isNotEmpty()) g->name = n; g->note = o; g->label = w; changed(); } } }; }
    label.setFont(text(14)); label.setIndents(8, 0); label.setInputRestrictions(40); name.setFont(text(20, 2)); note.setFont(text(14)); name.setIndents(8, 0); note.setIndents(8, 0); name.setInputRestrictions(40); note.setInputRestrictions(120); note.setTextToShowWhenEmpty(T("Saitenstärke, Mensur, Tremolo …"), soft.withAlpha(0.6f)); setWantsKeyboardFocus(true);
}
GuitarPage::~GuitarPage() { p.guitars.hold(true); }
void GuitarPage::visibilityChanged() { p.guitars.hold(! isVisible()); }      // die Messung ruht, solange niemand die Anleitung sieht
Guitar* GuitarPage::shown() { return p.guitars.find(id); }
void GuitarPage::open() { if (shown() == nullptr) id = p.guitars.activeId; if (shown() == nullptr && ! p.guitars.all.empty()) id = p.guitars.all.front().id; if (p.guitars.session) id = p.guitars.session->guitar.id; stale = true; setVisible(true); toFront(true); tick(); grabKeyboardFocus(); }
void GuitarPage::leave() { if (p.guitars.session && p.guitars.session->done()) p.guitars.stop(); setVisible(false); }
bool GuitarPage::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { leave(); return true; } if (k == KeyPress::spaceKey && p.guitars.session) { if (p.guitars.session->done()) leaveSession(); else if (p.guitars.session->step().change) p.guitars.session->next(); return true; } return false; }
void GuitarPage::changed(bool store) { if (auto* g = shown()) { g->sync(); if (store) { p.guitars.save(*g); p.guitars.share(*g); } } stale = true; }
void GuitarPage::measure() { if (p.guitars.start(id)) { stale = true; tick(); grabKeyboardFocus(); } }
void GuitarPage::leaveSession() { p.guitars.stop(); stale = true; tick(); }
void GuitarPage::menu(Component& c, const PopupMenu& m, std::function<void(int)> f) { Component::SafePointer<GuitarPage> s(this); PopupMenu(m).showMenuAsync(PopupMenu::Options().withTargetComponent(c), [s, f](int r) { if (s && r > 0 && s->shown()) { f(r); s->changed(); } }); }
void GuitarPage::erase()
{
    auto* g = shown(); if (g == nullptr) return; Component::SafePointer<GuitarPage> s(this); AlertWindow::showAsync(MessageBoxOptions().withTitle(T("Profil in den Papierkorb legen?")).withMessage(p.guitars.fullName(*g)).withButton(T("In den Papierkorb")).withButton(T("Abbrechen")), [s, i = id](int r) { if (s && r == 1) { String next; for (auto* x : s->p.guitars.family(i)) if (x->id != i && next.isEmpty()) next = x->id; if (! s->p.guitars.remove(i)) return; s->id = next.isNotEmpty() ? next : s->p.guitars.all.empty() ? String() : s->p.guitars.all.front().id; s->stale = true; } });
}
void GuitarPage::tick()
{
    auto& r = p.guitars; const bool end = r.session && r.session->done(); if (stale || seen != r.changes || end != ended) { ended = end; refresh(); } if (! r.session) return; const auto& s = *r.session;
    const auto k = String(s.at) + "/" + String(s.col) + s.hint + String(int(s.level * 2)) + "/" + String(int(s.silence * 50)) + "/" + String(int(s.heard * 10)); if (k != key) { key = k; repaint(); } prev.setEnabled(s.at > 0 && ! end); skip.setButtonText(! end && s.step().change ? "Weiter" : U8("Überspringen"));
}
Btn* GuitarPage::chip(const String& t, Rectangle<int> r, bool lit, std::function<void()> f, bool lamp) { auto* b = chips.add(new Btn(t)); b->lamp = lamp; b->look(lit); b->onClick = std::move(f); b->setBounds(r); addAndMakeVisible(b); return b; }

void GuitarPage::refresh()
{
    stale = false; seen = p.guitars.changes; chips.clear(); labels.clear(); auto r = getLocalBounds().reduced(24, 18); if (r.getWidth() < 200) return; close.setBounds(r.getRight() - 36, 18, 36, 40); auto* g = shown(); const bool run = p.guitars.session != nullptr, end = run && p.guitars.session->done();
    for (auto* b : { &prev, &again, &skip }) b->setVisible(run && ! end); quit.setVisible(run && ! end); add.setVisible(! run); for (auto* c : std::initializer_list<Component*> { &use, &del, &name, &note }) c->setVisible(! run && g != nullptr); label.setVisible(! run && g != nullptr && p.guitars.family(id).size() > 1); go.setVisible(end || (! run && g != nullptr)); auto foot = r.removeFromBottom(36); r.removeFromTop(52);
    if (run)
    {
        prev.setBounds(foot.removeFromLeft(110)); foot.removeFromLeft(8); again.setBounds(foot.removeFromLeft(140)); foot.removeFromLeft(8); skip.setBounds(foot.removeFromLeft(140)); quit.setBounds(foot.removeFromRight(180)); go.setButtonText("Fertig"); go.setBounds(getLocalBounds().withSizeKeepingCentre(180, 40).withY(getHeight() - 58)); repaint(); return;
    }
    auto side = r.removeFromLeft(Side); const auto fam = p.guitars.family(id); std::vector<String> keys; for (auto& x : p.guitars.all) if (std::find(keys.begin(), keys.end(), x.family()) == keys.end()) keys.push_back(x.family());
    // ein Eintrag je Instrument, darunter eingerueckt die Varianten des gezeigten
    const int rows = (int) keys.size() + (g ? 2 : 1) + (fam.size() > 1 ? (int) fam.size() : 0), step = jlimit(22, 40, side.getHeight() / jmax(1, rows)); int y = side.getY();
    for (auto& k : keys)
    {
        const Guitar* first = nullptr; const Guitar* act = nullptr; for (auto& x : p.guitars.all) if (x.family() == k) { if (first == nullptr) first = &x; if (x.id == p.guitars.activeId) act = &x; } const bool here = g != nullptr && g->family() == k; auto* b = chip(first->name, { side.getX(), y, Side, step - 4 }, here, [this, i = (act ? act : first)->id, here] { if (! here) id = i; stale = true; }); if (act) b->setButtonText(U8("● ") + first->name); y += step; if (! here) continue;
        if (fam.size() > 1) for (auto* x : fam) { auto* v = chip(x->variantText(), { side.getX() + 18, y, Side - 18, step - 4 }, x->id == id, [this, i = x->id] { id = i; stale = true; }); if (x->id == p.guitars.activeId) v->setButtonText(U8("● ") + x->variantText()); y += step; }
        auto* v = chip("Neue Variante", { side.getX() + 18, y, Side - 18, step - 4 }, false, [] {}); v->quiet = true; v->setTooltip(T("Dieselbe Gitarre in anderer Stimmung oder mit anderen Saiten")); v->onClick = v->menu = [this, v] { variantMenu(*v); }; y += step;
    }
    add.setBounds(side.getX(), y, Side, step - 4);
    if (g == nullptr) { repaint(); return; } auto lf = foot.withTrimmedLeft(Side + 24); go.setButtonText(g->measured() ? "Neu einmessen" : "Einmessen"); go.setBounds(lf.removeFromLeft(170)); lf.removeFromLeft(8); use.setBounds(lf.removeFromLeft(210)); use.look(id == p.guitars.activeId); del.setBounds(lf.removeFromRight(150)); bool any = false; for (auto& s : g->sounds) any = any || s.want; go.setEnabled(any);
    r.removeFromLeft(24); r.removeFromBottom(12); auto f = r.removeFromLeft(FormW); r.removeFromLeft(28); form(*g, f); sounds(*g, r); repaint();
}
void GuitarPage::variantMenu(Btn& b)
{
    auto* g = shown(); if (g == nullptr) return; PopupMenu m, own; m.addSectionHeader(T("Andere Stimmung")); int i = 0; for (auto& t : tunings()) { ++i; if (t.notes.size() == g->tuning.size() && t.notes != g->tuning) m.addItem(i, T(t.name)); } m.addSeparator(); m.addItem(500, T("Gleiche Stimmung, andere Saiten"));
    std::vector<String> ids; for (auto& x : p.guitars.all) if (x.family() != g->family() && p.guitars.family(x.id).size() == 1) { ids.push_back(x.id); own.addItem(600 + (int) ids.size(), x.name, x.sameBuild(*g)); } if (! ids.empty()) m.addSubMenu(T("Vorhandenes Profil übernehmen"), own); if (p.guitars.family(id).size() > 1) m.addItem(501, T("Gezeigte Variante als eigene Gitarre abtrennen"));
    menu(b, m, [this, ids](int r) { auto& q = p.guitars; if (r == 501) q.detach(id); else if (r > 600) { if (q.join(ids[size_t(r - 601)], id)) id = ids[size_t(r - 601)]; } else { const auto n = r == 500 ? q.addVariant(id, {}, T("Andere Saiten")) : q.addVariant(id, tunings()[size_t(r - 1)].notes); if (n.isNotEmpty()) id = n; } });
}
void GuitarPage::form(Guitar& g, Rectangle<int> r)
{
    const bool many = p.guitars.family(g.id).size() > 1; const int row = jmin(Row, (r.getHeight() - 44 - (many ? 22 : 0)) / (many ? 11 : 10)); if (! label.hasKeyboardFocus(true)) label.setText(g.variantText(), false);
    if (! name.hasKeyboardFocus(true)) name.setText(g.name, false); if (! note.hasKeyboardFocus(true)) note.setText(g.note, false); name.setBounds(r.removeFromTop(36)); r.removeFromTop(8);
    const auto line = [&](const char* t) { auto q = r.removeFromTop(row); labels.push_back({ T(t), q.removeFromLeft(112), 0 }); return q.reduced(0, 3); }; const auto cell = [](Rectangle<int>& q, int w) { auto c = q.removeFromLeft(w); q.removeFromLeft(5); return c; };
    if (many) label.setBounds(line("Variante").withHeight(row - 8));
    { auto q = line("Stimmung"); auto* b = chip(tuningName(g.tuning), q, false, [] {}); b->onClick = b->menu = [this, b] { auto* x = shown(); if (x == nullptr) return; PopupMenu m; int i = 0; for (auto& t : tunings()) { ++i; if (t.notes.size() == x->tuning.size()) m.addItem(i, T(t.name), true, t.notes == x->tuning); } menu(*b, m, [this](int n) { shown()->tuning = tunings()[size_t(n - 1)].notes; }); }; }
    { auto q = line("Je Saite"); const int n = (int) g.tuning.size(), w = (q.getWidth() - 4 * (n - 1)) / n; for (int s = 0; s < n; ++s) { auto* b = chip(noteName(g.tuning[(size_t) s]), q.removeFromLeft(w), false, [] {}); q.removeFromLeft(4); b->setTooltip(T("Ton dieser Saite wählen")); b->onClick = b->menu = [this, b, s] { auto* x = shown(); if (x == nullptr || s >= (int) x->tuning.size()) return; const int now = x->tuning[(size_t) s]; PopupMenu m; for (int d = 5; d >= -7; --d) m.addItem(now + d, noteName(now + d) + String((now + d) / 12 - 1), true, d == 0); menu(*b, m, [this, s](int v) { shown()->tuning[(size_t) s] = v; }); }; } }
    { auto q = line("Notiz"); note.setBounds(q.withHeight(row - 8)); }
    if (many) labels.push_back({ T("Gilt für alle Varianten"), r.removeFromTop(22), 2 });
    { auto q = line("Saiten"); for (int n : { 6, 7, 8 }) { auto* c = chip(String(n), cell(q, 46), (int) g.tuning.size() == n, [this, n] { if (auto* x = shown(); x != nullptr && (int) x->tuning.size() != n) { for (auto& t : tunings()) if ((int) t.notes.size() == n) { x->tuning = t.notes; break; } changed(); } }); c->setEnabled(! many || (int) g.tuning.size() == n); } q.removeFromLeft(8); labels.push_back({ T("Bünde"), cell(q, 52), 0 });
      auto* b = chip(String(g.frets), cell(q, 52), false, [] {}); b->onClick = b->menu = [this, b] { PopupMenu m; for (int n = 19; n <= 27; ++n) m.addItem(n, String(n), true, shown() && shown()->frets == n); menu(*b, m, [this](int n) { shown()->frets = n; }); }; }
    const char* places[] { "Hals", "Mitte", "Steg" }; for (int i = 0; i < 3; ++i) { auto q = line(places[i]); auto* b = chip(pickupName(g.pickup[i]), q, false, [] {}); b->onClick = b->menu = [this, b, i] { PopupMenu m; for (int k = 0; k < NumPickups; ++k) m.addItem(k + 1, T(pickupName(k)), true, shown() && shown()->pickup[i] == k); menu(*b, m, [this, i](int k) { auto* x = shown(); const bool had = x->pickup[i] != None; x->pickup[i] = k - 1; if (had != (k - 1 != None)) x->defaultPositions(); }); }; }
    const auto flag = [&](const char* t, Rectangle<int> c, bool Guitar::* m) { chip(t, c, g.*m, [this, m] { if (auto* x = shown()) { x->*m = ! (x->*m); changed(); } }, true); };
    { auto q = line("Umschaltbar"); flag("Split", cell(q, 94), &Guitar::split); flag("Parallel", cell(q, 100), &Guitar::parallel); flag("Phase", cell(q, 94), &Guitar::phase); } { auto q = line("Eingebaut"); flag("Boost", cell(q, 94), &Guitar::boost); flag("Piezo", cell(q, 100), &Guitar::piezo); }
    { auto q = line("Regler"); const auto count = [&](const char* t, int Guitar::* m) { auto* b = chip(T(t) + ": " + String(g.*m), cell(q, 118), false, [] {}); b->onClick = b->menu = [this, b, m] { PopupMenu x; for (int n = 0; n <= 4; ++n) x.addItem(n + 1, String(n), true, shown() && shown()->*m == n); menu(*b, x, [this, m](int n) { shown()->*m = n - 1; }); }; }; count("Volume", &Guitar::volumes); count("Tone", &Guitar::tones); }
}
void GuitarPage::sounds(Guitar& g, Rectangle<int> r)
{
    labels.push_back({ T("Schalterstellungen"), r.removeFromTop(26), 1 }); labels.push_back({ T("Links, was im Schalter zusammen klingt. Rechts, was gemessen wird."), r.removeFromTop(20), 2 }); r.removeFromTop(4); const char* places[] { "Hals", "Mitte", "Steg" };
    const auto variants = [&](Rectangle<int> q, int mask) { int n = 0; for (auto& s : g.sounds) n += s.mask == mask; const int w = jmin(92, n ? (q.getWidth() - 4 * (n - 1)) / n : 0); for (size_t i = 0; i < g.sounds.size(); ++i) { const auto& s = g.sounds[i]; if (s.mask != mask) continue; auto* b = new SoundChip; chips.add(b); b->setButtonText(variantName(s.variant)); b->lamp = true; b->look(s.want); b->alert = g.stale(s) || s.clipped; b->value = g.stale(s) ? T("veraltet") : ! s.measured() ? T("offen") : String(s.t[Power].ok ? s.t[Power].level : s.t[Open].level, 1).replaceCharacter('-', 0x2212) + " dB"; b->setTooltip(T(g.stale(s) ? "Die Ausstattung hat sich seit der Messung geändert" : s.clipped ? "War bei der Messung übersteuert" : "Lampe an: wird beim Einmessen mitgemessen")); b->onClick = [this, i] { if (auto* x = shown(); x != nullptr && i < x->sounds.size()) { x->sounds[i].want = ! x->sounds[i].want; changed(); } }; b->setBounds(q.removeFromLeft(w)); q.removeFromLeft(4); addAndMakeVisible(b); } };
    for (size_t i = 0; i < g.positions.size(); ++i)
    {
        auto q = r.removeFromTop(36).reduced(0, 2); labels.push_back({ String((int) i + 1), q.removeFromLeft(20), 0 }); for (int k = 2; k >= 0; --k) if (g.pickup[k] != None) { chip(places[k], q.removeFromLeft(58), g.positions[i] >> k & 1, [this, i, k] { if (auto* x = shown(); x != nullptr && i < x->positions.size() && (x->positions[i] ^ 1 << k) != 0) { x->positions[i] ^= 1 << k; changed(); } }); q.removeFromLeft(4); }
        auto* d = chip(T("Stellung entfernen"), q.removeFromRight(26), false, [this, i] { if (auto* x = shown(); x != nullptr && i < x->positions.size()) { x->positions.erase(x->positions.begin() + (long) i); changed(); } }); d->icon = Btn::Cross; d->quiet = true; d->setTooltip(T("Stellung entfernen")); q.removeFromLeft(10); q.removeFromRight(4); bool dup = false; for (size_t k = 0; k < i; ++k) dup = dup || g.positions[k] == g.positions[i]; if (dup) labels.push_back({ T("gibt es schon"), q, 2 }); else variants(q, g.positions[i]);
    }
    if (g.piezo) { auto q = r.removeFromTop(36).reduced(0, 2); labels.push_back({ T("Piezo"), q.removeFromLeft(80), 0 }); variants(q.removeFromLeft(92), 0); }
    if ((int) g.positions.size() < MaxPositions && (g.pickup[0] || g.pickup[1] || g.pickup[2])) { chip("Stellung hinzufügen", r.removeFromTop(32).reduced(0, 2).removeFromLeft(170), false, [this] { if (auto* x = shown()) { int m = 0; for (int k : { 4, 5, 1, 6, 3, 2, 7 }) { bool ok = std::find(x->positions.begin(), x->positions.end(), k) == x->positions.end(); for (int i = 0; i < 3; ++i) ok = ok && ! ((k >> i & 1) && x->pickup[i] == None); if (ok) { m = k; break; } } if (m) { x->positions.push_back(m); changed(); } } })->setButtonText(U8("Stellung hinzufügen")); } r.removeFromTop(8); result = r;
    if (! g.measured()) return; auto low = result.removeFromBottom(32); const bool ref = p.guitars.isReference(g.id), act = g.id == p.guitars.activeId; const auto cell = [&](int w) { auto c = low.removeFromLeft(w); low.removeFromLeft(6); return c.reduced(0, 1); };
    if (! ref) { chip(T("Als Bezug"), cell(110), false, [this] { p.guitars.setReference(id); stale = true; })->setTooltip(T("Presets sind auf diese Gitarre abgestimmt, alle anderen werden ihr angeglichen")); auto* b = chip(T("Klang:") + " " + String(roundToInt(g.eq * 100)) + " %", cell(110), false, [] {}); b->setTooltip(T("Wie stark der Klang angeglichen wird. Der Pegel wird immer ganz angeglichen.")); b->onClick = b->menu = [this, b] { PopupMenu m; for (int v : { 100, 75, 50, 25, 0 }) m.addItem(v + 1, String(v) + " %", true, shown() && roundToInt(shown()->eq * 100) == v); menu(*b, m, [this](int v) { shown()->eq = float(v - 1) / 100; }); }; }
    if (act) { const int si = p.guitars.soundIndex(); auto* b = chip(si < 0 ? T("Alle Stellungen") : g.soundText(g.sounds[(size_t) si]), cell(150), false, [] {}); b->setTooltip(T("Für welche Schalterstellung der Ausgleich gerade gilt. Geht auch per MIDI.")); b->onClick = b->menu = [this, b] { auto* x = shown(); if (x == nullptr) return; PopupMenu m; const int now = p.guitars.soundIndex(); m.addItem(1, T("Alle Stellungen"), true, now < 0); for (size_t i = 0; i < x->sounds.size(); ++i) m.addItem(int(i) + 2, x->soundText(x->sounds[i]), x->usable(x->sounds[i]), now == (int) i); m.addSeparator(); m.addItem(900, T("Stellungen gleich laut"), true, x->even); menu(*b, m, [this](int v) { auto* y = shown(); if (v == 900) y->even = ! y->even; else if (v == 1) p.guitars.useSound(0, -1); else if (v - 2 < (int) y->sounds.size()) p.guitars.useSound(y->sounds[size_t(v - 2)].mask, y->sounds[size_t(v - 2)].variant); }); }; }
    if (const float t = p.guitars.gateThreshold(g); t < 0 && act) chip(T("Gate auf") + " " + String(roundToInt(t)).replaceCharacter('-', 0x2212) + " dB", cell(120), false, [this, t] { p.setGlobal(GGateThr, t); p.setGlobal(GGate, 1); })->setTooltip(T("Schaltet das globale Gate ein, knapp über dem gemessenen Grundrauschen")); result.removeFromBottom(6);
}
void GuitarPage::SoundChip::paintButton(Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced(1).withTrimmedBottom(1); const auto f = raised.brighter(over ? 0.12f : 0.03f); g.setColour(Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(r.translated(0, 1.6f), 3); if (down) r = r.translated(0, 1); g.setColour(f); g.fillRoundedRectangle(r, 3); lampDot(g, { r.getX() + 10, r.getCentreY() }, 2.8f, lit);
    auto t = r.withTrimmedLeft(19).withTrimmedRight(3); g.setColour(paper); g.setFont(ui::text(13, 1)); g.drawFittedText(T(getButtonText()), t.removeFromTop(t.getHeight() * 0.54f).toNearestInt(), Justification::bottomLeft, 1, 0.7f); g.setColour(alert ? warn : soft); g.setFont(ui::text(11.5f)); g.drawFittedText(value, t.toNearestInt(), Justification::topLeft, 1, 0.7f);
}

// ---- Zeichnen
void GuitarPage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); put(g, T("Gitarren-Profile"), { 26, 18, 400, 40 }, 24, 2, paper); if (p.guitars.session) { paintSession(g); return; } auto* x = shown();
    if (x == nullptr) { put(g, T("Leg deine Gitarre an, beschreib sie und miss sie ein. Danach passen alle Presets auch zu deinen anderen Gitarren."), getLocalBounds().toFloat().reduced(260, 200), 17, 0, soft, Justification::centred); return; }
    put(g, T("Profil, Ausstattung und Messung werden sofort gespeichert."), { 300, 18, float(getWidth()) - 380, 40 }, 13, 0, soft, Justification::centredRight); for (auto& l : labels) put(g, l.text, l.r.toFloat(), l.style == 1 ? 18.0f : l.style == 2 ? 12.5f : 14.0f, l.style == 1 ? 2 : l.style == 0 ? 1 : 0, l.style == 1 ? paper : soft); rule(g, float(24 + Side + 12), 72, float(getHeight() - 64)); rule(g, float(24 + Side + 24 + FormW + 14), 72, float(getHeight() - 64)); paintResult(g, *x);
}
String GuitarPage::verdict(Guitar& g)
{
    if (! g.measured()) for (auto& s : g.sounds) if (g.stale(s)) return T("Messung passt nicht mehr. Andere Stimmung? Leg links eine Variante an."); if (! g.measured()) return T("Noch nicht eingemessen. „Einmessen“ führt dich mit Tabs durch."); auto* ref = p.guitars.reference(); if (ref == nullptr) return T("Wähl eine eingemessene Gitarre als Bezug."); const int si = g.id == p.guitars.activeId ? p.guitars.soundIndex() : -1; const auto f = correct(g, *ref, si); if (ref->id == g.id && f.none()) return T("Bezugsgitarre: Presets klingen mit ihr unverändert.");
    return T("Ausgleich zu") + " " + p.guitars.fullName(*ref) + ": " + signedDb(f.gain) + (f.limited ? ", " + T("am Anschlag") : String());
}
void GuitarPage::paintResult(Graphics& g, Guitar& x)
{
    auto r = result.toFloat(); if (r.getHeight() < 60) return; put(g, verdict(x), r.removeFromTop(24), 14.5f, 1, x.measured() ? glow : soft); if (! x.measured() || r.getHeight() < 70) return; auto side = r.removeFromRight(170); r.removeFromRight(12); paintCurves(g, r, x);
    const Sound* s = nullptr; for (auto& q : x.sounds) if (s == nullptr && x.usable(q) && q.strings.size() == x.tuning.size()) s = &q; auto low = side.removeFromBottom(34); const float n = x.noiseFloor(); float hum = 0; for (auto& q : x.sounds) if (x.usable(q)) hum = jmax(hum, q.hum);
    if (n > -150) { put(g, T("Rauschen") + " " + String(roundToInt(n)).replaceCharacter('-', 0x2212) + " dB", low.removeFromTop(17), 12.5f, 0, soft); if (hum > 0) put(g, T("Netzbrummen") + " " + String(roundToInt(hum)) + " Hz", low, 12.5f, 0, warn); } if (s == nullptr || side.getHeight() < 60) return;
    put(g, T("Saiten im Vergleich"), side.removeFromTop(16), 12, 1, soft); recess(g, side, 3); auto b = side.reduced(6, 4); auto names = b.removeFromBottom(16); double mean = 0; for (float v : s->strings) mean += v / double(s->strings.size()); const float w = b.getWidth() / float(s->strings.size()); g.setColour(soft.withAlpha(0.35f)); g.fillRect(b.getX(), b.getCentreY(), b.getWidth(), 1.0f);
    for (size_t i = 0; i < s->strings.size(); ++i) { const float d = jlimit(-8.0f, 8.0f, float(s->strings[i] - mean)), h = b.getHeight() * 0.5f * d / 8; const auto c = Rectangle<float>(b.getX() + w * float(i) + w * 0.2f, b.getCentreY() - jmax(0.0f, h), w * 0.6f, jmax(1.5f, std::abs(h))); g.setColour(std::abs(d) > 4 ? warn : glow); g.fillRect(c); put(g, noteName(x.tuning[i]), { b.getX() + w * float(i), names.getY(), w, names.getHeight() }, 12, 1, soft, Justification::centred); }
}
void GuitarPage::paintCurves(Graphics& g, Rectangle<float> r, Guitar& x)
{
    recess(g, r, 3); auto in = r.reduced(8, 6); auto axis = in.removeFromBottom(15); const auto X = [&](double hz) { return in.getX() + in.getWidth() * float(std::log(hz / 60) / std::log(10500.0 / 60)); }; for (auto [hz, t] : { std::pair<double, const char*> { 100, "100" }, { 300, "300" }, { 1000, "1k" }, { 3000, "3k" }, { 10000, "10k" } }) { g.setColour(Colours::white.withAlpha(0.07f)); g.fillRect(X(hz), in.getY(), 1.0f, in.getHeight()); put(g, t, { X(hz) - 20, axis.getY(), 40, 15 }, 11, 0, soft, Justification::centred); }
    auto* ref = p.guitars.reference(); const int si = x.id == p.guitars.activeId ? p.guitars.soundIndex() : -1;
    // Mittel ueber Leersaiten und Powerchords, je Gitarre auf gleichen Gesamtpegel gebracht: so sieht man nur die Klangfarbe
    const auto curve = [&](const Guitar& q, int only, const Fix* f) { std::array<float, Bands> c; c.fill(-300); std::array<double, Bands> s {}; std::array<int, Bands> n {}; for (size_t i = 0; i < q.sounds.size(); ++i) if (q.usable(q.sounds[i]) && (only < 0 || (int) i == only)) for (int k : { (int) Open, (int) Power }) if (q.sounds[i].t[k].ok) for (size_t b = 0; b < Bands; ++b) if (q.sounds[i].t[k].sp[b] > -150) { s[b] += q.sounds[i].t[k].sp[b] - q.sounds[i].t[k].level; ++n[b]; } for (size_t b = 0; b < Bands; ++b) if (n[b]) c[b] = float(s[b] / n[b] + (f ? response(*f, bandHz((int) b)) : 0)); return c; };
    const auto a = curve(x, si, nullptr); float top = -200; for (float v : a) top = jmax(top, v); const auto draw = [&](const std::array<float, Bands>& c, Colour col, float w, bool dash) { Path q; bool on = false; for (int b = 0; b < Bands; ++b) { if (c[(size_t) b] < -150) { on = false; continue; } const Point<float> pt(X(bandHz(b)), jlimit(in.getY(), in.getBottom(), jmap(c[(size_t) b], top + 4, top - 62, in.getY(), in.getBottom()))); if (on) q.lineTo(pt); else q.startNewSubPath(pt); on = true; } PathStrokeType st(w, PathStrokeType::curved, PathStrokeType::rounded); if (dash) { const float d[] { 4, 4 }; Path o; st.createDashedStroke(o, q, d, 2); g.setColour(col); g.fillPath(o); } else { g.setColour(col); g.strokePath(q, st); } };
    float ly = in.getY(); const auto legend = [&](const String& t, Colour c) { put(g, t, { in.getX(), ly, in.getWidth() - 4, 15 }, 12, 1, c, Justification::centredRight); ly += 15; };
    if (ref != nullptr && ref->id != x.id) { const auto f = correct(x, *ref, si); draw(curve(*ref, -1, nullptr), soft, 1.4f, false); draw(a, glow, 2, false); draw(curve(x, si, &f), paper, 1.4f, true); legend(p.guitars.fullName(x), glow); legend(p.guitars.fullName(*ref), soft); legend(T("angeglichen"), paper); } else { draw(a, glow, 2, false); legend(p.guitars.fullName(x), glow); }
}

// ---- Messung
void GuitarPage::paintBody(Graphics& g, Rectangle<float> r, const Guitar& x, int mask, int variant)
{
    // Blick auf die Gitarre: Hals links, Steg rechts, die eingeschalteten Tonabnehmer leuchten
    recess(g, r, 6); auto b = r.reduced(16, 14); auto cap = b.removeFromBottom(24); const int n = (int) x.tuning.size(); const char* places[] { "Hals", "Mitte", "Steg" }; const float w = b.getWidth() / 3;
    for (int i = 0; i < 3; ++i)
    {
        if (x.pickup[i] == None) continue; const bool on = mask >> i & 1, wide = x.pickup[i] >= MiniHum; const auto q = Rectangle<float>(wide ? 54.0f : 28.0f, b.getHeight()).withCentre({ b.getX() + w * (float(i) + 0.5f), b.getCentreY() }); if (on) { g.setColour(ember.withAlpha(0.22f)); g.fillRoundedRectangle(q.expanded(9), 12); } g.setColour(on ? ivory : Colour(0xff39423f)); g.fillRoundedRectangle(q, wide ? 5.0f : 13.0f);
        const bool half = on && wide && variant == Split; if (half) { Graphics::ScopedSaveState z(g); g.reduceClipRegion(q.withWidth(q.getWidth() / 2).toNearestInt()); g.setColour(Colour(0xff39423f)); g.fillRoundedRectangle(q, 5.0f); }      // Split: nur eine Spule klingt
        for (int c = 0; c < (wide ? 2 : 1); ++c) for (int s = 0; s < n; ++s) { g.setColour(on && ! (half && c == 0) ? Colour(0xff5b4a2c) : Colour(0xff1f2624)); g.fillEllipse(Rectangle<float>(7, 7).withCentre({ q.getX() + q.getWidth() * (wide ? 0.3f + 0.4f * float(c) : 0.5f), q.getY() + q.getHeight() * (float(s) + 0.5f) / float(n) })); } put(g, T(places[i]), { b.getX() + w * float(i), cap.getY(), w, 24 }, 14, 1, on ? glow : soft, Justification::centred);
    }
    for (int s = 0; s < n; ++s) { g.setColour(Colour(0xffc9c6b8).withAlpha(0.55f)); g.fillRect(b.getX(), b.getY() + b.getHeight() * (float(s) + 0.5f) / float(n) - 0.5f, b.getWidth(), 0.8f + 0.22f * float(s)); }
}
void GuitarPage::paintTab(Graphics& g, Rectangle<float> r)
{
    const auto& s = *p.guitars.session; const auto& cs = s.step().cols; const auto& tune = s.guitar.tuning; const int n = (int) tune.size(); recess(g, r, 6); auto in = r.reduced(18, 16); auto names = in.removeFromLeft(34); const float gap = (in.getHeight() - 30) / float(n - 1), top = in.getY() + 4, w = in.getWidth() / float(jmax(1, (int) cs.size())); const auto Y = [&](int str) { return top + gap * float(n - 1 - str); };
    for (int i = 0; i < n; ++i) { g.setColour(soft.withAlpha(0.45f)); g.fillRect(in.getX(), Y(i) - 0.5f, in.getWidth(), 1.0f + 0.15f * float(n - 1 - i)); put(g, noteName(tune[(size_t) i]), { names.getX(), Y(i) - 10, 28, 20 }, 15, 1, soft, Justification::centred); } g.setColour(soft.withAlpha(0.6f)); g.fillRect(in.getX(), Y(n - 1), 1.5f, Y(0) - Y(n - 1)); g.fillRect(in.getRight() - 1.5f, Y(n - 1), 1.5f, Y(0) - Y(n - 1));
    for (int c = 0; c < (int) cs.size(); ++c)
    {
        const float x = in.getX() + w * (float(c) + 0.5f); const bool done = c < s.col, now = c == s.col; if (now) { g.setColour(ember.withAlpha(0.20f)); g.fillRoundedRectangle(x - jmin(w * 0.44f, 34.0f), top - 12, jmin(w * 0.88f, 68.0f), Y(0) - top + 24, 6); }
        const auto col = now ? glow : done ? Colour(0xff7fc79a) : paper; for (int i = 0; i < n; ++i) if (const int f = cs[(size_t) c].fret[(size_t) i]; f >= 0) { const auto q = Rectangle<float>(f > 9 ? 26.0f : 18.0f, 20).withCentre({ x, Y(i) }); g.setColour(night); g.fillRect(q); put(g, String(f), q, 19, 2, col, Justification::centred); }
        const float by = Y(0) + 13; if (cs[(size_t) c].mute) put(g, "P.M.", { x - 24, by, 48, 16 }, 12, 1, col, Justification::centred); else if (done) { Path k; k.startNewSubPath(x - 5, by + 7); k.lineTo(x - 1, by + 11); k.lineTo(x + 6, by + 3); g.setColour(col); g.strokePath(k, PathStrokeType(1.8f)); }
    }
}
void GuitarPage::paintSession(Graphics& g)
{
    const auto& s = *p.guitars.session; auto r = getLocalBounds().toFloat().reduced(24, 0).withTrimmedTop(64).withTrimmedBottom(66); auto bar = r.removeFromTop(8); recess(g, bar, 4); g.setColour(ember); g.fillRoundedRectangle(bar.reduced(1).withWidth(jmax(6.0f, (bar.getWidth() - 2) * s.progress())), 3); r.removeFromTop(12);
    if (s.done())
    {
        put(g, T("Fertig eingemessen"), r.removeFromTop(48), 32, 2, paper, Justification::centred); if (auto* x = p.guitars.find(s.guitar.id)) { put(g, verdict(*x), r.removeFromTop(28), 17, 1, glow, Justification::centred); r.removeFromTop(18); auto c = r.reduced(120, 0); paintCurves(g, c.withHeight(jmin(330.0f, c.getHeight())), *x); } return;
    }
    const auto& st = s.step(); const auto& snd = s.guitar.sounds[(size_t) st.sound]; int nth = 0, all = 0; for (size_t i = 0; i < s.steps.size(); ++i) if (s.steps[i].change) { ++all; if ((int) i <= s.at) ++nth; }
    auto info = r.removeFromTop(22); put(g, p.guitars.fullName(s.guitar) + ", " + T("Messung") + " " + String(nth) + "/" + String(all) + ": " + s.guitar.soundText(snd), info, 14.5f, 1, soft); put(g, T("noch etwa") + " " + String(s.minutesLeft()) + " min", info, 14.5f, 0, soft, Justification::centredRight);
    String head, sub; if (st.change)
    {
        head = snd.variant == Piezo ? T("Schalte auf Piezo") : T("Schalter auf") + " " + s.guitar.placeText(snd.mask) + (snd.variant != Normal ? ", " + T(variantName(snd.variant)) + " " + T("ein") : String()); if (snd.variant == Normal && (s.guitar.split || s.guitar.parallel || s.guitar.phase || s.guitar.boost)) head << ", " << T("alles andere aus"); const auto k = s.guitar.controlsText(); sub = (k.isEmpty() ? String() : k + ". ") + T("Schlag dann eine Saite an und lass sie klingen, es geht von selbst weiter.");
    }
    else { static const char* H[NumKinds] { "Leg die Hand flach auf die Saiten", "Schlag den Akkord viermal kräftig an", "Zupf die leeren Saiten einzeln", "Dasselbe am zwölften Bund", "Achtmal abgedämpft auf der tiefsten Saite", "Spiel vier Powerchords", "Derselbe Akkord, ganz leise" }; static const char* S[NumKinds] { "Zwei Sekunden Ruhe. So misst Glutkern Rauschen und Brummen.", "So fest, wie du je spielst. Dazwischen kurz klingen lassen.", "Normal stark, jede kurz klingen lassen. Die vorige Saite dabei abdämpfen.", "Normal stark, jede kurz klingen lassen. Die vorige Saite dabei abdämpfen.", "Handballen an den Steg, gleichmäßig und kräftig.", "Kräftig, jeden kurz stehen lassen.", "So sanft, wie du je spielst." }; head = T(H[st.kind]); sub = T(S[st.kind]); }
    r.removeFromTop(6); put(g, head, r.removeFromTop(42), 31, 2, paper); put(g, sub, r.removeFromTop(26), 16, 0, soft); r.removeFromTop(12); auto low = r.removeFromBottom(66); r.removeFromBottom(12); auto mid = r.withHeight(jmin(r.getHeight(), 330.0f));
    if (st.change) { if (snd.variant != Piezo) paintBody(g, mid.withSizeKeepingCentre(jmin(620.0f, mid.getWidth()), jmin(260.0f, mid.getHeight())), s.guitar, snd.mask, snd.variant); }
    else if (st.kind == Silence) { const auto c = mid.getCentre(); const float R = jmin(100.0f, mid.getHeight() * 0.42f); Path a, b; a.addCentredArc(c.x, c.y, R, R, 0, 0, MathConstants<float>::twoPi, true); b.addCentredArc(c.x, c.y, R, R, 0, 0, jmax(0.01f, MathConstants<float>::twoPi * s.silence), true); g.setColour(night); g.strokePath(a, PathStrokeType(14)); g.setColour(ember); g.strokePath(b, PathStrokeType(14, PathStrokeType::curved, PathStrokeType::rounded)); put(g, String(jmax(0.0f, 2 * (1 - s.silence)), 1) + " s", Rectangle<float>(160, 60).withCentre(c), 36, 2, paper, Justification::centred); }
    else paintTab(g, mid);
    // Pegel und Rueckmeldung
    auto m = low.removeFromTop(22); put(g, T("Eingang"), m.removeFromLeft(80), 13, 1, soft); auto v = m.removeFromRight(90); m = m.withSizeKeepingCentre(m.getWidth(), 12); recess(g, m, 4); const float f = jlimit(0.0f, 1.0f, (s.level + 70) / 70); g.setColour(s.level > -0.5f ? Colour(0xffff3b2a) : s.level > -6 ? glow : Colour(0xff7fc79a)); if (f > 0.01f) g.fillRoundedRectangle(m.reduced(1).withWidth((m.getWidth() - 2) * f), 3); put(g, s.level < -90 ? U8("–") : String(roundToInt(s.level)).replaceCharacter('-', 0x2212) + " dB", v, 13, 1, soft, Justification::centredRight); low.removeFromTop(10);
    String t = s.hint; bool w = s.warning; if (t.isEmpty()) { w = false; t = s.level < -85 && st.kind != Silence ? T("Kein Signal am Eingang") : s.heard >= 0 && (st.kind == Open || st.kind == High) ? T("Gehört:") + " " + noteName(roundToInt(s.heard)) : String(); } put(g, t, low, 17, 1, w ? warn : glow, Justification::centred);
}
}
