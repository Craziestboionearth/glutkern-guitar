#include "RawView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static const Colour recRed { 0xffd2321f };
static void write(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
String clockText(double t) { const auto s = (int64) jmax(0.0, t); const auto two = [](int64 v) { return String(v).paddedLeft('0', 2); }; return s >= 3600 ? String(s / 3600) + ":" + two(s / 60 % 60) + ":" + two(s % 60) : String(s / 60) + ":" + two(s % 60); }

void RecBtn::paintButton(Graphics& g, bool over, bool down)
{
    const bool on = seconds >= 0; auto r = getLocalBounds().toFloat().reduced(1).withTrimmedBottom(1); const auto f = on ? recRed.darker(0.15f) : raised.brighter(over ? 0.12f : 0.03f); g.setColour(Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(r.translated(0, 1.6f), 5); if (down) r = r.translated(0, 1);
    g.setGradientFill(ColourGradient(f.brighter(0.12f), 0, r.getY(), f.darker(0.12f), 0, r.getBottom(), false)); g.fillRoundedRectangle(r, 5); g.setColour(Colours::white.withAlpha(0.16f)); g.fillRect(r.getX() + 3, r.getY(), r.getWidth() - 6, 1.0f);
    const auto c = Point<float>(r.getX() + 19, r.getCentreY()); if (on) { g.setColour(paper); g.fillRoundedRectangle(Rectangle<float>(12, 12).withCentre(c), 2); } else { g.setColour(Colours::black.withAlpha(0.5f)); g.fillEllipse(Rectangle<float>(18, 18).withCentre(c)); g.setColour(recRed.brighter(over ? 0.25f : 0.05f)); g.fillEllipse(Rectangle<float>(14, 14).withCentre(c)); }
    g.setColour(paper); g.setFont(ui::text(on ? 18.0f : 14.5f, 1)); g.drawFittedText(on ? clockText(seconds) : T(getButtonText()), r.withTrimmedLeft(34).withTrimmedRight(6).toNearestInt(), Justification::centred, 1, 0.7f);
}

RawBar::RawBar(GlutkernProcessor& pr) : p(pr)
{
    for (auto* b : std::initializer_list<Btn*> { &rec, &play, &loop, &exp, &list, &finder, &past }) addAndMakeVisible(b); past.onClick = [this] { if (openPast) openPast(); }; past.menu = [this] { midiMenu(p, past, action::RawKeep); }; past.setTooltip(T("Holt zurück, was du in den letzten Minuten gespielt hast, auch ohne Aufnahme")); loop.lamp = true; auto& s = p.studio; rec.onClick = [this] { p.perform(action::RawRecord); }; rec.menu = [this] { midiMenu(p, rec, action::RawRecord); }; play.onClick = [this] { p.perform(action::RawPlay); }; play.menu = [this] { midiMenu(p, play, action::RawPlay); };
    loop.onClick = [&s] { s.player.loop = ! s.player.loop; }; exp.onClick = [&s] { if (s.exporter.running()) s.exporter.cancel(); else s.exportTake(s.selected()); }; list.onClick = [this] { if (openList) openList(); }; finder.onClick = [&s] { s.exported.revealToUser(); };
    rec.setTooltip(T("Nimmt die trockene Gitarre auf. Dein Spiel klingt dabei weiter durch den Amp.")); play.setTooltip(T("Spielt den Take statt der Gitarre durch den aktuellen Sound")); loop.setTooltip(T("Wiederholt den Take")); exp.setTooltip(T("Rechnet den Take durch den aktuellen Sound in eine WAV-Datei")); tick();
}
bool RawBar::active() const { const auto& s = p.studio; return s.show || s.rec.recording() || s.player.playing() || s.exporter.running(); }
void RawBar::resized()
{
    auto r = getLocalBounds().withTrimmedTop(4).reduced(16, 8); const auto left = [&r](Btn& b, int w) { b.setBounds(r.removeFromLeft(w).reduced(0, 3)); r.removeFromLeft(6); }; const auto right = [&r](Btn& b, int w) { b.setBounds(r.removeFromRight(w).reduced(0, 3)); r.removeFromRight(6); };
    left(rec, 126); left(play, 98); left(loop, 70); left(past, 100); right(list, 80); right(exp, 104); if (finder.isVisible()) right(finder, 140); r.removeFromLeft(6); r.removeFromRight(6); track = r.reduced(0, 6);
}
void RawBar::paint(Graphics& g)
{
    g.setColour(Colours::black.withAlpha(0.38f)); g.fillRect(0, 0, getWidth(), 1); g.setColour(Colours::white.withAlpha(0.12f)); g.fillRect(0, 1, getWidth(), 1); auto t = track.toFloat(); recess(g, t, 3); auto& s = p.studio; const auto in = t.reduced(12, 0); const auto fill = [&](float f, Colour c) { g.setColour(c.withAlpha(0.35f)); g.fillRoundedRectangle(t.withWidth(jmax(4.0f, t.getWidth() * f)), 3); };
    if (s.rec.recording())
    {
        const double sec = s.rec.seconds(), lost = s.rec.lostSeconds(); const float pk = s.rec.peak(); String m = T("Nimmt trocken auf"); bool warnung = true; if (lost > 0) m = T("Lücken, Laufwerk zu langsam:") + " " + String(lost, 2) + " s"; else if (sec <= 0 && Time::getMillisecondCounter() - s.startedAt > 1000) m = T("Es läuft kein Audio"); else if (sec > 3 && pk < 1e-4f) m = T("Kein Signal am Eingang"); else warnung = false;
        g.setColour(recRed.withAlpha(0.22f)); g.fillRoundedRectangle(t, 3); write(g, m, in, 13, 1, warnung ? warn : paper); if (pk > 0) write(g, "Peak " + String(Decibels::gainToDecibels(pk), 1) + " dB", in, 13, 1, pk >= 0.999f ? warn : soft, Justification::centredRight); return;
    }
    if (s.exporter.running()) { fill(s.exporter.progress(), glow); write(g, T("Exportiert gerade:") + " " + String(roundToInt(s.exporter.progress() * 100)) + " %", in, 13, 1, paper); return; }
    if (s.clipPlaying()) { write(g, clockText(s.player.position()), in, 13, 1, paper, Justification::centredRight); write(g, T("Riff-Rückblick"), in.withTrimmedRight(110), 13, 1, glow); return; }
    const auto cur = s.selected(); const auto k = cur != File() ? s.info(cur) : raw::Take(); const double pos = s.position(); if (k.seconds > 0) { const float f = float(jlimit(0.0, 1.0, pos / k.seconds)); fill(f, s.player.playing() ? glow : soft); g.setColour(s.player.playing() ? glow : soft); g.fillRect(t.getX() + (t.getWidth() - 2) * f, t.getY() + 3, 2.0f, t.getHeight() - 6); }
    if (s.message.isNotEmpty() && ! s.player.playing()) { write(g, s.message, in, 13, 1, s.warning ? warn : paper); return; } if (k.seconds <= 0) { write(g, T("Drück auf Aufnahme. Gespeichert wird die trockene Gitarre, der Sound bleibt änderbar."), in, 13, 0, soft); return; }
    write(g, clockText(pos) + " / " + clockText(k.seconds), in, 13, 1, paper, Justification::centredRight); write(g, k.name, in.withTrimmedRight(110), 13, 1, paper);
}
void RawBar::mouseMove(const MouseEvent& e) { setMouseCursor(track.contains(e.getPosition()) && ! p.studio.rec.recording() && p.studio.selected() != File() ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }
void RawBar::mouseDown(const MouseEvent& e) { mouseDrag(e); }
void RawBar::mouseDrag(const MouseEvent& e) { auto& s = p.studio; if (e.mods.isPopupMenu() || ! track.contains(e.mouseDownPosition.toInt()) || s.rec.recording() || s.exporter.running() || s.clipPlaying() || s.selected() == File()) return; s.seek(jlimit(0.0, 0.999, double(e.position.x - float(track.getX())) / track.getWidth()) * s.info(s.selected()).seconds); repaint(track); }
void RawBar::tick()
{
    auto& s = p.studio; const bool on = s.rec.recording(), pl = s.player.playing(), ex = s.exporter.running(), have = s.selected() != File(); if (const double t = on ? std::floor(s.rec.seconds()) : -1; ! approximatelyEqual(t, rec.seconds)) { rec.seconds = t; rec.repaint(); }
    play.setButtonText(pl ? "Stopp" : "Abspielen"); play.look(pl); play.setEnabled(! on); loop.look(s.player.loop); exp.setButtonText(ex ? "Abbrechen" : "Exportieren"); exp.setEnabled(ex || (have && ! on)); if (const bool f = s.exported != File() && ! on && ! ex; f != finder.isVisible()) { finder.setVisible(f); resized(); repaint(); }
    const auto k = s.message + s.selected().getFullPathName() + String(int(on)) + String(int(pl)) + String(int(ex)) + String(s.changes); if (k != key) { key = k; repaint(); } else if (on || pl || ex) repaint(track);
}

RawPage::RawPage(GlutkernProcessor& pr) : p(pr)
{
    for (auto* c : std::initializer_list<Component*> { &list, &play, &sound, &exp, &ren, &cut, &finder, &del, &folder, &close }) addAndMakeVisible(c); list.setModel(this); list.setRowHeight(38); close.quiet = true; close.onClick = [this] { setVisible(false); }; folder.onClick = folder.menu = [this] { folderMenu(); }; setWantsKeyboardFocus(true);
    for (auto [b, a] : { std::pair<Btn*, int> { &play, Play }, { &sound, Sound }, { &exp, Export }, { &ren, Rename }, { &cut, Cut }, { &finder, Reveal }, { &del, Trash } }) b->onClick = [this, a = a] { act(a); }; sound.setTooltip(T("Lädt den Sound, mit dem dieser Take aufgenommen wurde")); exp.setTooltip(T("Rechnet den Take durch den aktuellen Sound in eine WAV-Datei"));
}
void RawPage::open() { refresh(); setVisible(true); toFront(true); grabKeyboardFocus(); }
int RawPage::row() const { for (size_t i = 0; i < takes.size(); ++i) if (takes[i].file == p.studio.selected()) return (int) i; return -1; }
void RawPage::refresh() { takes = p.studio.takes(); seen = p.studio.changes; list.updateContent(); if (const int r = row(); r >= 0) list.scrollToEnsureRowIsOnscreen(r); key.clear(); tick(); repaint(); }
void RawPage::tick()
{
    auto& s = p.studio; if (seen != s.changes) { refresh(); return; } const int r = row(); const bool on = s.rec.recording(), pl = s.player.playing(), ex = s.exporter.running(); const auto k = s.message + String(r) + String(int(on)) + String(int(pl)) + String(int(ex)); if (k == key) return; key = k;
    play.setButtonText(pl ? "Stopp" : "Abspielen"); play.look(pl); play.setEnabled(r >= 0 && ! on); sound.setEnabled(r >= 0 && takes[(size_t) r].hasSound); exp.setEnabled(r >= 0 && ! ex && ! on); for (auto* b : { &ren, &finder, &del }) b->setEnabled(r >= 0); cut.setEnabled(r >= 0 && ! on); list.repaint(); repaint();
}
void RawPage::resized()
{
    auto r = getLocalBounds().reduced(24, 18); close.setBounds(r.removeFromTop(40).removeFromRight(36)); auto foot = r.removeFromBottom(34); r.removeFromBottom(10); folder.setBounds(foot.removeFromRight(110)); for (auto [b, w] : { std::pair<Btn*, int> { &play, 110 }, { &sound, 180 }, { &exp, 120 }, { &ren, 130 }, { &cut, 120 }, { &finder, 150 }, { &del, 170 } }) { b->setBounds(foot.removeFromLeft(w)); foot.removeFromLeft(8); } r.removeFromTop(68); list.setBounds(r);
}
static constexpr float colDate = 0.42f, colLen = 0.57f, colSound = 0.66f, colKind = 0.89f;
void RawPage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); auto& s = p.studio; write(g, T("Raw-Takes"), { 26, 18, 400, 40 }, 24, 2, paper); write(g, raw::Studio::folder().getFullPathName(), { 430, 18, float(getWidth()) - 510, 40 }, 13, 0, soft, Justification::centredRight); auto b = Rectangle<float>(24, 62, float(getWidth()) - 48, 32); recess(g, b, 3);
    write(g, s.message.isNotEmpty() ? s.message : T("Klick wählt einen Take, Doppelklick spielt ihn, Rechtsklick zeigt alle Aktionen."), b.reduced(12, 0), 14, 1, s.message.isNotEmpty() && s.warning ? warn : paper);
    const float w = float(list.getVisibleRowWidth()), x = float(list.getX()); for (auto [t, c] : { std::pair<const char*, float> { "Take", 0.0f }, { "Datum", colDate }, { "Dauer", colLen }, { "Aufgenommen mit", colSound } }) write(g, T(t), { x + 12 + w * c, 102, 240, 20 }, 12, 1, soft); if (takes.empty()) write(g, T("Noch keine Takes. Drück auf Aufnahme und spiel los."), list.getBounds().toFloat(), 16, 0, soft, Justification::centred);
}
void RawPage::paintListBoxItem(int i, Graphics& g, int w0, int h, bool)
{
    if (! isPositiveAndBelow(i, (int) takes.size())) return; const auto& t = takes[(size_t) i]; const bool c = t.file == p.studio.selected(); const float w = float(w0); auto r = Rectangle<float>(0, 1, w, float(h) - 3); g.setColour(c ? ivory : Colours::black.withAlpha(0.20f)); g.fillRoundedRectangle(r, 3); const auto ink = c ? night : paper, low = c ? night : soft;
    const auto cell = [&](const String& s, float a, float b, float size, int bold, Colour k) { write(g, s, { 12 + w * a, 0, w * (b - a) - 20, float(h) - 1 }, size, bold, k); }; cell(t.name, 0, colDate, 15, 1, ink); cell(t.date.formatted("%Y-%m-%d  %H:%M"), colDate, colLen, 13.5f, 0, low); cell(clockText(t.seconds), colLen, colSound, 14, 1, ink); cell(t.hasSound ? (t.sound.isEmpty() ? T("Neuer Sound") : t.sound) : String(CharPointer_UTF8("–")), colSound, colKind, 13.5f, 0, low);
    cell(String(t.rate / 1000, std::fmod(t.rate, 1000.0) > 0 ? 1 : 0) + " kHz" + (t.lost > 0 ? "  !" : t.channels > 1 ? "  Stereo" : ""), colKind, 1.015f, 13, 0, t.lost > 0 && ! c ? warn : low);
}
void RawPage::listBoxItemClicked(int i, const MouseEvent& e)
{
    if (! isPositiveAndBelow(i, (int) takes.size())) return; p.studio.select(takes[(size_t) i].file); tick(); if (! e.mods.isPopupMenu()) return;
    PopupMenu m; m.addSectionHeader(takes[(size_t) i].name); for (auto [b, a] : { std::pair<Btn*, int> { &play, Play }, { &sound, Sound }, { &exp, Export }, { &cut, Cut }, { &ren, Rename }, { &finder, Reveal }, { &del, Trash } }) { if (a == Rename || a == Trash) m.addSeparator(); m.addItem(a, T(b->getButtonText()), b->isEnabled()); } Component::SafePointer<RawPage> s(this); m.showMenuAsync(PopupMenu::Options(), [s](int r) { if (s && r > 0) s->act(r); });
}
void RawPage::listBoxItemDoubleClicked(int i, const MouseEvent&) { if (isPositiveAndBelow(i, (int) takes.size())) { p.studio.select(takes[(size_t) i].file); p.studio.play(); } }
bool RawPage::keyPressed(const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { setVisible(false); return true; } if (k == KeyPress::spaceKey) { p.studio.togglePlay(); return true; } if ((k == KeyPress::deleteKey || k == KeyPress::backspaceKey) && row() >= 0) { trash(); return true; }
    if ((k == KeyPress::upKey || k == KeyPress::downKey) && ! takes.empty()) { const int r = jlimit(0, (int) takes.size() - 1, row() + (k == KeyPress::downKey ? 1 : -1)); p.studio.select(takes[(size_t) r].file); list.scrollToEnsureRowIsOnscreen(r); tick(); return true; } return false;
}
void RawPage::tell(raw::Studio::Outcome o) { using S = raw::Studio; if (o != S::Done) p.studio.say(T(o == S::NameTaken ? "Diesen Take-Namen gibt es schon." : o == S::InUse ? "Dieser Take wird gerade aufgenommen." : "Das hat nicht geklappt."), true); refresh(); }
void RawPage::act(int a)
{
    auto& s = p.studio; const auto f = s.selected(); if (f == File()) return; if (a == Play) s.togglePlay(); else if (a == Export) s.exportTake(f); else if (a == Rename) rename(); else if (a == Reveal) f.revealToUser(); else if (a == Trash) trash(); else if (a == Cut) { if (! openCut || ! openCut(f)) s.say(T("Dieser Take lässt sich hier nicht zuschneiden. Es gehen Takes bis 20 Minuten."), true); }
    else if (a == Sound) { if (s.restoreSound(f)) s.say(T("Originalsound geladen:") + " " + (p.presetName.isEmpty() ? T("Neuer Sound") : p.presetName), false); else s.say(T("Das hat nicht geklappt."), true); }
}
void RawPage::rename()
{
    const auto f = p.studio.selected(); dialog = std::make_unique<AlertWindow>(T("Take umbenennen"), "", MessageBoxIconType::NoIcon); dialog->setLookAndFeel(&getLookAndFeel()); dialog->addTextEditor("n", f.getFileNameWithoutExtension()); dialog->addButton(T("Umbenennen"), 1, KeyPress(KeyPress::returnKey)); dialog->addButton(T("Abbrechen"), 0, KeyPress(KeyPress::escapeKey)); Component::SafePointer<RawPage> s(this);
    dialog->enterModalState(true, ModalCallbackFunction::create([s, f](int ok) { if (! s) return; const auto n = s->dialog->getTextEditorContents("n"); s->dialog.reset(); if (ok) s->tell(s->p.studio.rename(f, n)); }));
}
void RawPage::trash()
{
    const auto f = p.studio.selected(); Component::SafePointer<RawPage> s(this); AlertWindow::showAsync(MessageBoxOptions().withTitle(T("Take in den Papierkorb legen?")).withMessage(f.getFileNameWithoutExtension() + "\n\n" + T("Dort kannst du ihn wiederherstellen.")).withButton(T("In den Papierkorb")).withButton(T("Abbrechen")), [s, f](int r) { if (s && r == 1) s->tell(s->p.studio.remove(f)); });
}
void RawPage::folderMenu()
{
    using S = raw::Studio; PopupMenu m; m.addItem(1, T("Im Finder zeigen")); m.addItem(2, T("Ordner ändern …"), ! p.studio.rec.recording()); m.addItem(3, T("Standardordner verwenden"), S::folder() != S::defaultFolder() && ! p.studio.rec.recording()); Component::SafePointer<RawPage> s(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(folder), [s](int r)
    {
        if (! s || r == 0) return; if (r == 1) { S::folder().createDirectory(); S::folder().revealToUser(); } else if (r == 3) { S::setFolder(S::defaultFolder()); ++s->p.studio.changes; }
        else { s->chooser = std::make_unique<FileChooser>(T("Ordner für Raw-Takes wählen"), S::folder()); s->chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [s](const FileChooser& c) { const auto f = c.getResult(); if (! s || f == File()) return; if (! f.hasWriteAccess()) s->p.studio.say(T("In den Raw-Ordner lässt sich nicht schreiben."), true); else { S::setFolder(f); ++s->p.studio.changes; } }); }
    });
}
}
