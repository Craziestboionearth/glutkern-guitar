#include "BoardView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static String pieceName(const Board& b, int s)
{
    const auto& q = b.sound.chain.slot[s]; if (q.file.isNotEmpty()) return library::prettyName(File::createFileWithoutCheckingPath(File::isAbsolutePath(q.file) ? q.file : "/" + q.file)); const int k = voiceOf(q.type); return k < 0 ? T(info(q.type).name) : (q.type == TCab ? T("Box ") : String()) + info(q.type).k[(size_t) k].text(b.sound.v[0][knobOf(s, k)]);
}
static StringArray pieces(const Board& b) { StringArray r; for (int s : b.row()) r.add(pieceName(b, s)); return r; }
void drawBoard(Graphics& g, Rectangle<float> r, const Board& b)
{
    const float w = jmin(r.getHeight() * 0.86f, r.getWidth() / float(jmax(1, b.size()))); for (int s : b.row()) drawGear(g, r.removeFromLeft(w).reduced(jmin(4.0f, w * 0.06f), 1), b.sound.chain.slot[s].type, b.sound.v[0][onOf(s)] > 0.5f, b.sound.v[0] + knobOf(s, 0), 0.02f);
}
void BoardGhost::paint(Graphics& g) { g.setColour(raised.withAlpha(0.75f)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 6); g.beginTransparencyLayer(0.92f); drawBoard(g, getLocalBounds().toFloat().reduced(8, 6), board); g.endTransparencyLayer(); }

BoardView::BoardView(GlutkernProcessor& pr, ChainView& c) : p(pr), chain(c), grid(*this)
{
    for (auto* x : std::initializer_list<Component*> { &view, &save, &close }) addAndMakeVisible(x); view.setViewedComponent(&grid, false); view.setScrollBarsShown(true, false); close.quiet = true; close.onClick = [this] { if (onClose) onClose(); }; save.onClick = [this] { keep(); }; setWantsKeyboardFocus(true);
}
bool BoardView::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { if (onClose) onClose(); return true; } return false; }
void BoardView::open(int slot) { note.clear(); chain.pick(true); if (slot >= 0 && ! chain.isMarked(slot)) chain.mark(slot); if (ghost.getParentComponent() == nullptr && getParentComponent() != nullptr) getParentComponent()->addChildComponent(ghost); refresh(); setVisible(true); marked = "?"; tick(); }
void BoardView::shut() { if (! isVisible()) return; grid.held = -1; grid.dragging = false; ghost.setVisible(false); chain.carry({}, false); chain.pick(false); setVisible(false); }
void BoardView::say(const String& t, bool warnIt) { note = t; bad = warnIt; repaint(); }
void BoardView::refresh() { boards.clear(); for (auto& n : Board::names()) { Board b; if (Board::read(Board::fileOf(n), b)) boards.push_back(std::move(b)); } grid.hover = -1; grid.layout(view.getWidth() - 12); repaint(); }
void BoardView::tick()
{
    if (! isVisible()) return; if (read != p.boardsRead) { read = p.boardsRead; refresh(); } bool a = false, b = false; for (int s : chain.marks) { const int l = p.chain().laneOf(s); a = a || l == LaneA; b = b || l == LaneB; } const auto n = String((int) chain.marks.size()) + (a && b ? "!" : ""); if (n == marked) return; marked = n; mixedUp = a && b; save.setEnabled(! chain.marks.empty() && ! mixedUp); repaint();
}
void BoardView::resized()
{
    auto r = getLocalBounds().reduced(16, 14); close.setBounds(r.getRight() - 30, r.getY() - 4, 30, 30); auto left = r.removeFromLeft(250); r.removeFromLeft(18); r.removeFromRight(36); save.setBounds(left.removeFromBottom(34)); view.setBounds(r); grid.layout(r.getWidth() - 12);
}
void BoardView::paint(Graphics& g)
{
    put(g, T("Pedalboards"), { 16, 12, 250, 28 }, 21, 2, paper); g.setColour(soft); g.setFont(text(13.5f)); auto left = getLocalBounds().reduced(16, 14).removeFromLeft(250).withTrimmedTop(32).withTrimmedBottom(42); auto state = left.removeFromBottom(38);
    g.drawFittedText(T("Klick in der Kette die Effekte an, die zusammengehören, und sichere sie. Zum Einsetzen ziehst du ein Pedalboard in die Kette. Ein Doppelklick setzt es beim leuchtenden Plus ein."), left, Justification::topLeft, 8, 0.85f);
    const int n = (int) chain.marks.size(); g.setColour(mixedUp || (bad && note.isNotEmpty()) ? warn : glow); g.setFont(text(13, 1)); g.drawFittedText(mixedUp ? T("Wähle Effekte aus nur einem der beiden Wege.") : note.isNotEmpty() ? note : n ? T("Markiert:") + " " + String(n) : String(), state, Justification::bottomLeft, 2, 0.85f);
    recess(g, view.getBounds().toFloat().expanded(6, 4), 5); if (boards.empty()) put(g, T("Noch kein Pedalboard gesichert."), view.getBounds().toFloat(), 16, 0, soft, Justification::centred);
}

