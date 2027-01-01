#include "SetView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static String presetTitle(const String& rel) { return rel.fromLastOccurrenceOf("/", false, false).upToLastOccurrenceOf(".", false, false); }

// ---- Schritte
void SetRows::layout(int w) { setSize(w, jmax(10, page.s.size() * RowH + 6)); repaint(); }
int SetRows::at(Point<int> q) const { const int i = q.y / RowH; return q.y >= 0 && isPositiveAndBelow(i, page.s.size()) && getLocalBounds().contains(q) ? i : -1; }
int SetRows::gapAt(int y) const { return jlimit(0, page.s.size(), (y + RowH / 2) / RowH); }
Rectangle<float> SetRows::cell(int i, Part k) const { auto r = row(i).toFloat().reduced(3); auto more = r.removeFromRight(40), tempo = r.removeFromRight(92), scene = r.removeFromRight(170); return k == More ? more : k == Tempo ? tempo.reduced(3, 5) : k == Scene ? scene.reduced(3, 5) : r; }
SetRows::Part SetRows::partAt(Point<int> q) const { const int i = at(q); if (i >= 0) for (auto k : { Scene, Tempo, More }) if (cell(i, k).contains(q.toFloat())) return k; return Body; }
void SetRows::paint(Graphics& g)
{
    const auto& s = page.s; const auto clip = g.getClipBounds(); for (int i = 0; i < s.size(); ++i)
    {
        if (! row(i).intersects(clip)) continue; const auto& e = s.steps()[(size_t) i]; const bool now = i == s.index(); const auto bad = s.trouble(i); auto r = row(i).toFloat().reduced(3); if (e.part) r.removeFromLeft(34);
        if (moved && (i == held || (held >= 0 && ! s.steps()[(size_t) held].part && s.songStart(i) == held))) g.setOpacity(0.4f); g.setColour(now ? ivory : i == hover ? raised.brighter(0.15f) : raised.withAlpha(0.72f)); g.fillRoundedRectangle(r, 5);
        const auto ink = now ? night : paper, low = now ? night.withAlpha(0.8f) : soft; auto t = cell(i, Body); t.setLeft(r.getX() + 12); if (e.part) lampDot(g, { t.getX() + 3, t.getCentreY() }, 3.0f, now); else put(g, String(s.songNumber(i)), t.withWidth(26), 17, 2, now ? night : glow); t.removeFromLeft(e.part ? 18.0f : 34.0f);
        const auto name = s.label(i), pre = presetTitle(e.preset); const auto line = bad.isNotEmpty() ? bad : name != pre || e.extra.isNotEmpty() ? pre + (e.extra.isNotEmpty() ? U8("   ·   ") + e.extra : String()) : String(); if (line.isEmpty()) put(g, name, t, 16, e.part ? 1 : 2, ink); else { t.reduce(0, 4); put(g, name, t.removeFromTop(t.getHeight() * 0.58f), 16, e.part ? 1 : 2, ink); put(g, line, t, 12, 0, bad.isNotEmpty() ? (now ? Colour(0xffa8281a) : warn) : low); }
        for (auto k : { Scene, Tempo }) { const auto c = cell(i, k); g.setColour(now ? night.withAlpha(0.10f) : Colours::black.withAlpha(0.22f)); g.fillRoundedRectangle(c, 3); put(g, k == Scene ? s.sceneName(e) : e.bpm > 0 ? String(e.bpm, std::abs(e.bpm - std::round(e.bpm)) < 0.05 ? 0 : 1) + " BPM" : U8("–"), c.reduced(8, 0), 13, 1, k == Tempo && e.bpm <= 0 ? low : ink, Justification::centred); }
        const auto m = cell(i, More).getCentre(); g.setColour(low); for (int d = -1; d < 2; ++d) g.fillEllipse(Rectangle<float>(3.6f, 3.6f).withCentre(m.translated(float(d) * 7, 0)));
    }
    if (moved && drop >= 0) { g.setColour(ember); g.fillRoundedRectangle(3, jmax(0.0f, float(drop * RowH) - 1.5f), float(getWidth()) - 6, 3, 1.5f); }
}
void SetRows::mouseMove(const MouseEvent& e) { const int h = at(e.getPosition()); if (h != hover) { hover = h; repaint(); } setMouseCursor(h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }
void SetRows::mouseDown(const MouseEvent& e) { held = e.mods.isPopupMenu() || partAt(e.getPosition()) != Body ? -1 : at(e.getPosition()); moved = false; drop = -1; }
void SetRows::mouseDrag(const MouseEvent& e)
{
    if (held < 0 || (! moved && e.getDistanceFromDragStart() < 6)) return; moved = true; drop = gapAt(e.y); if (! page.s.steps()[(size_t) held].part) while (drop < page.s.size() && page.s.steps()[(size_t) drop].part) ++drop;
    const auto q = e.getEventRelativeTo(&page.view).getPosition(); page.view.autoScroll(q.x, q.y, 30, 8); repaint();
}
void SetRows::mouseUp(const MouseEvent& e)
{
    const int from = std::exchange(held, -1), i = at(e.getPosition()); if (std::exchange(moved, false)) { if (from >= 0 && drop >= 0) page.s.move(from, drop); drop = -1; page.refresh(); return; } if (i < 0) return;
    if (e.mods.isPopupMenu()) { page.stepMenu(i); return; } switch (partAt(e.getPosition())) { case Scene: page.sceneMenu(i); break; case Tempo: page.tempo(i); break; case More: page.stepMenu(i); break; case Body: if (from == i) { page.note.clear(); page.s.go(i); page.refresh(); } break; }
}

// ---- Seite
SetPage::SetPage(GlutkernProcessor& pr) : p(pr), s(pr.sets), rows(*this)
{
    for (auto* c : std::initializer_list<Component*> { &names, &view, &presets, &tab, &songs, &song, &close, &check, &fresh, &sound, &preset, &run, &pedal }) addAndMakeVisible(c); names.setModel(this); names.setRowHeight(34); view.setViewedComponent(&rows, false); view.setScrollBarsShown(true, false); setWantsKeyboardFocus(true);
    tab.look(true); presets.onClick = [this] { if (openPresets) openPresets(); }; close.quiet = true; close.onClick = [this] { setVisible(false); }; pedal.lamp = true; pedal.onClick = [this] { s.setFollow(! s.follow); tick(); }; pedal.setTooltip(T("Solange eine Setlist läuft, blättern „Preset vor“ und „Preset zurück“ in ihr statt in der Bank"));
    fresh.onClick = [this] { ask(T("Neue Setlist"), "Setlist", T("Anlegen"), [this](String n) { s.create(n); refresh(); }); }; sound.onClick = [this] { append(); }; sound.setTooltip(T("Fügt das geladene Preset in der gerade gewählten Szene an")); preset.onClick = [this] { presetMenu(); }; song.onClick = [this] { songMenu(); }; songs.onClick = [this] { if (openSongs) openSongs(); }; check.onClick = [this] { if (openCheck) openCheck(); };
    run.onClick = [this] { if (s.running()) s.stop(); else s.start(); refresh(); }; run.menu = [this] { midiMenu(p, run, action::SetStart); };
}
SetPage::~SetPage() { names.setModel(nullptr); }
bool SetPage::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { setVisible(false); return true; } if (k == KeyPress::downKey || k == KeyPress::upKey) { s.next(k == KeyPress::downKey ? 1 : -1); refresh(); return true; } return false; }
void SetPage::open() { note.clear(); s.refresh(); refresh(); setVisible(true); toFront(true); grabKeyboardFocus(); if (s.running()) view.setViewPosition(0, jmax(0, s.index() * SetRows::RowH - view.getHeight() / 3)); }
void SetPage::refresh()
{
    seen = s.revision; sounding = p.presetFile; lists = Setlists::names(); if (s.name().isEmpty() && ! lists.isEmpty()) { s.open(lists[0]); seen = s.revision; } names.updateContent(); const int i = lists.indexOf(s.name()); if (i >= 0) names.selectRow(i); else names.deselectAllRows(); rows.layout(jmax(100, view.getWidth() - 14)); tick(); names.repaint(); repaint();
}
void SetPage::tick()
{
    if (! isVisible()) return; if (seen != s.revision || sounding != p.presetFile) { const bool other = seen != s.revision; refresh(); if (other && s.running() && ! view.getViewArea().contains(rows.row(s.index()))) view.setViewPosition(0, jmax(0, s.index() * SetRows::RowH - view.getHeight() / 3)); return; }
    const auto t = s.running() ? T("Setlist beenden") : T("Von vorn starten"); if (run.getButtonText() != t) run.setButtonText(t); run.look(s.running()); run.setEnabled(s.size() > 0); pedal.look(s.follow); sound.setEnabled(p.presetFile != File());
}
void SetPage::resized()
{
    auto r = getLocalBounds().reduced(24, 18); auto top = r.removeFromTop(40); close.setBounds(top.removeFromRight(36)); top.removeFromRight(8); check.setBounds(top.removeFromRight(170).reduced(0, 3)); top.removeFromLeft(236); presets.setBounds(top.removeFromLeft(128).reduced(0, 3)); top.removeFromLeft(6); tab.setBounds(top.removeFromLeft(128).reduced(0, 3)); top.removeFromLeft(6); songs.setBounds(top.removeFromLeft(128).reduced(0, 3)); r.removeFromTop(12); auto foot = r.removeFromBottom(34); r.removeFromBottom(10);
    fresh.setBounds(foot.removeFromLeft(150)); foot.removeFromLeft(86); sound.setBounds(foot.removeFromLeft(206)); foot.removeFromLeft(6); preset.setBounds(foot.removeFromLeft(142)); foot.removeFromLeft(6); song.setBounds(foot.removeFromLeft(142)); run.setBounds(foot.removeFromRight(180)); foot.removeFromRight(6); pedal.setBounds(foot.removeFromRight(292)); auto l = r.removeFromLeft(220); names.setBounds(l); r.removeFromLeft(16); view.setBounds(r); rows.layout(jmax(100, view.getWidth() - 14));
}
void SetPage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); put(g, "Setlist", { 26, 18, 220, 40 }, 24, 2, paper); const auto msg = s.problem.isNotEmpty() ? s.problem : p.songs.trouble().isNotEmpty() ? p.songs.trouble() : note; const auto n = s.now(); const auto say = msg.isNotEmpty() ? msg : s.running() ? String(n.index + 1) + " / " + String(n.count) + (n.next.isNotEmpty() ? ",  " + T("danach:") + " " + n.next : String()) : String(); put(g, say, { 670, 18, float(check.getX()) - 670 - 14, 40 }, 14, 1, msg.isNotEmpty() ? warn : glow, Justification::centredRight);
    if (s.size() == 0) put(g, lists.isEmpty() ? T("Noch keine Setlist. „Neue Setlist“ legt die erste an.") : T("Noch leer. Lade ein Preset, wähle die Szene und füge den Sound unten an."), view.getBounds().toFloat(), 16, 0, soft, Justification::centred);
}
void SetPage::paintListBoxItem(int i, Graphics& g, int w, int h, bool) { if (! isPositiveAndBelow(i, lists.size())) return; const bool c = lists[i] == s.name(); auto r = Rectangle<float>(float(w), float(h)).reduced(0, 1); if (c) { g.setColour(ivory); g.fillRoundedRectangle(r, 4); } auto t = r.reduced(12, 0); if (c && s.running()) { lampDot(g, { t.getRight() - 4, t.getCentreY() }, 3.6f, true); t.removeFromRight(16); } put(g, lists[i], t, 15, c ? 1 : 0, c ? night : paper); }
void SetPage::listBoxItemClicked(int i, const MouseEvent& e) { if (! isPositiveAndBelow(i, lists.size())) return; note.clear(); if (lists[i] != s.name()) s.open(lists[i]); refresh(); view.setViewPosition(0, 0); if (e.mods.isPopupMenu()) listMenu(); }

