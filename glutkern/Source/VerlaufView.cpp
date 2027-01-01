#include "VerlaufView.h"
#include "Verlauf.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void write(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static constexpr float colWhat = 190;

HistoryPage::HistoryPage(GlutkernProcessor& pr) : p(pr)
{
    for (auto* c : std::initializer_list<Component*> { &list, &back, &close }) addAndMakeVisible(c); list.setModel(this); list.setRowHeight(40); list.setWantsKeyboardFocus(false); setWantsKeyboardFocus(true); close.quiet = true; close.onClick = [this] { setVisible(false); };
    back.onClick = [this] { take(); }; back.setTooltip(T("Sichert diese Fassung wieder als Preset. Der zuletzt gesicherte Stand bleibt im Verlauf."));
}
void HistoryPage::open() { note.clear(); refresh(); setVisible(true); toFront(true); grabKeyboardFocus(); list.scrollToEnsureRowIsOnscreen(0); }
void HistoryPage::refresh()
{
    preset = p.presetFile; rows.clear(); const auto now = std::make_unique<Patch>(p.ownPatch()); auto was = std::make_unique<Patch>(); history::keep(preset);
    for (auto& f : history::versions(preset)) if (history::read(f, *was) && ! history::same(*now, *was)) { auto d = history::differences(*now, *was); const int more = d.size() - 5; if (more > 0) d.removeRange(5, more); rows.push_back({ f, history::dateText(f), d.joinIntoString(", ") + (more > 0 ? "  +" + String(more) : String()) }); }
    list.updateContent(); seen = -1; tick(); repaint();
}
int HistoryPage::row() const { const auto h = p.hearing(); for (size_t i = 0; i < rows.size(); ++i) if (h != File() && rows[i].file == h) return (int) i + 1; return 0; }
void HistoryPage::choose(int r) { if (! isPositiveAndBelow(r, getNumRows())) return; note.clear(); if (! p.hear(r == 0 ? File() : rows[(size_t) r - 1].file)) note = T("Diese Fassung ist nicht lesbar."); list.scrollToEnsureRowIsOnscreen(r); tick(); repaint(); }
void HistoryPage::take() { if (row() == 0) return; p.savePreset(preset); refresh(); note = T("Zurückgeholt und gesichert. Rückgängig führt zum Stand davor."); list.scrollToEnsureRowIsOnscreen(0); repaint(); }
void HistoryPage::tick() { if (isVisible() && p.presetFile != preset) { setVisible(false); return; } const int r = row(); if (r == seen) return; seen = r; back.setEnabled(r > 0); list.repaint(); repaint(); }
bool HistoryPage::keyPressed(const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { setVisible(false); return true; } if (k == KeyPress::upKey || k == KeyPress::downKey) { choose(jlimit(0, jmax(0, getNumRows() - 1), row() + (k == KeyPress::downKey ? 1 : -1))); return true; } return false;
}
void HistoryPage::resized() { auto r = getLocalBounds().reduced(24, 18); auto top = r.removeFromTop(40); close.setBounds(top.removeFromRight(36)); auto foot = r.removeFromBottom(34); back.setBounds(foot.removeFromLeft(260)); r.removeFromBottom(10); r.removeFromTop(66); list.setBounds(r); }
void HistoryPage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); write(g, T("Verlauf:") + " " + p.presetName, { 26, 18, float(getWidth()) - 110, 40 }, 24, 2, paper); auto b = Rectangle<float>(24, 62, float(getWidth()) - 48, 32); recess(g, b, 3);
    const int r = row(); write(g, note.isNotEmpty() ? note : r > 0 ? T("Du hörst die Fassung vom") + " " + rows[(size_t) r - 1].date + ". " + T("Schließen führt zurück zum jetzigen Stand.") : T("Ein Klick spielt eine Fassung zum Probehören. Verändert wird dabei nichts."), b.reduced(12, 0), 14, 1, r > 0 ? glow : paper);
    if (rows.empty()) { write(g, preset == File() ? T("Sichere den Sound zuerst als Preset. Ab dann merkt sich Glutkern jede Fassung.") : T("Noch keine andere Fassung. Bei jedem Sichern kommt eine dazu."), list.getBounds().toFloat(), 16, 0, soft, Justification::centred); return; }
    const float x = float(list.getX()) + 12; write(g, T("Gesichert"), { x, 102, colWhat, 20 }, 12, 1, soft); write(g, T("Anders als jetzt"), { x + colWhat, 102, 400, 20 }, 12, 1, soft);
}
void HistoryPage::paintListBoxItem(int i, Graphics& g, int w, int h, bool)
{
    if (! isPositiveAndBelow(i, getNumRows())) return; const bool c = i == row(); const auto r = Rectangle<float>(0, 1, float(w), float(h) - 3); g.setColour(c ? ivory : Colours::black.withAlpha(0.20f)); g.fillRoundedRectangle(r, 3); const auto ink = c ? night : paper, low = c ? night : soft;
    if (i == 0) { write(g, T("Jetziger Stand"), r.withTrimmedLeft(12), 15, 1, ink); return; } const auto& v = rows[(size_t) i - 1]; write(g, v.date, r.withTrimmedLeft(12).withWidth(colWhat - 10), 14.5f, 1, ink); write(g, v.what, r.withTrimmedLeft(12 + colWhat).withTrimmedRight(12), 13.5f, 0, low);
}
}