// ---- Karten
Rectangle<int> BoardView::Grid::cell(int i) const { const int w = getWidth() / Cols; return { (i % Cols) * w, (i / Cols) * CellH, w, CellH }; }
int BoardView::Grid::at(Point<int> q) const { for (int i = 0; i < (int) v.boards.size(); ++i) if (cell(i).reduced(4).contains(q)) return i; return -1; }
bool BoardView::Grid::onDots(Point<int> q, int i) const { return cell(i).reduced(4).removeFromTop(34).removeFromRight(40).contains(q); }
void BoardView::Grid::layout(int w) { setSize(jmax(100, w), jmax(10, ((int) v.boards.size() + Cols - 1) / Cols * CellH)); repaint(); }
void BoardView::Grid::paint(Graphics& g)
{
    const auto clip = g.getClipBounds(); for (int i = 0; i < (int) v.boards.size(); ++i)
    {
        if (! cell(i).intersects(clip)) continue; const auto& b = v.boards[(size_t) i]; auto r = cell(i).reduced(4).toFloat(); const bool h = i == hover; g.setColour(h ? raised.brighter(0.15f) : raised.withAlpha(0.72f)); g.fillRoundedRectangle(r, 5); r = r.reduced(12, 7); auto top = r.removeFromTop(20); if (h) for (int k = 0; k < 3; ++k) { g.setColour(paper); g.fillEllipse(Rectangle<float>(3.4f, 3.4f).withCentre({ top.getRight() - 4 - float(k) * 7, top.getCentreY() })); }
        put(g, b.name, top.withTrimmedRight(30), 15.5f, 1, paper); put(g, pieces(b).joinIntoString(", "), r.removeFromTop(17), 12.5f, 0, soft); r.removeFromTop(4); g.saveState(); if (i == held && dragging) g.setOpacity(0.4f); drawBoard(g, r, b); g.restoreState();
    }
}
void BoardView::Grid::mouseMove(const MouseEvent& e) { const int h = at(e.getPosition()); if (h != hover) { hover = h; setMouseCursor(h >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor); repaint(); } }
void BoardView::Grid::mouseDown(const MouseEvent& e) { held = -1; dragging = false; const int i = at(e.getPosition()); if (i < 0) return; if (e.mods.isPopupMenu() || onDots(e.getPosition(), i)) { v.menu(i); return; } held = i; }
void BoardView::Grid::mouseDrag(const MouseEvent& e)
{
    if (! isPositiveAndBelow(held, (int) v.boards.size()) || (! dragging && e.getDistanceFromDragStart() < 6)) return; auto* top = v.getParentComponent(); if (top == nullptr) return;
    if (! dragging) { dragging = true; auto& b = v.boards[(size_t) held]; v.ghost.board = b; v.ghost.setSize(jmin(560, b.size() * 60 + 16), 82); v.ghost.setVisible(true); v.ghost.toFront(false); repaint(); }
    v.ghost.setCentrePosition(e.getEventRelativeTo(top).getPosition()); v.chain.carry(e.getEventRelativeTo(&v.chain).position, true);
}
void BoardView::Grid::mouseUp(const MouseEvent&)
{
    const int i = std::exchange(held, -1); if (! std::exchange(dragging, false)) return; v.ghost.setVisible(false); const int k = v.chain.dropGap; const auto gap = k >= 0 ? v.chain.gaps[(size_t) k] : ChainView::Gap { -1, 0, {} }; v.chain.carry({}, false); if (gap.lane >= 0) v.insert(i, gap.lane, gap.index); repaint();
}
void BoardView::Grid::mouseDoubleClick(const MouseEvent& e) { const int i = at(e.getPosition()); if (i >= 0 && ! onDots(e.getPosition(), i)) v.insertAtAim(i); }

