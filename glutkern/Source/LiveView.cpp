#include "LiveView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static const Colour black { 0xff0b0e0d }, good { 0xff6fe08f }, alarm { 0xffff4a35 };
static void say(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static float widthOf(const String& s, float h, int w) { return GlyphArrangement::getStringWidth(text(h, w), s); }
static String noteName(int n) { static const char* N[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "H" }; return T(N[((n % 12) + 12) % 12]); }

// Notizen zum Song: so gross, wie sie in die Flaeche passen; was dann noch zu lang ist, faellt unten weg
static void drawNotes(Graphics& g, const String& s, Rectangle<float> r, float u)
{
    TextLayout t; for (float h = 38 * u;; h -= 2 * u) { AttributedString a; a.append(s, text(h, 1), glow); a.setJustification(Justification::centredTop); a.setWordWrap(AttributedString::byWord); t.createLayout(a, r.getWidth()); if (t.getHeight() <= r.getHeight() || h <= 22 * u) break; }
    Graphics::ScopedSaveState keep(g); g.reduceClipRegion(r.getSmallestIntegerContainer()); t.draw(g, r);
}

LiveView::LiveView(GlutkernProcessor& pr) : p(pr)
{
    setOpaque(true); setWantsKeyboardFocus(true); for (auto* b : { &leave, &size }) { addAndMakeVisible(b); b->quiet = true; } leave.onClick = [this] { p.showLive = false; }; size.onClick = [this] { if (screen) screen(); };
    saver = Desktop::getInstance().isScreenSaverEnabled(); Desktop::getInstance().setScreenSaverEnabled(false); tick();      // der Bildschirm bleibt waehrend des Auftritts an
}
LiveView::~LiveView() { Desktop::getInstance().setScreenSaverEnabled(saver); }
void LiveView::look(bool fullScreen) { size.setButtonText(fullScreen ? "Im Fenster" : "Vollbild"); }
void LiveView::go(int d) { if (! step || ! step(d)) p.stepPreset(d); }
bool LiveView::loopOn() const { return p.engine.looper.state != Looper::Empty || p.engine.looper.armed; }
LiveSong LiveView::bankSong() const
{
    LiveSong s; const auto fs = p.bankFiles(p.bank); s.count = fs.size(); s.at = fs.indexOf(p.presetFile); if (s.at >= 0 && s.count > 1) s.next = fs[(s.at + 1) % s.count].getFileNameWithoutExtension(); return s;
}

// ---- Aufteilung: alles in Anteilen der Hoehe, damit es auf jedem Bildschirm gleich gut lesbar ist
void LiveView::resized()
{
    const float W = float(getWidth()), H = float(getHeight()); u = jmin(W / 1320, H / 840); auto r = getLocalBounds().toFloat().reduced(34 * u, 22 * u); top = r.removeFromTop(44 * u); auto b = top; const float bh = jmax(26.0f, 34 * u); leave.setBounds(b.removeFromRight(bh).withSizeKeepingCentre(bh, bh).toNearestInt()); b.removeFromRight(8 * u); { const float k = jmax(1.0f, 1.5f * u), w = 96 * k; size.setTransform(AffineTransform::scale(k)); size.setBounds((b.removeFromRight(w).withSizeKeepingCentre(w, bh) / k).toNearestInt()); }   // Schrift der Taste waechst mit
     top.setRight(b.getRight() - 16 * u); r.removeFromTop(10 * u);
    scene = pads = loop = back = forth = {}; if (tuning) { name = r.removeFromTop(H * 0.13f); r.removeFromTop(14 * u); tune = r; return; }
    const float gap = 16 * u; tune = r.removeFromBottom(H * 0.145f); r.removeFromBottom(gap); if (looping) { loop = r.removeFromBottom(H * 0.075f); r.removeFromBottom(gap); } pads = r.removeFromBottom(H * 0.115f); r.removeFromBottom(gap); scene = r.removeFromBottom(H * (looping ? 0.17f : 0.19f)); r.removeFromBottom(gap); back = r.removeFromLeft(74 * u); forth = r.removeFromRight(74 * u); name = r.reduced(14 * u, 0);
}
Rectangle<float> LiveView::pad(int i) const { const float gap = 10 * u, w = (pads.getWidth() - gap * float(GlutkernProcessor::NumScenes - 1)) / float(GlutkernProcessor::NumScenes); return { pads.getX() + (w + gap) * float(i), pads.getY(), w, pads.getHeight() }; }
int LiveView::padAt(Point<float> q) const { if (! tuning) for (int i = 0; i < GlutkernProcessor::NumScenes; ++i) if (pad(i).contains(q)) return i; return -1; }

LiveView::Fit LiveView::fit(const String& s, float w, float h, int maxLines)
{
    const auto one = [](const String& t) { return jmax(0.01f, widthOf(t, 100, 2) / 100); }; w *= 0.985f; Fit best { jmin(h * 0.94f, w / one(s)), { s } }; if (maxLines < 2) return best;
    // Umbruch: am liebsten nach dem Gedankenstrich (Titel – Band), sonst dort, wo beide Zeilen etwa gleich lang sind
    Fit two; float top = 0; for (int i = s.indexOfChar(' '); i > 0; i = s.indexOfChar(i + 1, ' ')) { const auto a = s.substring(0, i).trim(), b = s.substring(i + 1).trim(); if (a.isEmpty() || b.isEmpty()) continue; const float wide = jmax(one(a), one(b)), x = jmin(h * 0.49f, w / wide), rank = x * (a.endsWith(U8("–")) || a.endsWith(" -") ? 1.2f : 1.0f) * (1 - 0.1f * wide / one(s)); if (rank > top && ! b.startsWith(U8("–")) && ! b.startsWith("- ")) { top = rank; two = { x, { a, b } }; } } return two.h > best.h * 1.12f ? two : best;
}
void LiveView::lines(Graphics& g, const Fit& f, Rectangle<float> r, Colour c, Justification j) const
{
    const float lh = f.h * 1.02f; auto b = r.withSizeKeepingCentre(r.getWidth(), lh * float(f.lines.size())); for (auto& s : f.lines) { g.setColour(c); g.setFont(text(f.h, 2)); g.drawText(s, b.removeFromTop(lh), j, false); }
}

void LiveView::paint(Graphics& g)
{
    g.fillAll(black); const bool mute = p.engine.muted; if (mute) { g.setColour(alarm); g.drawRect(getLocalBounds().toFloat(), 12 * u); }
    // Kopf: Bank und Platz, dazu Tempo und alles, was vom Ueblichen abweicht
    const float th = 30 * u; auto t = top; const auto chip = [&](const String& s, Colour c) { const float w = widthOf(s, th, 1) + 6 * u; if (w > t.getWidth()) return; say(g, s, t.removeFromRight(w), th, 1, c, Justification::centredRight); t.removeFromRight(26 * u); };
    if (p.studio.rec.recording()) chip("REC", alarm); if (p.boostOn()) chip("SOLO", glow); const double bpm = p.tempo(); chip(String(bpm, std::abs(bpm - std::round(bpm)) > 0.04 ? 1 : 0) + " BPM", soft); if (const int st = p.transpose(); st != 0) chip((st > 0 ? "+" : U8("−")) + String(std::abs(st)) + " " + T("HT"), glow); if (const auto t = p.tune(); t.mode > 0 && ! p.tuneResting()) chip(T(Tune::name(t.mode)), glow);
    String where = now.title.isNotEmpty() ? (p.presetName.isEmpty() ? T("Neuer Sound") : p.presetName) + (now.part.isNotEmpty() ? "   " + now.part : String()) : p.presetFile == File() ? T("Nicht gesichert") : p.bank.isEmpty() ? T("Eigene") : p.bank; if (now.at >= 0 && now.count > 1) where = String(now.at + 1) + " / " + String(now.count) + "   " + where; if (p.dirty && p.presetFile != File()) where += T(", geändert"); say(g, where, t, th, 1, soft);

    const auto title = now.title.isNotEmpty() ? now.title : p.presetName.isEmpty() ? T("Neuer Sound") : p.presetName; auto big = name; if (! tuning && now.notes.isNotEmpty()) { auto low = big.removeFromBottom(big.getHeight() * 0.46f); drawNotes(g, now.notes, low.withTrimmedTop(8 * u), u); } lines(g, fit(title, big.getWidth(), big.getHeight(), tuning ? 1 : 2), big, tuning ? soft : paper, Justification::centred); if (tuning) { tunerBig(g); return; }
    for (int i = 0; i < 2; ++i) { const auto c = (i ? forth : back).getCentre(); const float k = 20 * u, d = i ? 1.0f : -1.0f; Path q; q.startNewSubPath(c.x - d * k * 0.55f, c.y - k * 1.3f); q.lineTo(c.x + d * k * 0.75f, c.y); q.lineTo(c.x - d * k * 0.55f, c.y + k * 1.3f); g.setColour(soft.withAlpha(0.75f)); g.strokePath(q, PathStrokeType(6 * u, PathStrokeType::mitered, PathStrokeType::rounded)); }

    // Szene: Nummer und Name, rechts was als Naechstes kommt
    {
        const int a = p.scene(); auto r = scene; auto right = r.removeFromRight(r.getWidth() * 0.40f); const auto tile = r.removeFromLeft(r.getHeight()); g.setColour(ember); g.fillRoundedRectangle(tile, 10 * u); say(g, String(a + 1), tile, tile.getHeight() * 0.86f, 2, black, Justification::centred); r.removeFromLeft(24 * u); r.removeFromRight(24 * u);
        const auto n = p.sceneName(a); lines(g, fit(n == String(a + 1) ? T("Szene") : n, r.getWidth(), r.getHeight() * 0.78f), r, glow, Justification::centredLeft);
        if (mute) { g.setColour(alarm); g.fillRoundedRectangle(right, 10 * u); lines(g, fit(T("Stumm"), right.getWidth() * 0.86f, right.getHeight() * 0.72f, 1), right, black, Justification::centred); }
        else if (now.next.isNotEmpty()) { g.setColour(soft.withAlpha(0.35f)); g.fillRect(right.removeFromLeft(3 * u)); right.removeFromLeft(24 * u); say(g, T("Als Nächstes"), right.removeFromTop(right.getHeight() * 0.27f), 30 * u, 1, soft); lines(g, fit(now.next, right.getWidth(), right.getHeight() * 0.96f), right, paper, Justification::centredLeft); }
    }
    for (int i = 0; i < GlutkernProcessor::NumScenes; ++i)
    {
        const auto r = pad(i); const bool a = i == p.scene(), used = p.sceneUsed(i) || a; g.setColour(a ? ember : used ? Colour(0xff3a4541) : Colour(0xff181d1b)); g.fillRoundedRectangle(r, 8 * u); const auto c = a ? black : used ? paper : soft.withAlpha(0.38f); const auto n = p.sceneName(i);
        if (n == String(i + 1)) say(g, n, r, r.getHeight() * 0.68f, 2, c, Justification::centred); else { auto q = r.reduced(8 * u, 4 * u); say(g, String(i + 1), q.removeFromTop(q.getHeight() * 0.58f), r.getHeight() * 0.54f, 2, c, Justification::centred); g.setColour(c); g.setFont(text(r.getHeight() * 0.29f, 1)); g.drawFittedText(n, q.toNearestInt(), Justification::centred, 1, 0.7f); }
        if (i == p.morphingTo()) { const auto b = r.withTop(r.getBottom() - 10 * u); g.setColour(black); g.fillRect(b); g.setColour(glow); g.fillRect(b.withWidth(b.getWidth() * p.morphPos())); }
    }
    if (looping) looperRow(g); tunerSmall(g);
}
void LiveView::looperRow(Graphics& g) const
{
    const auto& L = p.engine.looper; const int s = L.state, len = L.lenA; const double sr = jmax(1.0, L.sr); const bool hot = s == Looper::Recording || s == Looper::Overdub; const auto c = hot ? alarm : s == Looper::Stopped || s == Looper::Empty ? soft : glow; g.setColour(Colour(0xff181d1b)); g.fillRoundedRectangle(loop, 6 * u); if (loopX > 0) { g.setColour(c.withAlpha(hot ? 0.55f : 0.32f)); g.fillRoundedRectangle(loop.withWidth(jmax(6.0f, float(loopX))), 6 * u); }
    const auto what = s == Looper::Empty ? T("Wartet auf den ersten Ton") : s == Looper::Recording ? T("Aufnahme") : s == Looper::Overdub ? String("Overdub") : s == Looper::Stopped ? T("Gestoppt") : T("Spielt"); auto r = loop.reduced(18 * u, 0); const float h = loop.getHeight() * 0.62f; if (s != Looper::Empty) say(g, String(len / sr, 1) + " s", r.removeFromRight(150 * u), h, 1, paper, Justification::centredRight); say(g, "Looper: " + what, r, h, 1, paper);
}
void LiveView::scale(Graphics& g, Rectangle<float> r, bool has, bool ok) const
{
    const auto X = [&](float c) { return r.getCentreX() + c / 50 * r.getWidth() * 0.5f; }; const auto bed = r.withTrimmedBottom(r.getHeight() * 0.1f); g.setColour(Colour(0xff181d1b)); g.fillRoundedRectangle(bed, 6 * u); const auto zone = Rectangle<float>::leftTopRightBottom(X(-3), bed.getY(), X(3), bed.getBottom()); g.setColour(good.withAlpha(ok ? 1.0f : 0.26f)); g.fillRect(zone);
    for (int i = -50; i <= 50; i += 10) if (i != 0) { const bool strong = i % 50 == 0; const float h = bed.getHeight() * (strong ? 0.5f : 0.28f); g.setColour(soft.withAlpha(0.55f)); g.fillRect(jlimit(r.getX(), r.getRight() - 3 * u, X(float(i)) - 1.5f * u), bed.getBottom() - h, 3 * u, h); }
    if (has && ! ok) { const float w = jmax(5.0f, r.getHeight() * 0.10f), x = jlimit(r.getX() + w / 2, r.getRight() - w / 2, X(needle)), a = jmin(x, r.getCentreX()), b = jmax(x, r.getCentreX()); g.setColour(ember.withAlpha(0.30f)); g.fillRect(a, bed.getY(), b - a, bed.getHeight()); g.setColour(ember); g.fillRoundedRectangle(x - w / 2, r.getY() - r.getHeight() * 0.05f, w, r.getHeight() * 1.05f, w * 0.3f); }
}
void LiveView::tunerSmall(Graphics& g) const
{
    const bool has = note.note >= 0, ok = has && std::abs(needle) < 3; auto r = tune; const auto left = r.removeFromLeft(tune.getWidth() * 0.16f), right = r.removeFromRight(tune.getWidth() * 0.16f); lines(g, fit(has ? noteName(note.note) : U8("–"), left.getWidth(), left.getHeight(), 1), left, ok ? good : has ? paper : soft.withAlpha(0.5f), Justification::centredLeft); scale(g, r.reduced(0, r.getHeight() * 0.16f), has, ok);
    if (has) say(g, (needle >= 0 ? "+" : U8("−")) + String(std::abs(roundToInt(needle))), right, tune.getHeight() * 0.62f, 2, ok ? good : paper, Justification::centredRight); else say(g, "Tuner", right, 34 * u, 1, soft.withAlpha(0.7f), Justification::centredRight);
}
// Alle Saiten nebeneinander, tiefste links. Der Balken waechst von der Mitte nach oben (zu hoch) oder unten (zu tief).
void LiveView::tunerStrings(Graphics& g) const
{
    const auto& s = p.strings; const int n = (int) s.shown.size(); if (n == 0) return; const float w = tune.getWidth() / float(n);
    for (int i = 0; i < n; ++i)
    {
        const auto& q = s.shown[(size_t) i]; const bool ok = q.heard && std::abs(q.cents) < StringTuner::Fine; auto c = tune.withX(tune.getX() + w * float(i)).withWidth(w).reduced(10 * u, 0); const auto tone = ok ? good : q.heard ? paper : soft.withAlpha(0.45f); const auto foot = c.removeFromBottom(c.getHeight() * 0.13f), top = c.removeFromBottom(c.getHeight() * 0.30f); const auto bed = c.withTrimmedBottom(8 * u);
        g.setColour(Colour(0xff181d1b)); g.fillRoundedRectangle(bed, 8 * u); const auto Y = [&](float k) { return bed.getCentreY() - k / 50 * bed.getHeight() * 0.5f; }; g.setColour(good.withAlpha(ok ? 1.0f : 0.26f)); g.fillRect(bed.getX(), Y(3), bed.getWidth(), Y(-3) - Y(3));
        if (q.heard && ! ok) { const float h = jmax(6.0f, 12 * u), y = jlimit(bed.getY() + h / 2, bed.getBottom() - h / 2, Y(q.cents)), a = jmin(y, bed.getCentreY()), b = jmax(y, bed.getCentreY()); g.setColour(ember.withAlpha(0.30f)); g.fillRect(bed.getX(), a, bed.getWidth(), b - a); g.setColour(ember); g.fillRoundedRectangle(bed.getX(), y - h / 2, bed.getWidth(), h, h * 0.3f); }
        lines(g, fit(noteName(s.tuning[(size_t) i]), top.getWidth(), top.getHeight(), 1), top, tone, Justification::centred); const int k = roundToInt(q.cents); say(g, ! q.heard ? U8("–") : (k > 0 ? "+" : k < 0 ? U8("−") : String()) + String(std::abs(k)) + (n > 6 ? "" : " ct"), foot, foot.getHeight() * 0.72f, 1, tone, Justification::centred);
    }
}
void LiveView::tunerBig(Graphics& g) const
{
    if (p.strings.strummed) { tunerStrings(g); return; }
    const bool has = note.note >= 0, ok = has && std::abs(needle) < 3; auto r = tune; auto foot = r.removeFromBottom(r.getHeight() * 0.11f); r.removeFromBottom(10 * u); const auto band = r.removeFromBottom(r.getHeight() * 0.27f); r.removeFromBottom(14 * u); const float side = r.getWidth() * 0.27f; const auto l = r.removeFromLeft(side), q = r.removeFromRight(side);
    scale(g, band, has, ok); const auto info = [&](const String& a, const String& b) { say(g, a, foot, foot.getHeight() * 0.72f, 1, soft); say(g, b, foot, foot.getHeight() * 0.72f, 1, soft, Justification::centredRight); }; const auto quiet = p.globalNow(GTunerMute) > 0.5f || p.engine.muted ? T("Stumm") : String();
    if (! has) { lines(g, fit(T("Eine Saite anschlagen oder alle durchschlagen"), tune.getWidth() * 0.8f, r.getHeight() * 0.7f), tune.withHeight(r.getHeight()), soft, Justification::centred); info(quiet, {}); return; }
    lines(g, fit(noteName(note.note), r.getWidth(), r.getHeight() * 1.12f, 1), r, ok ? good : paper, Justification::centred);
    // Pfeile zeigen, wohin die Saite gedreht werden muss: links zu tief, rechts zu hoch
    for (int i = 0; i < 2; ++i) { const auto a = i ? q : l; const bool on = ! ok && (i ? needle > 0 : needle < 0); const float k = jmin(a.getWidth(), a.getHeight()) * 0.26f, d = i ? -1.0f : 1.0f; const auto c = a.getCentre().translated(0, -a.getHeight() * 0.10f); Path t; t.addTriangle(c.x - d * k, c.y - k, c.x - d * k, c.y + k, c.x + d * k * 0.9f, c.y); g.setColour(on ? ember : ok ? good : Colour(0xff181d1b)); g.fillPath(t); if (on) lines(g, fit(i ? T("zu hoch") : T("zu tief"), a.getWidth() * 0.9f, a.getHeight() * 0.22f, 1), a.withTop(a.getBottom() - a.getHeight() * 0.26f), ember, Justification::centred); }
    info(quiet, String(note.hz, 1) + " Hz   " + (needle >= 0 ? "+" : U8("−")) + String(std::abs(needle), 1) + " ct");
}

void LiveView::tick()
{
    ++count; if (const bool t = p.engine.tuning, l = loopOn(); t != tuning || l != looping) { if (t != tuning) { note = {}; lastNote = -1; same = gone = 0; } tuning = t; looping = l; resized(); repaint(); }
    // Name und Nachfolger nur neu lesen, wenn sich etwas getan hat, sonst alle zwei Sekunden
    const auto sk = p.presetFile.getFullPathName() + p.presetName + p.bank; if (LiveSong s; song && song(s)) { now = s; songKey.clear(); } else if (sk != songKey || count % 60 == 0) { songKey = sk; now = bankSong(); }
    String k = sk; k << "|" << now.title << "|" << now.part << "|" << now.next << "|" << now.notes << "|" << now.at << "/" << now.count << "|" << p.scene() << "|" << int(p.dirty) << int(p.engine.muted) << int(p.studio.rec.recording()) << int(p.boostOn()) << int(p.globalNow(GTunerMute) > 0.5f) << "|" << p.transpose() << "/" << (p.tuneResting() ? 0 : p.tune().mode) << "|" << String(p.tempo(), 1) << "|" << lang::current.load() << "|" << p.morphingTo() << ":" << int(p.morphPos() * 100) << "|" << p.engine.looper.state.load(); for (int i = 0; i < GlutkernProcessor::NumScenes; ++i) k << "|" << int(p.sceneUsed(i)) << p.sceneName(i); if (k != key) { key = k; repaint(); }
    if (looping) { const auto& L = p.engine.looper; const int s = L.state, len = L.lenA; const float f = s == Looper::Recording ? float(len / jmax(1.0, L.sr) / 90) : len > 0 ? float(L.posA) / float(len) : 0; if (const int x = roundToInt(loop.getWidth() * jlimit(0.0f, 1.0f, f)); x != loopX) { loopX = x; repaint(loop.getSmallestIntegerContainer()); } }
    if (tuning && p.strings.changes != stringsAt) { stringsAt = p.strings.changes; repaint(tune.getSmallestIntegerContainer().expanded(4)); }
    if (count % 2) return;
    // Klein laeuft der Tuner immer mit. Damit er beim Spielen nicht flackert, zeigt er nur Toene, die eine Weile stehen.
    const auto n = p.engine.tuner.analyse(); if (n.note >= 0) { gone = 0; same = n.note == lastNote ? same + 1 : 0; lastNote = n.note; if (tuning || same >= 3) { needle = n.note == note.note ? needle + (n.cents - needle) * 0.35f : n.cents; note = n; repaint(tune.getSmallestIntegerContainer().expanded(4)); } } else if (++gone > 20 && note.note >= 0) { note = {}; lastNote = -1; same = 0; repaint(tune.getSmallestIntegerContainer().expanded(4)); }
}

// ---- Bedienung. Pfeiltasten und Bild auf/ab schicken auch Notenblatt-Pedale.
bool LiveView::keyPressed(const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { p.showLive = false; return true; } if (k == KeyPress::leftKey || k == KeyPress::upKey || k == KeyPress::pageUpKey) { go(-1); return true; } if (k == KeyPress::rightKey || k == KeyPress::downKey || k == KeyPress::pageDownKey) { go(1); return true; } if (k.getModifiers().isAnyModifierKeyDown()) return false;
    const auto c = CharacterFunctions::toLowerCase(k.getTextCharacter()); if (c >= '1' && c < '1' + GlutkernProcessor::NumScenes) { p.setScene(int(c - '1')); return true; } if (c == ' ' && p.songs.name().isNotEmpty()) { p.perform(action::SongPlay); return true; } if (c == 't') { p.perform(action::Tuner); return true; } if (c == 'm') { p.perform(action::Mute); return true; } if (c == 'f') { if (screen) screen(); return true; } return false;
}
void LiveView::mouseUp(const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return; grabKeyboardFocus(); if (const int i = padAt(e.position); i >= 0) p.setScene(i); else if (back.contains(e.position)) go(-1); else if (forth.contains(e.position)) go(1); else if (tune.contains(e.position)) p.perform(action::Tuner); tick();
}
void LiveView::mouseMove(const MouseEvent& e) { setMouseCursor(padAt(e.position) >= 0 || back.contains(e.position) || forth.contains(e.position) || tune.contains(e.position) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }

LiveWindow::LiveWindow(LiveView& v, Rectangle<int> near) : view(v)
{
    setOpaque(true); setTitle("Glutkern Live"); setWantsKeyboardFocus(true); addAndMakeVisible(view); const auto& ds = Desktop::getInstance().getDisplays(); if (const auto* d = ds.getDisplayForRect(near)) setBounds(d->totalArea); else setBounds(near);
    addToDesktop(ComponentPeer::windowAppearsOnTaskbar); setVisible(true); Desktop::getInstance().setKioskModeComponent(this, false); toFront(true); view.grabKeyboardFocus();
}
LiveWindow::~LiveWindow() { if (Desktop::getInstance().getKioskModeComponent() == this) Desktop::getInstance().setKioskModeComponent(nullptr); removeChildComponent(&view); removeFromDesktop(); }
} // namespace ui
