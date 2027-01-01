#include "SongView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static String bpmText(double b) { return b > 0 ? String(b, std::abs(b - std::round(b)) < 0.05 ? 0 : 1) + " BPM" : U8("–"); }
static String mmss(double t) { const int q = int(jmax(0.0, t)); return String(q / 60) + ":" + String(q % 60).paddedLeft('0', 2); }

SongPage::SongPage(GlutkernProcessor& pr) : p(pr), s(pr.songs)
{
    for (auto* c : std::initializer_list<Component*> { &names, &notes, &presets, &sets, &tab, &close, &fresh, &keep, &attach, &play, &more, &scene, &tempo, &track, &drums, &tune, &tuneTrack, &autoplay, &autoCue, &tuneCues }) addAndMakeVisible(c); names.setModel(this); names.setRowHeight(34); setWantsKeyboardFocus(true);
    notes.setMultiLine(true, true); notes.setReturnKeyStartsNewLine(true); notes.setFont(text(16)); notes.setIndents(12, 10); notes.onTextChange = [this] { changed = true; wait = 30; }; notes.onFocusLost = [this] { keepNotes(); }; notes.onEscapeKey = [this] { keepNotes(); grabKeyboardFocus(); };
    tab.look(true); presets.onClick = [this] { if (openPresets) openPresets(); }; sets.onClick = [this] { if (openSets) openSets(); }; close.quiet = true; close.onClick = [this] { setVisible(false); }; drums.lamp = autoplay.lamp = autoCue.lamp = true; tuneCues.onClick = [this] { if (openPractice) openPractice(false); }; tuneCues.setTooltip(T("Szene oder Solo-Boost an einer Stelle im Backing-Track von selbst wechseln lassen")); autoCue.onClick = [this] { s.edit(s.name(), [](Songs::Song& q) { q.autoCue = ! q.autoCue; }); refresh(); };
    fresh.onClick = [this] { create(); }; fresh.setTooltip(T("Merkt sich Preset, Szene, Tempo, Backing-Track und Drums, so wie sie gerade eingestellt sind")); keep.onClick = [this] { keepNotes(); note = s.update() && p.dirty ? T("Das Preset selbst hat ungesicherte Änderungen.") : String(); refresh(); }; keep.setTooltip(T("Sichert Preset, Tempo, Track und Drums, wie sie jetzt eingestellt sind, in diesen Song"));
    attach.onClick = [this] { setMenu(); }; play.onClick = [this] { s.toggle(); tick(); }; play.menu = [this] { midiMenu(p, play, action::SongPlay); }; more.onClick = [this] { songMenu(); }; scene.onClick = [this] { sceneMenu(); }; scene.setTooltip(T("Mit dieser Szene fängt der Song an")); track.onClick = [this] { trackMenu(); };
    tempo.onClick = [this] { ask(T("Tempo in BPM"), String(s.song().bpm), T("Übernehmen"), [this](String n) { const double v = n.replaceCharacter(',', '.').getDoubleValue(); if (v <= 0) return; s.edit(s.name(), [v](Songs::Song& q) { q.bpm = jlimit(40.0, 240.0, v); }); p.setGlobal(GTempo, float(s.song().bpm)); refresh(); }); };
    drums.onClick = [this] { const bool on = ! s.song().drums; if (! on && s.playing()) p.practice.setDrums(false); s.edit(s.name(), [on](Songs::Song& q) { q.drums = on; }); refresh(); }; autoplay.onClick = [this] { s.edit(s.name(), [](Songs::Song& q) { q.autoplay = ! q.autoplay; }); refresh(); }; tune.onClick = [this] { if (openPractice) openPractice(true); }; tuneTrack.onClick = [this] { if (openPractice) openPractice(false); };
}
SongPage::~SongPage() { keepNotes(); names.setModel(nullptr); }
bool SongPage::keyPressed(const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { setVisible(false); return true; } if (k == KeyPress::spaceKey) { s.toggle(); tick(); return true; }
    if (k == KeyPress::downKey || k == KeyPress::upKey) { const int i = list.indexOf(s.name()) + (k == KeyPress::downKey ? 1 : -1); if (isPositiveAndBelow(i, list.size())) { keepNotes(); note.clear(); s.load(list[i]); refresh(); } return true; } return false;
}
void SongPage::open() { note.clear(); s.reread(); notesFor.clear(); refresh(); setVisible(true); toFront(true); grabKeyboardFocus(); }
void SongPage::refresh()
{
    keepNotes(); seen = s.revision; list = Songs::names(); names.updateContent(); const int i = list.indexOf(s.name()); if (i >= 0) names.selectRow(i); else names.deselectAllRows(); const bool on = s.name().isNotEmpty();
    for (auto* c : std::initializer_list<Component*> { &notes, &keep, &attach, &play, &more, &scene, &tempo, &track, &drums, &tune, &tuneTrack, &autoplay, &autoCue, &tuneCues }) c->setVisible(on);
    if (notesFor != s.name() || written != s.song().notes) { notesFor = s.name(); notes.setText(s.song().notes, false); written = notes.getText(); }
    if (on) { const auto& q = s.song(); Setlists::Step x; x.preset = q.preset; x.scene = q.scene; scene.setButtonText(p.sets.sceneName(x)); tempo.setButtonText(T("Ändern")); track.setButtonText(q.track == File() ? T("Datei laden") : T("Ändern")); tuneTrack.setVisible(q.track != File()); tuneCues.setVisible(q.track != File()); autoCue.setVisible(q.track != File() && ! q.cues.empty()); } tick(); names.repaint(); repaint();
}
void SongPage::keepNotes()      // gehoert immer zu dem Song, fuer den getippt wurde
{
    changed = false; const auto t = notes.getText(); if (notesFor.isEmpty() || t == written) return; written = t; s.edit(notesFor, [&](Songs::Song& q) { q.notes = t; }); seen = s.revision;
}
String SongPage::clock() const { const auto& u = p.practice; if (s.name().isEmpty() || s.song().track == File()) return {}; if (u.file() != s.song().track) return {}; return u.state() == Practice::State::Loading ? T("Lädt …") : u.state() == Practice::State::Failed ? u.error() : mmss(u.position()) + " / " + mmss(u.length()); }
void SongPage::tick()
{
    if (! isVisible()) return; if (changed && --wait <= 0) keepNotes(); if (seen != s.revision) { refresh(); return; } const bool on = s.playing(); play.look(on); if (const auto t = on ? String("Stopp") : String("Start"); play.getButtonText() != t) play.setButtonText(t); play.setEnabled(on || s.song().track != File() || s.song().drums);
    drums.look(s.song().drums); autoplay.look(s.song().autoplay); autoCue.look(s.song().autoCue); if (++count % 10 == 0 || on) { const bool d = s.differs(); keep.look(d); keep.setEnabled(d); } if (const auto c = clock(); c != shownClock) { shownClock = c; repaint(line(RowTrack).getSmallestIntegerContainer()); }
}
void SongPage::resized()
{
    auto r = getLocalBounds().reduced(24, 18); auto top = r.removeFromTop(40); close.setBounds(top.removeFromRight(36)); top.removeFromLeft(236); for (auto* b : { &presets, &sets, &tab }) { b->setBounds(top.removeFromLeft(128).reduced(0, 3)); top.removeFromLeft(6); } r.removeFromTop(12); auto foot = r.removeFromBottom(34); r.removeFromBottom(10);
    fresh.setBounds(foot.removeFromLeft(150)); foot.removeFromLeft(86); keep.setBounds(foot.removeFromLeft(240)); foot.removeFromLeft(8); attach.setBounds(foot.removeFromLeft(230)); autoplay.setBounds(foot.removeFromRight(290)); names.setBounds(r.removeFromLeft(220)); r.removeFromLeft(16); card = r;
    auto q = r.reduced(16, 10); head = q.removeFromTop(jmin(46, r.getHeight() / 6)); auto h = head; more.setBounds(h.removeFromRight(40).withSizeKeepingCentre(40, 34)); h.removeFromRight(8); play.setBounds(h.removeFromRight(130).withSizeKeepingCentre(130, 34)); head.setRight(h.getRight() - 12);
    const auto place = [&](int i, std::initializer_list<Btn*> bs) { auto l = line(i).toNearestInt(); l.removeFromRight(8); for (auto* b : bs) { b->setBounds(l.removeFromRight(130).withSizeKeepingCentre(130, jmin(30, l.getHeight() - 4))); l.removeFromRight(8); } }; place(RowSound, { &scene }); place(RowTempo, { &tempo }); place(RowTrack, { &track, &tuneTrack }); place(RowDrums, { &drums, &tune }); place(RowCues, { &autoCue, &tuneCues });
    q.removeFromTop(int(line(RowCues).getBottom()) - head.getBottom() + 34); notes.setBounds(q);
}
Rectangle<float> SongPage::line(int i) const { const float h = jlimit(26.0f, 44.0f, float(card.getHeight()) * 0.085f); return { float(card.getX() + 16), float(head.getBottom()) + 8 + float(i) * (h + 4), float(card.getWidth() - 32), h }; }
void SongPage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); put(g, T("Songs"), { 26, 18, 220, 40 }, 24, 2, paper); const auto bad = s.trouble(); const auto msg = bad.isNotEmpty() ? bad : note; put(g, msg, { 670, 18, float(getWidth()) - 670 - 76, 40 }, 14, 1, warn, Justification::centredRight);
    if (s.name().isEmpty()) { put(g, list.isEmpty() ? T("Noch kein Song. Stell Preset, Tempo, Track und Drums ein und klick auf „Neuer Song“.") : T("Ein Klick auf einen Song lädt alles auf einmal."), card.toFloat(), 16, 0, soft, Justification::centred); return; }
    recess(g, card.toFloat(), 5); const auto& q = s.song(); put(g, s.name(), head.toFloat(), 26, 2, paper); const auto show = [&](int i, const String& what, const String& value, const String& more2, float room, bool dim = false)
    {
        auto r = line(i); g.setColour(raised.withAlpha(0.72f)); g.fillRoundedRectangle(r, 5); r.removeFromLeft(12); r.removeFromRight(room); put(g, what, r.removeFromLeft(130), 14, 1, soft); const float w = jmin(r.getWidth() * (more2.isEmpty() ? 1.0f : 0.62f), GlyphArrangement::getStringWidth(text(16, 1), value) + 18); put(g, value, r.removeFromLeft(w), 16, 1, dim ? soft : paper); put(g, more2, r, 13, 0, soft);
    };
    const auto file = library::presets().getChildFile(q.preset); show(RowSound, "Preset", File::createFileWithoutCheckingPath("/" + q.preset).getFileNameWithoutExtension(), file != p.presetFile ? T("gerade klingt ein anderes") : String(), 150); show(RowTempo, "Tempo", bpmText(q.bpm), {}, 150);
    String how; if (q.track != File()) { how = clock(); const int sp = roundToInt(q.t[1]), st = roundToInt(q.t[2]); if (sp != 100) how << "   " << sp << " %"; if (st != 0) how << "   " << (st > 0 ? "+" : "") << st << " " << T("HT"); if (q.t[3] > 0.5f) how << "   " << T("Schleife"); } show(RowTrack, "Backing-Track", q.track == File() ? T("Keiner") : q.track.getFileNameWithoutExtension(), how, q.track == File() ? 150.0f : 290.0f, q.track == File());
    show(RowDrums, "Drums", T(grooves[jlimit(0, NumGrooves - 1, roundToInt(q.d[2]))].name), {}, 290, ! q.drums);
    String list2; for (auto& c : q.cues) list2 << (list2.isEmpty() ? "" : "    ") << mmss(c.at) << " " << s.cueName(c); const bool none = q.cues.empty(); show(RowCues, T("Wechsel"), none ? T(q.track == File() ? "Nur mit Backing-Track" : "Keine") : list2, {}, q.track == File() ? 150.0f : 290.0f, none || ! q.autoCue); put(g, T("Notizen"), { float(notes.getX()) + 2, float(notes.getY()) - 26, 300, 24 }, 14, 1, soft);
}
void SongPage::paintListBoxItem(int i, Graphics& g, int w, int h, bool) { if (! isPositiveAndBelow(i, list.size())) return; const bool c = list[i] == s.name(); auto r = Rectangle<float>(float(w), float(h)).reduced(0, 1); if (c) { g.setColour(ivory); g.fillRoundedRectangle(r, 4); } auto t = r.reduced(12, 0); if (c && s.playing()) { lampDot(g, { t.getRight() - 4, t.getCentreY() }, 3.6f, true); t.removeFromRight(16); } put(g, list[i], t, 15, c ? 1 : 0, c ? night : paper); }
void SongPage::listBoxItemClicked(int i, const MouseEvent& e) { if (! isPositiveAndBelow(i, list.size())) return; keepNotes(); note.clear(); if (! e.mods.isPopupMenu() || list[i] != s.name()) s.load(list[i]); refresh(); grabKeyboardFocus(); if (e.mods.isPopupMenu()) songMenu(); }
bool SongPage::isInterestedInFileDrag(const StringArray& f) { return s.name().isNotEmpty() && f.size() == 1 && File(f[0]).hasFileExtension(Practice::extensions()); }
void SongPage::filesDropped(const StringArray& f, int, int) { s.setTrack(File(f[0])); refresh(); }

