#include "SicherView.h"
using namespace juce;
using namespace backup;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static void wrap(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c) { g.setColour(c); g.setFont(text(h, w)); g.drawFittedText(s, r.toNearestInt(), Justification::topLeft, 5, 1.0f); }
static constexpr int Left = 26, Wide = 448, Mid = 508, RowH = 36;

BackupPage::BackupPage(GlutkernProcessor& pr) : p(pr)
{
    for (auto* b : { &close, &folder, &show, &models, &now, &missing, &all }) addAndMakeVisible(b); addAndMakeVisible(list); list.setModel(this); list.setRowHeight(34); close.quiet = true; close.onClick = [this] { setVisible(false); }; models.lamp = true; now.tint = ember; setWantsKeyboardFocus(true);
    folder.onClick = [this] { chooseFolder(); }; show.onClick = [this] { (chosen.existsAsFile() ? chosen : p.backups.folder()).revealToUser(); }; models.onClick = [this] { p.backups.setModels(! p.backups.models()); tick(); }; now.onClick = [this] { p.backups.now(); tick(); };
    for (int i = 0; i < 4; ++i) { const int e = i == 3 ? Backups::Never : Backups::Hourly + i; addAndMakeVisible(often[i]); often[i].lamp = true; often[i].onClick = [this, e] { p.backups.setEvery(e); tick(); }; }
    for (auto& b : part) { addAndMakeVisible(b); b.lamp = true; b.lit = true; b.onClick = [this, x = &b] { x->look(! x->lit); tick(); repaint(); }; }
    missing.onClick = [this] { p.backups.restore(chosen, mask(), true); tick(); }; all.onClick = [this] { askAll(); };
    models.setTooltip(T("Ein Preset mit NAM-Modell klingt nur mit seiner Datei. Jede Datei wird nur einmal kopiert.")); missing.setTooltip(T("Holt nur, was hier nicht mehr da ist. Vorhandenes bleibt, wie es ist."));
}
int BackupPage::mask() const { int m = 0; for (int i = 0; i < NumParts; ++i) if (part[i].lit) m |= 1 << i; return m; }
String BackupPage::when(Time t) { const auto now = Time::getCurrentTime(); const auto day = [](Time x) { return x.formatted("%Y%m%d"); }; const auto clock = t.formatted("%H:%M"); return day(t) == day(now) ? T("Heute,") + " " + clock : day(t) == day(now - RelativeTime::days(1)) ? T("Gestern,") + " " + clock : t.formatted("%d.%m.%Y, %H:%M"); }
void BackupPage::open() { chosen = File(); p.backups.compare({}); p.backups.refresh(); const auto d = p.backups.folder(); disk = d.isDirectory() && sameDisk(d); setVisible(true); toFront(true); grabKeyboardFocus(); tick(); }
void BackupPage::choose(int r) { if (! isPositiveAndBelow(r, getNumRows())) return; chosen = state.list[(size_t) r].file; p.backups.compare(chosen); list.repaint(); list.scrollToEnsureRowIsOnscreen(r); tick(); }
void BackupPage::chooseFolder()
{
    const auto was = p.backups.folder(); chooser = std::make_unique<FileChooser>(T("Ordner für die Sicherung wählen"), was.isDirectory() ? was : File::getSpecialLocation(File::userDocumentsDirectory)); Component::SafePointer<BackupPage> s(this);
    chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [s](const FileChooser& c) { if (! s || c.getResult() == File()) return; const auto why = s->p.backups.setFolder(c.getResult()); if (why.isNotEmpty()) AlertWindow::showAsync(MessageBoxOptions().withTitle(T("Dieser Ordner geht nicht")).withMessage(why).withButton("OK"), nullptr); s->open(); });
}
void BackupPage::askAll()
{
    Component::SafePointer<BackupPage> s(this); AlertWindow::showAsync(MessageBoxOptions().withTitle(T("Auf diesen Stand zurück?")).withMessage(T("Geänderte Dateien der gewählten Bereiche werden ersetzt. Was seitdem neu dazukam, bleibt. Der jetzige Stand wird vorher gesichert.")).withButton(T("Zurückholen")).withButton(T("Abbrechen")), [s, f = chosen, m = mask()](int r) { if (s && r == 1) { s->p.backups.restore(f, m, false); s->tick(); } });
}
bool BackupPage::keyPressed(const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { setVisible(false); return true; } if (k != KeyPress::upKey && k != KeyPress::downKey) return false; int at = -1; for (int i = 0; i < getNumRows(); ++i) if (state.list[(size_t) i].file == chosen) at = i; choose(at < 0 ? 0 : jlimit(0, jmax(0, getNumRows() - 1), at + (k == KeyPress::downKey ? 1 : -1))); return true;
}
void BackupPage::tick()
{
    if (! isVisible()) return; const auto was = state.revision; auto n = p.backups.state(); const auto dir = p.backups.folder(); const bool on = dir != File(), fresh = n.revision != was; state = std::move(n); if (fresh) { list.updateContent(); list.repaint(); }
    const int e = p.backups.every(); for (int i = 0; i < 4; ++i) { often[i].look(e == (i == 3 ? (int) Backups::Never : Backups::Hourly + i)); often[i].setEnabled(on); } models.look(p.backups.models()); models.setEnabled(on); now.setEnabled(on && ! state.busy); show.setEnabled(on); folder.tint = ember;
    const bool sure = state.diff.ok && state.diff.file == chosen && chosen != File(); missing.setEnabled(sure && ! state.busy && state.diff.any(mask(), true)); all.setEnabled(sure && ! state.busy && state.diff.any(mask(), false)); for (auto& b : part) b.setVisible(chosen != File()); missing.setVisible(chosen != File()); all.setVisible(chosen != File());
    if (const auto k = String(state.revision) + dir.getFullPathName() + String(int(state.busy)) + String(e) + chosen.getFileName(); k != key) { key = k; repaint(); }
}
void BackupPage::resized()
{
    close.setBounds(getWidth() - 60, 18, 36, 40); folder.setBounds(Left, 212, 180, 38); show.setBounds(Left + 188, 212, 180, 38); for (int i = 0; i < 4; ++i) often[i].setBounds(Left + i * (Wide / 4), 290, Wide / 4 - 6, 38); models.setBounds(Left, 340, Wide - 6, 38); now.setBounds(Left, 392, 200, 42);
    const int foot = getHeight() - 26 - 40, top = foot - 12 - NumParts * RowH; list.setBounds(Mid, 94, getWidth() - Mid - 26, jmax(60, top - 40 - 94)); for (int i = 0; i < NumParts; ++i) part[i].setBounds(Mid, top + i * RowH, 210, RowH - 5); missing.setBounds(Mid, foot, 230, 40); all.setBounds(Mid + 240, foot, 230, 40);
}
void BackupPage::paint(Graphics& g)
{
    const auto whole = getLocalBounds().toFloat(); plate(g, whole, 0); put(g, T("Automatische Sicherung"), { 26, 18, 500, 40 }, 24, 2, paper); const auto dir = p.backups.folder(); const bool on = dir != File(); const float x = Left, w = Wide - 6;
    wrap(g, T("Legt Presets, Setlists, Songs, Gitarren-Profile, MIDI-Belegung und Einstellungen als Zip-Datei ab, sobald sich etwas geändert hat."), { x, 66, w, 62 }, 15, 0, soft);
    put(g, T("Ordner"), { x, 138, w, 20 }, 12, 1, soft); { const Rectangle<float> r(x, 162, w, 38); recess(g, r, 3); auto n = dir.getFullPathName(); const auto home = File::getSpecialLocation(File::userHomeDirectory).getFullPathName(); if (n.startsWith(home + "/")) n = "~" + n.substring(home.length()); put(g, on ? n : T("Noch kein Ordner gewählt, es wird nichts gesichert"), r.reduced(12, 0), 14, 1, on ? paper : glow); }
    put(g, T("Wie oft"), { x, 266, w, 20 }, 12, 1, soft);
    { const Rectangle<float> r(x, 448, w, 54); recess(g, r, 3); String s = state.note; if (state.busy) s = T("Einen Moment …"); else if (s.isEmpty()) s = ! on ? T("Wähle zuerst einen Ordner") : state.list.empty() ? T("Noch keine Sicherung vorhanden") : T("Letzte Sicherung:") + " " + when(state.list[0].time); g.setColour(state.warning && ! state.busy ? warn : paper); g.setFont(text(14, 1)); g.drawFittedText(s, r.reduced(12, 4).toNearestInt(), Justification::centredLeft, 2, 0.9f); }
    wrap(g, T("Nicht dabei: Loops, Raw-Aufnahmen, Backing-Tracks, Videos sowie die Anmeldung bei TONE3000 und gekoppelte Handys."), { x, 516, w, 44 }, 14, 0, soft);
    if (disk) wrap(g, T("Dieser Ordner liegt auf derselben Platte wie Glutkern. Gegen einen Plattenschaden hilft eine externe Platte oder ein Cloud-Ordner."), { x, 564, w, 60 }, 14, 0, glow);

    const float mx = Mid, mw = whole.getWidth() - Mid - 26; put(g, T("Vorhandene Sicherungen"), { mx, 66, mw, 24 }, 14, 2, glow); if (state.list.empty()) { recess(g, list.getBounds().toFloat(), 3); put(g, T("Noch keine Sicherung vorhanden"), list.getBounds().toFloat(), 15, 0, soft, Justification::centred); }
    if (chosen == File()) { put(g, state.list.empty() ? String() : T("Wähle eine Sicherung, um sie mit dem jetzigen Stand zu vergleichen."), { mx, float(list.getBottom()) + 24, mw, 30 }, 15, 0, soft, Justification::centred); return; }
    const auto& d = state.diff; const bool sure = d.file == chosen, bad = sure && ! d.ok; put(g, bad ? T("Diese Sicherung ist nicht lesbar") : T("Unterschiede zu jetzt"), { mx, float(part[0].getY()) - 30, mw, 24 }, 14, 2, bad ? warn : glow); if (! sure || bad) return;
    for (int i = 0; i < NumParts; ++i)
    {
        const auto& c = d.part[i]; StringArray s; if (c.changed > 0) s.add(T("geändert:") + " " + String(c.changed)); if (c.missing > 0) s.add(T("hier fehlend:") + " " + String(c.missing)); if (i == Presets && d.models > 0) s.add(T("fehlende Modelle und Boxen:") + " " + String(d.models)); const bool any = ! s.isEmpty(); const float y = float(part[i].getY()), h = float(part[i].getHeight());
        put(g, any ? s.joinIntoString(", ") + (c.names.isEmpty() || i >= Midi ? String() : " (" + c.names.joinIntoString(", ", 0, 8) + (c.names.size() > 8 ? U8(", …)") : ")")) : T("gleich"), { mx + 224, y, mw - 224, h }, 14, any ? 1 : 0, any && part[i].lit ? paper : soft);
    }
}
void BackupPage::paintListBoxItem(int row, Graphics& g, int w0, int h, bool)
{
    if (! isPositiveAndBelow(row, getNumRows())) return; const auto& e = state.list[(size_t) row]; const bool c = e.file == chosen; const float w = float(w0), y = float(h) - 1; g.setColour(c ? ivory : Colours::black.withAlpha(0.20f)); g.fillRoundedRectangle({ 0, 1, w, float(h) - 3 }, 3); const auto ink = c ? night : paper, low = c ? night : soft;
    put(g, when(e.time), { 12, 0, w * 0.34f, y }, 15, 1, ink); put(g, e.kind == ByHand ? T("von Hand") : e.kind == Before ? T("vor dem Zurückholen") : T("automatisch"), { w * 0.36f, 0, w * 0.34f, y }, 14, 0, low); put(g, e.presets < 0 ? T("nicht lesbar") : String(e.presets) + " Presets", { w * 0.70f, 0, w * 0.30f - 14, y }, 14, 0, e.presets < 0 && ! c ? warn : low, Justification::centredRight);
}
}