// ---- Menues und Eingaben
void SetPage::ask(const String& head, const String& was, const String& button, std::function<void(String)> then)
{
    dialog = std::make_unique<AlertWindow>(head, "", MessageBoxIconType::NoIcon); dialog->setLookAndFeel(&getLookAndFeel()); dialog->addTextEditor("n", was); dialog->addButton(button, 1, KeyPress(KeyPress::returnKey)); dialog->addButton(T("Abbrechen"), 0, KeyPress(KeyPress::escapeKey)); Component::SafePointer<SetPage> q(this);
    dialog->enterModalState(true, ModalCallbackFunction::create([q, then](int ok) { if (! q) return; const auto n = q->dialog->getTextEditorContents("n").trim(); q->dialog.reset(); if (ok) then(n); }));
}
void SetPage::append() { note = s.addCurrent() ? p.dirty ? T("Angefügt. Das Preset hat ungesicherte Änderungen.") : String() : T("Sichere den Sound zuerst als Preset."); refresh(); if (s.size() > 0) view.setViewPosition(0, rows.getHeight()); }
void SetPage::titleOf(int i) { const auto was = s.label(i); ask(T("Titel"), was, T("Übernehmen"), [this, i, was](String n) { if (i >= s.size() || n == was) return; auto e = s.steps()[(size_t) i]; e.title = n; s.change(i, e); refresh(); }); }
void SetPage::tempo(int i) { const auto b = s.steps()[(size_t) i].bpm; ask(T("Tempo in BPM (leer: aus dem Preset)"), b > 0 ? String(b) : String(), T("Übernehmen"), [this, i](String n) { if (i >= s.size()) return; auto e = s.steps()[(size_t) i]; const double v = n.replaceCharacter(',', '.').getDoubleValue(); e.bpm = v > 0 ? jlimit(40.0, 240.0, v) : 0; s.change(i, e); refresh(); }); }
void SetPage::sceneMenu(int i)
{
    const auto e = s.steps()[(size_t) i]; const auto k = s.info(e.preset); PopupMenu m; for (int c = 0; c < NumScenes; ++c) if (k.scenes >> c & 1) { auto x = e; x.scene = c; m.addItem(c + 1, s.sceneName(x), true, c == e.scene); } if (! k.there) return; Component::SafePointer<SetPage> q(this);
    m.showMenuAsync(PopupMenu::Options(), [q, i, e](int r) { if (! q || r == 0 || i >= q->s.size()) return; auto x = e; x.scene = r - 1; q->s.change(i, x); q->refresh(); });
}
void SetPage::stepMenu(int i)
{
    const auto e = s.steps()[(size_t) i]; const auto k = s.info(e.preset); int scenes = 0; for (int c = 0; c < NumScenes; ++c) scenes += k.scenes >> c & 1; PopupMenu m; m.addSectionHeader(s.label(i)); m.addItem(1, T("Titel ändern …")); m.addItem(2, T("Gehört zum Song darüber"), i > 0, e.part); m.addItem(3, T("Alle Szenen als Schritte einfügen"), scenes > 1); m.addItem(4, T("Durch den aktuellen Sound ersetzen"), p.presetFile != File()); m.addItem(5, T("Doppeln")); m.addSeparator(); m.addItem(6, T("Aus der Setlist entfernen")); Component::SafePointer<SetPage> q(this);
    m.showMenuAsync(PopupMenu::Options(), [q, i](int r)
    {
        if (! q || r == 0 || i >= q->s.size()) return; auto& s = q->s; auto x = s.steps()[(size_t) i]; if (r == 1) { q->titleOf(i); return; } if (r == 2) { x.part = ! x.part; s.change(i, x); } else if (r == 3) s.expandScenes(i); else if (r == 4) { if (! s.useCurrent(i)) q->note = T("Sichere den Sound zuerst als Preset."); } else if (r == 5) s.add(x, i + 1); else if (r == 6) s.remove(i); q->refresh();
    });
}
void SetPage::listMenu()
{
    PopupMenu m; m.addSectionHeader(s.name()); m.addItem(1, T("Umbenennen …")); m.addItem(2, T("Doppeln")); m.addItem(3, T("Im Finder zeigen")); m.addSeparator(); m.addItem(4, T("In den Papierkorb")); Component::SafePointer<SetPage> q(this); const auto n = s.name();
    m.showMenuAsync(PopupMenu::Options(), [q, n](int r)
    {
        if (! q || r == 0 || q->s.name() != n) return; auto& s = q->s; if (r == 1) { q->ask(T("Umbenennen"), n, T("Umbenennen"), [q](String to) { if (! q->s.rename(to)) q->note = T("Den Namen gibt es schon."); q->refresh(); }); return; }
        if (r == 2) s.duplicate(); else if (r == 3) Setlists::fileOf(n).revealToUser(); else if (r == 4 && s.trash()) q->note = T("Im Papierkorb: ") + n; q->refresh();
    });
}
void SetPage::songMenu()
{
    const auto l = Songs::names(); if (l.isEmpty()) { if (openSongs) openSongs(); return; } PopupMenu m; for (int i = 0; i < l.size(); ++i) m.addItem(i + 1, l[i]); Component::SafePointer<SetPage> q(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(song), [q, l](int r) { if (! q || r == 0) return; q->note = q->s.addSong(l[r - 1]) ? String() : T("Song fehlt:") + " " + l[r - 1]; q->refresh(); q->view.setViewPosition(0, q->rows.getHeight()); });
}
void SetPage::presetMenu()
{
    PopupMenu m; auto files = std::make_shared<Array<File>>(); if (const auto fv = p.favourites(); ! fv.isEmpty()) { PopupMenu x; for (auto& f : fv) { files->add(f); x.addItem(files->size(), f.getFileNameWithoutExtension()); } m.addSubMenu(T("Favoriten"), x); m.addSeparator(); } for (auto& b : p.banks()) { PopupMenu x; for (auto& f : p.bankFiles(b)) { files->add(f); x.addItem(files->size(), f.getFileNameWithoutExtension()); } m.addSubMenu(b.isEmpty() ? T("Eigene") : b, x); }
    Component::SafePointer<SetPage> q(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(preset), [q, files](int r) { if (! q || r == 0) return; q->note = q->s.addPreset((*files)[r - 1]) ? String() : T("Dieses Preset ist nicht lesbar."); q->refresh(); q->view.setViewPosition(0, q->rows.getHeight()); });
}
} // namespace ui