// ---- Einsetzen und Verwalten
void BoardView::insertAtAim(int i) { const auto g = chain.gaps[(size_t) chain.aimGap()]; insert(i, g.lane, g.index); }
bool BoardView::insert(int i, int lane, int index)
{
    if (! isPositiveAndBelow(i, (int) boards.size())) return false; const auto& b = boards[(size_t) i]; int lost = 0, room = 0; for (auto& s : p.chain().slot) room += s.type < 0; const auto made = p.insertBoard(b, lane, index, &lost);
    if (made.empty()) { say(T("Kein Platz: Es sind nicht genug der 16 Plätze frei.") + " (" + String(b.size()) + " / " + String(room) + ")", true); return false; }
    chain.rebuild(); chain.setMarks(made); chain.aimLane = lane; chain.aimIndex = index + (int) made.size(); say(lost ? T("Eingesetzt, aber nicht alle bewegten Regler: Mehr als acht gehen nicht.") : T("Eingesetzt: ") + b.name, lost > 0); return true;
}
String BoardView::suggestion(const Board& b) const { auto n = pieces(b); n.removeDuplicates(false); if (n.size() > 3) n.removeRange(3, n.size()); return Board::legal(n.joinIntoString(" + ")); }
void BoardView::ask(const String& title, const String& was, const String& button, std::function<void(String)> then)
{
    dialog = std::make_unique<AlertWindow>(title, "", MessageBoxIconType::NoIcon); dialog->setLookAndFeel(&getLookAndFeel()); dialog->addTextEditor("n", was); dialog->addButton(button, 1, KeyPress(KeyPress::returnKey)); dialog->addButton(T("Abbrechen"), 0, KeyPress(KeyPress::escapeKey)); Component::SafePointer<BoardView> q(this);
    dialog->enterModalState(true, ModalCallbackFunction::create([q, then](int ok) { if (! q) return; const auto n = q->dialog->getTextEditorContents("n").trim(); q->dialog.reset(); if (ok) then(n); }));
}
void BoardView::keep()
{
    const auto b = p.boardOf(chain.marks); if (b.size() == 0) return; Component::SafePointer<BoardView> q(this); ask(T("Pedalboard sichern"), suggestion(b), T("Sichern"), [q](String n)
    {
        if (! q || Board::legal(n).isEmpty()) return; if (! Board::fileOf(Board::legal(n)).existsAsFile()) { q->store(n); return; }
        AlertWindow::showAsync(MessageBoxOptions().withTitle(T("Schon vorhanden")).withMessage(T("Dieses Pedalboard gibt es schon. Ersetzen?")).withButton(T("Ersetzen")).withButton(T("Abbrechen")), [q, n](int r) { if (q && r == 1) q->store(n); });
    });
}
void BoardView::store(const String& n)
{
    auto b = p.boardOf(chain.marks); const auto to = b.save(n); if (to.isEmpty()) { say(T("Das Pedalboard ließ sich nicht sichern."), true); return; } chain.setMarks({}); refresh(); say(T("Gesichert: ") + to);
    for (int i = 0; i < (int) boards.size(); ++i) if (boards[(size_t) i].name == to) view.setViewPosition(0, grid.cell(i).getY());
}
void BoardView::menu(int i)
{
    const auto n = boards[(size_t) i].name; PopupMenu m; m.addSectionHeader(n); m.addItem(1, T("Beim leuchtenden Plus einsetzen")); m.addItem(2, T("Durch die Auswahl ersetzen"), ! chain.marks.empty() && ! mixedUp); m.addItem(3, T("Umbenennen …")); m.addItem(4, T("Im Finder zeigen")); m.addSeparator(); m.addItem(5, T("In den Papierkorb")); Component::SafePointer<BoardView> q(this);
    m.showMenuAsync(PopupMenu::Options(), [q, n](int r)
    {
        if (! q || r == 0) return; int k = -1; for (int j = 0; j < (int) q->boards.size(); ++j) if (q->boards[(size_t) j].name == n) k = j; if (k < 0) return;
        if (r == 1) q->insertAtAim(k); else if (r == 2) q->store(n); else if (r == 4) Board::fileOf(n).revealToUser(); else if (r == 5) { const bool ok = Board::trash(n); q->refresh(); if (ok) q->say(T("Im Papierkorb: ") + n); }
        else if (r == 3) q->ask(T("Umbenennen"), n, T("Umbenennen"), [q, n](String to) { if (! q || Board::legal(to).isEmpty()) return; const bool ok = Board::rename(n, to); q->refresh(); q->say(ok ? String() : T("Den Namen gibt es schon."), ! ok); });
    });
}
} // namespace ui