// ---- Menues und Eingaben
void SongPage::ask(const String& title, const String& was, const String& button, std::function<void(String)> then)
{
    dialog = std::make_unique<AlertWindow>(title, "", MessageBoxIconType::NoIcon); dialog->setLookAndFeel(&getLookAndFeel()); dialog->addTextEditor("n", was); dialog->addButton(button, 1, KeyPress(KeyPress::returnKey)); dialog->addButton(T("Abbrechen"), 0, KeyPress(KeyPress::escapeKey)); Component::SafePointer<SongPage> q(this);
    dialog->enterModalState(true, ModalCallbackFunction::create([q, then](int ok) { if (! q) return; const auto n = q->dialog->getTextEditorContents("n").trim(); q->dialog.reset(); if (ok) then(n); }));
}
void SongPage::create()
{
    keepNotes(); if (p.presetFile == File()) { note = T("Sichere den Sound zuerst als Preset."); repaint(); return; } const auto u = p.practice.file(); ask(T("Neuer Song"), u != File() ? u.getFileNameWithoutExtension() : p.presetName, T("Anlegen"), [this](String n) { note = s.create(n).isNotEmpty() && p.dirty ? T("Das Preset selbst hat ungesicherte Änderungen.") : String(); refresh(); });
}
void SongPage::songMenu()
{
    PopupMenu m; const auto n = s.name(); m.addSectionHeader(n); m.addItem(1, T("Umbenennen …")); m.addItem(2, T("Doppeln")); m.addItem(3, T("Im Finder zeigen")); m.addSeparator(); m.addItem(4, T("In den Papierkorb")); Component::SafePointer<SongPage> q(this);
    m.showMenuAsync(PopupMenu::Options(), [q, n](int r)
    {
        if (! q || r == 0 || q->s.name() != n) return; q->keepNotes(); auto& s = q->s; if (r == 1) { q->ask(T("Umbenennen"), n, T("Umbenennen"), [q](String to) { q->keepNotes(); q->note = q->s.rename(to) ? String() : T("Den Namen gibt es schon."); q->refresh(); }); return; }
        if (r == 2) s.duplicate(); else if (r == 3) Songs::fileOf(n).revealToUser(); else if (r == 4 && s.trash()) q->note = T("Im Papierkorb: ") + n; q->refresh();
    });
}
void SongPage::sceneMenu()
{
    const auto& k = p.sets.info(s.song().preset); if (! k.there) return; PopupMenu m; Setlists::Step x; x.preset = s.song().preset; for (int c = 0; c < NumScenes; ++c) if (k.scenes >> c & 1) { x.scene = c; m.addItem(c + 1, p.sets.sceneName(x), true, c == s.song().scene); } Component::SafePointer<SongPage> q(this); const auto n = s.name();
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(scene), [q, n](int r) { if (! q || r == 0) return; q->s.edit(n, [r](Songs::Song& e) { e.scene = r - 1; }); q->refresh(); });
}
void SongPage::trackMenu()
{
    PopupMenu m; m.addItem(1, T("Audiodatei wählen") + U8(" …")); const auto l = p.practice.recent(); if (! l.isEmpty()) { m.addSeparator(); m.addSectionHeader(T("Zuletzt")); for (int i = 0; i < l.size(); ++i) m.addItem(10 + i, l[i].getFileNameWithoutExtension(), true, l[i] == s.song().track); } m.addSeparator(); m.addItem(2, T("Ohne Backing-Track"), s.song().track != File()); Component::SafePointer<SongPage> q(this); const auto n = s.name();
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(track), [q, l, n](int r)
    {
        if (! q || r == 0 || q->s.name() != n) return; if (r == 2) q->s.setTrack({}); else if (r >= 10) q->s.setTrack(l[r - 10]); else
        {
            const auto was = q->s.song().track; q->chooser = std::make_unique<FileChooser>(T("Audiodatei wählen"), was.existsAsFile() ? was.getParentDirectory() : File::getSpecialLocation(File::userMusicDirectory), "*." + String(Practice::extensions()).replace(";", ";*."));
            q->chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [q, n](const FileChooser& c) { if (q && c.getResult() != File() && q->s.name() == n) { q->s.setTrack(c.getResult()); q->refresh(); } });
        }
        q->refresh();
    });
}
void SongPage::setMenu()
{
    const auto l = Setlists::names(); const auto n = s.name(); const auto add = [this, n](const String& to) { auto& q = p.sets; if (to.isNotEmpty() && to != q.name()) q.open(to); note = q.addSong(n) ? T("Angefügt an:") + " " + q.name() : T("Die Setlist ließ sich nicht sichern"); refresh(); }; if (l.size() < 2) { add(l.isEmpty() ? String() : l[0]); return; }
    PopupMenu m; for (int i = 0; i < l.size(); ++i) m.addItem(i + 1, l[i], ! p.sets.running() || l[i] == p.sets.name(), l[i] == p.sets.name()); Component::SafePointer<SongPage> q(this);      // eine laufende Setlist wird nicht gewechselt
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(attach), [q, l, add](int r) { if (q && r > 0) add(l[r - 1]); });
}
} // namespace ui
