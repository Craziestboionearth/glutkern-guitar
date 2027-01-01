#include "T3kView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void write(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static void lines(Graphics& g, const String& s, Rectangle<float> r, float h, Colour c, int most, Justification j = Justification::topLeft) { g.setColour(c); g.setFont(text(h)); g.drawFittedText(s, r.toNearestInt(), j, most, 1.0f); }
static void cover(Graphics& g, const Image& im, Rectangle<float> r) { Path f; f.addRoundedRectangle(r, 3); Graphics::ScopedSaveState s(g); g.reduceClipRegion(f); g.setColour(night); g.fillRect(r); if (im.isValid()) g.drawImage(im, r); else write(g, "T3K", r, r.getHeight() * 0.26f, 2, soft.withAlpha(0.5f), Justification::centred); }
static String facts(const t3k::Tone& t) { StringArray a; a.add(t3k::gearName(t.gear)); a.add(t.format.isEmpty() ? String("NAM") : t.format.toUpperCase()); if (t.creator.isNotEmpty()) a.add(T("von ") + t.creator); a.removeEmptyStrings(); return a.joinIntoString(String::fromUTF8(" · ")); }

T3kView::T3kView(GlutkernProcessor& pr) : p(pr)
{
    for (auto* c : std::initializer_list<Component*> { &tones, &models, &search, &key, &browse, &older, &out, &loadA, &loadB, &store, &keys, &other, &outside }) addChildComponent(c); addAndMakeVisible(close); addAndMakeVisible(site); for (auto& t : tabs) addChildComponent(t); setWantsKeyboardFocus(true);
    close.quiet = site.quiet = out.quiet = true; close.onClick = [this] { setVisible(false); }; older.lamp = true; for (int i = 0; i < t3k::NumLists; ++i) tabs[i].onClick = [this, i] { p.tones().show(i, search.getText().trim()); };
    search.setFont(text(15)); search.setIndents(10, 8); search.setTextToShowWhenEmpty(T("Suchen"), soft); search.onTextChange = [this] { typed = Time::currentTimeMillis(); }; key.setFont(text(15)); key.setIndents(10, 8); key.setTextToShowWhenEmpty("t3k_pub_...", soft); key.onReturnKey = [this] { saveKey(); };
    store.onClick = [this] { saveKey(); }; other.onClick = [this] { editing = true; key.setText(settings::get("tone3000"), false); seen = 0; }; keys.onClick = [] { URL("https://www.tone3000.com/settings").launchInDefaultBrowser(); }; site.onClick = [] { URL("https://www.tone3000.com").launchInDefaultBrowser(); };
    browse.onClick = [this] { if (page) leave(); else if (now.waiting) p.tones().cancelBrowse(); else enter(); }; outside.onClick = [this] { leave(); p.tones().browse(older.lit ? 1 : 2); }; older.onClick = [this] { older.look(! older.lit); }; out.onClick = [this] { p.tones().signOut(); }; loadA.onClick = [this] { load(false); }; loadB.onClick = [this] { load(true); };
    toneRows.count = [this] { return (int) now.tones.size(); }; toneRows.click = [this](int i) { chosen = 0; p.tones().select(now.tones[(size_t) i]); }; toneRows.end = [this] { if (now.more && tones.getVerticalPosition() > 0.9) p.tones().more(); };
    toneRows.draw = [this](int i, Graphics& g, int w, int h) { const auto& t = now.tones[(size_t) i]; const bool c = t.id == now.open.id; auto r = Rectangle<float>(float(w), float(h)).reduced(2, 2); if (c) { g.setColour(ivory); g.fillRoundedRectangle(r, 3); } cover(g, p.tones().picture(t.image), r.removeFromLeft(r.getHeight()).reduced(4)); r.reduce(8, 6); write(g, t.title, r.removeFromTop(r.getHeight() * 0.54f), 15.5f, 1, c ? night : paper); write(g, facts(t), r, 13, 0, c ? night : soft); };
    modelRows.count = [this] { return (int) now.models.size(); }; modelRows.click = [this](int i) { chosen = now.models[(size_t) i].id; seen = 0; };
    modelRows.draw = [this](int i, Graphics& g, int w, int h) { const auto& m = now.models[(size_t) i]; const bool c = m.id == chosen; auto r = Rectangle<float>(float(w), float(h)).reduced(2, 1); if (c) { g.setColour(ivory); g.fillRoundedRectangle(r, 4); } r.reduce(10, 0); write(g, (m.arch == "custom" ? String() : "A" + m.arch + " ") + m.size, r.removeFromRight(100), 12.5f, 0, c ? night : soft, Justification::centredRight); write(g, m.name, r, 14.5f, c ? 1 : 0, c ? night : paper); };
    tones.setModel(&toneRows); tones.setRowHeight(62); models.setModel(&modelRows); models.setRowHeight(30);
}
void T3kView::open(int s) { slot = s; editing = false; seen = 0; p.openTones(); setVisible(true); toFront(true); tick(); }
void T3kView::enter() { if (! T3kWeb::possible()) { p.tones().browse(older.lit ? 1 : 2); return; } const auto u = p.tones().browseInside(older.lit ? 1 : 2); if (u.isEmpty()) return; page = std::make_unique<T3kWeb>(p.tones()); addAndMakeVisible(*page); seen = 0; tick(); page->start(u); }
void T3kView::leave() { if (! page) return; page = nullptr; if (p.tones().state().inside) p.tones().cancelBrowse(); seen = 0; }
bool T3kView::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { setVisible(false); return true; } return false; }
void T3kView::saveKey() { const auto k = key.getText().trim(); if (const auto why = t3k::Service::checkKey(k); why.isNotEmpty()) { p.tones().say(why, true); if (k.startsWithIgnoreCase("t3k_cs_")) key.clear(); return; } editing = false; p.setTonesKey(k); seen = 0; }
void T3kView::load(bool second) { for (auto& m : now.models) if (m.id == chosen) { p.fetchTone(slot, second, m); return; } }
Rectangle<float> T3kView::creatorLine() const { return { float(getWidth()) - 520 + 112, 134, 380, 20 }; }
void T3kView::mouseMove(const MouseEvent& e) { setMouseCursor(! welcome() && now.open.url.isNotEmpty() && creatorLine().contains(e.position) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }
void T3kView::mouseUp(const MouseEvent& e) { if (! welcome() && now.open.url.startsWith("https://") && creatorLine().contains(e.position)) URL::createWithoutParsing(now.open.url).launchInDefaultBrowser(); }
void T3kView::tick()
{
    if (! isVisible()) return; auto& t = p.tones(); if (page && ! t.state().inside) leave(); if (page) page->makeRoom(); if (typed != 0 && Time::currentTimeMillis() - typed > 450) { typed = 0; t.show(now.list, search.getText().trim()); } if (now.waiting || now.joining || now.busy || now.modelsBusy || now.loading) { turn += 0.05f; repaint(0, getHeight() - 52, getWidth(), 52); }
    const int ty = isPositiveAndBelow(slot, NumSlots) ? p.chain().slot[slot].type : -1; const bool a = ty == TNam || ty == TTube, b = ty == TNam && p.blockFile(slot) != File(); if (t.version() == seen && loadB.isEnabled() == (b && chosen != 0 && now.loading == 0)) return; seen = t.version(); now = t.state();
    if (chosen == 0 || std::none_of(now.models.begin(), now.models.end(), [this](const t3k::Model& m) { return m.id == chosen; })) chosen = now.models.empty() ? 0 : now.models[0].id;
    const bool in = now.signedIn, has = settings::get("tone3000").isNotEmpty(), ask = now.ready && ! in && (! has || editing); for (int i = 0; i < t3k::NumLists; ++i) { tabs[i].setVisible(in); tabs[i].look(i == now.list); } for (auto* c : std::initializer_list<Component*> { &tones, &search, &out }) c->setVisible(in); for (auto* c : std::initializer_list<Component*> { &key, &store, &keys }) c->setVisible(ask); other.setVisible(now.ready && ! in && has && ! editing); browse.setVisible(in || (now.ready && has && ! editing)); older.setVisible(browse.isVisible()); outside.setVisible(page != nullptr);
    if (page) { for (auto& x : tabs) x.setVisible(false); for (auto* c : std::initializer_list<Component*> { &tones, &search, &out, &key, &store, &keys, &other, &older }) c->setVisible(false); browse.setVisible(true); }
    const bool tone = in && now.open.id != 0 && ! page; for (auto* c : std::initializer_list<Component*> { &models, &loadA, &loadB }) c->setVisible(tone); loadA.setEnabled(a && chosen != 0 && now.loading == 0); loadB.setEnabled(b && chosen != 0 && now.loading == 0); browse.setButtonText(now.waiting || page ? "Abbrechen" : in ? "TONE3000 durchsuchen" : "Mit TONE3000 verbinden"); tones.updateContent(); models.updateContent(); tones.repaint(); models.repaint(); resized(); repaint();
}
void T3kView::resized()
{
    close.setBounds(getWidth() - 52, 14, 36, 36); out.setBounds(getWidth() - 172, 16, 112, 32); site.setBounds(getWidth() - 214, getHeight() - 42, 190, 30);
    if (page) { browse.setBounds(getWidth() - 172, 16, 112, 32); outside.setBounds(getWidth() - 372, 16, 192, 32); page->setBounds(24, 60, getWidth() - 48, getHeight() - 60 - 52); return; }
    if (welcome()) { const int x = getWidth() / 2 - 330; key.setBounds(x, 330, 500, 36); store.setBounds(x + 510, 330, 150, 36); keys.setBounds(x, 382, 240, 36); browse.setBounds(x, 330, 300, 40); older.setBounds(x + 312, 330, 210, 40); other.setBounds(x + 534, 330, 126, 40); return; }
    auto l = Rectangle<int>(24, 66, getWidth() - 520 - 48, getHeight() - 66 - 56); auto top = l.removeFromTop(34); const int tw = 92; for (auto& t : tabs) { t.setBounds(top.removeFromLeft(tw)); top.removeFromLeft(4); } l.removeFromTop(8); auto find = l.removeFromTop(36); older.setBounds(find.removeFromRight(180)); find.removeFromRight(6); browse.setBounds(find.removeFromRight(220)); find.removeFromRight(8); search.setBounds(find); l.removeFromTop(8); tones.setBounds(l.reduced(6));
    auto r = Rectangle<int>(getWidth() - 520, 66, 496, getHeight() - 66 - 56).reduced(12); auto low = r.removeFromBottom(36); loadA.setBounds(low.removeFromLeft(low.getWidth() / 2 - 4)); low.removeFromLeft(8); loadB.setBounds(low); r.removeFromTop(196); r.removeFromBottom(10); models.setBounds(r);
}
void T3kView::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); write(g, T("Amp-Modelle von TONE3000"), { 28, 16, 520, 32 }, 22, 2, paper); if (now.user.isNotEmpty() && now.signedIn && ! page) write(g, T("Angemeldet als ") + now.user, { float(getWidth()) - 560, 16, 380, 32 }, 14, 0, soft, Justification::centredRight);
    const auto foot = Rectangle<float>(28, float(getHeight()) - 44, float(getWidth()) - 260, 34); String s = now.note; Colour c = now.error ? warn : paper; const String dots = String::repeatedString(".", 1 + int(turn) % 3);
    if (now.waiting) { s = T("Wähl im Browser einen Ton aus. Glutkern wartet darauf") + dots; c = glow; } else if (now.loading) { s = T("Modell wird geladen") + (now.progress > 0 ? " " + String(roundToInt(now.progress * 100)) + " %" : dots); c = glow; } else if (s.isEmpty() && (now.busy || now.modelsBusy || now.joining)) { s = T("Wird geladen") + dots; c = soft; } else if (s.isEmpty() && page) { s = T("Klappt die Anmeldung hier nicht, nimm oben „Im Browser öffnen“."); c = soft; } write(g, s, foot, 14.5f, 0, c);
    if (page) { g.setColour(night); g.fillRect(page->getBounds()); return; }
    if (welcome())
    {
        const float x = float(getWidth()) / 2 - 330; recess(g, { x - 40, 110, 740, 360 }, 5); write(g, T("Tausende Aufnahmen echter Amps, direkt in deine Kette"), { x, 136, 660, 30 }, 20, 2, glow); const bool ask = key.isVisible();
        lines(g, ask ? T("Dafür brauchst du ein kostenloses Konto bei TONE3000 und einen eigenen öffentlichen Schlüssel. Erstelle ihn dort in den Einstellungen und füge ihn hier ein. Er beginnt mit t3k_pub_. Den geheimen Schlüssel (t3k_cs_) braucht Glutkern nicht.") : T("Die Anmeldung läuft auf der Seite von TONE3000, die sich hier im Fenster öffnet. Dort wählst du auch gleich einen Ton aus. Dein Passwort speichert Glutkern nicht."), { x, 176, 660, 110 }, 16, paper, 5); if (ask) write(g, T("Öffentlicher Schlüssel"), { x, 302, 400, 22 }, 13.5f, 1, soft); return;
    }
    recess(g, tones.getBounds().toFloat().expanded(6), 4); if (now.tones.empty() && ! now.busy) lines(g, now.query.isNotEmpty() ? T("Nichts gefunden.") : now.list == t3k::Favorites ? T("Noch keine Favoriten. Such auf TONE3000 nach einem Amp und merk ihn dir dort.") : T("Hier ist noch nichts."), tones.getBounds().toFloat().reduced(20), 15, soft, 3);
    auto r = Rectangle<float>(float(getWidth()) - 520, 66, 496, float(getHeight()) - 122); recess(g, r, 4); if (now.open.id == 0) { lines(g, T("Wähl links einen Ton aus oder such auf TONE3000."), r.reduced(40), 16, soft, 3, Justification::centred); return; }
    const auto& t = now.open; r.reduce(14, 14); auto head = r.removeFromTop(84); cover(g, p.tones().picture(t.image), head.removeFromLeft(84)); head.removeFromLeft(14); write(g, t.title, head.removeFromTop(30), 19, 2, paper); write(g, t3k::gearName(t.gear) + String::fromUTF8(" · ") + (t.format.isEmpty() ? String("NAM") : t.format.toUpperCase()) + (t.license.isEmpty() ? String() : String::fromUTF8(" · ") + T("Lizenz ") + t3k::licenseName(t.license)), head.removeFromTop(22), 13.5f, 0, soft); if (t.creator.isNotEmpty()) write(g, T("von ") + t.creator + (t.url.isNotEmpty() ? String::fromUTF8("  ↗") : String()), creatorLine(), 14, 1, glow); r.removeFromTop(8); lines(g, t.about.replaceCharacters("\r\n", "  "), r.removeFromTop(74), 13.5f, soft, 4);
}
} // namespace ui
