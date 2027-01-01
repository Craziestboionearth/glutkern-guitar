#include "UebungView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static String mmss(double s) { const int t = jmax(0, int(s)); return String(t / 60) + ":" + String(t % 60).paddedLeft('0', 2); }
static constexpr int Left = 400, Gap = 32, Pad = 16;

PracticeView::PracticeView(GlutkernProcessor& pr) : p(pr), u(pr.practice), bpm(pr, GTempo, [&pr](double v) { pr.setTempo(v); }), timing(pr)
{
    for (auto* c : std::initializer_list<Component*> { &start, &train, &load, &last, &play, &again, &setA, &setB, &loop, &beat, &fillIn, &bars, &bpm, &neck, &timing, &cue }) addAndMakeVisible(c); neck.setTooltip(T("Tonleitern und Akkorde in deiner Stimmung"));
    start.lamp = train.lamp = play.lamp = loop.lamp = beat.lamp = neck.lamp = true; drumTab = settings::get("ueben") == "drums"; bars.onClick = bars.menu = [this] { loopMenu(); }; bars.setTooltip(T("So viele Takte hat der Loop. Klicken, falls die Drums das falsch erkennen.")); fillIn.setTooltip(T("Spielt am Ende des Takts einen Fill")); const std::pair<Btn*, int> m[] { { &start, action::MetroToggle }, { &beat, action::DrumToggle }, { &fillIn, action::DrumFill }, { &play, action::TrackToggle }, { &again, action::TrackRestart }, { &neck, action::NeckToggle } }; for (auto [b, a] : m) { b->onClick = [this, a = a] { p.perform(a); tick(); }; b->menu = [this, b = b, a = a] { midiMenu(p, *b, a); }; }
    cue.onClick = cue.menu = [this] { cueMenu(u.position(), -1, &cue); }; cue.setTooltip(T("Szene oder Solo-Boost an dieser Stelle von selbst wechseln lassen")); train.onClick = [this] { u.set(Practice::MTrain, u.value(Practice::MTrain) > 0.5f ? 0.0f : 1.0f); tick(); }; loop.onClick = [this] { u.set(Practice::TLoop, u.value(Practice::TLoop) > 0.5f ? 0.0f : 1.0f); tick(); }; loop.menu = [this] { PopupMenu x; x.addItem(1, T("Ganzen Track wiederholen"), ! u.wholeTrack()); Component::SafePointer<PracticeView> s(this); x.showMenuAsync(PopupMenu::Options().withTargetComponent(loop), [s](int r) { if (s && r == 1) s->wholeLoop(); }); };
    load.onClick = [this] { choose(); }; last.onClick = last.menu = [this] { recentMenu(); }; setA.onClick = [this] { mark(false); }; setB.onClick = [this] { mark(true); }; setA.setTooltip(T("Schleife beginnt an dieser Stelle")); setB.setTooltip(T("Schleife endet an dieser Stelle"));
    const char* names[Practice::NumParams] { "Pegel", "Taktart", "Unterteilung", "Klickton", "", "Schritt", "Je Stufe", "Bis", "Einzähler", "Groove", "Drum-Set", "Becken", "Pegel", "Fills", "Einsatz", "Pegel", "Geschwindigkeit", "Tonhöhe", "" };
    for (int i = 0; i < Practice::NumParams; ++i) { auto* d = dials.add(new Dial(p)); if (*names[i] == 0) continue; d->bar = true; d->set(u.param(i), T(names[i]), nullptr, 0, glow); addAndMakeVisible(d); } setTab(drumTab);
}
void PracticeView::resized()
{
    auto r = getLocalBounds().reduced(Pad, 12); auto l = r.removeFromLeft(Left); r.removeFromLeft(Gap); const int H = 44; const auto row = [](Rectangle<int> a, std::initializer_list<std::pair<Component*, int>> c, int gap) { for (auto [q, w] : c) { q->setBounds(a.removeFromLeft(w)); a.removeFromLeft(gap); } };
    auto top = l.removeFromTop(30); start.setBounds(top.removeFromRight(86)); beat.setBounds(start.getBounds()); top.removeFromRight(8); bpm.setBounds(top.removeFromRight(124)); { int x = top.getX(); for (int i = 0; i < 2; ++i) { const int w = jmin(top.getRight() - x, int(std::ceil(GlyphArrangement::getStringWidth(text(19, 2), T(i ? "Drums" : "Metronom")))) + 4); tabs[i] = { x, top.getY(), w, 30 }; x += w + 12; } } grid = l.withTrimmedTop(10).withTrimmedBottom(2 * H + 14 + 28); const int space = jlimit(2, 44, (l.getHeight() - 48 - 30 - 2 * H) / 3); l.removeFromTop(space); lamps = l.removeFromTop(48); strip = l.withTrimmedTop(6).withHeight(24); l.removeFromTop(30 + space); placeStrip();
    { auto q = getLocalBounds().reduced(Pad, 12).removeFromLeft(Left); auto low = q.removeFromBottom(H); q.removeFromBottom(4); row(q.removeFromBottom(H), { { dials[Practice::DGroove], 134 }, { dials[Practice::DKit], 76 }, { dials[Practice::DCymbal], 88 }, { dials[Practice::DLevel], 72 } }, 10); row(low, { { dials[Practice::DStart], 110 }, { dials[Practice::DFill], 98 } }, 10); low.removeFromLeft(228); fillIn.setBounds(low.removeFromLeft(54).withSizeKeepingCentre(54, 28).translated(0, 5)); low.removeFromLeft(8); bars.setBounds(low.withSizeKeepingCentre(low.getWidth(), 28).translated(0, 5)); }
    row(l.removeFromTop(H), { { dials[Practice::MMeter], 74 }, { dials[Practice::MDivide], 112 }, { dials[Practice::MSound], 88 }, { dials[Practice::MLevel], 96 } }, 10); auto t = l.removeFromBottom(H); train.setBounds(t.removeFromLeft(122).withSizeKeepingCentre(122, 28)); t.removeFromLeft(10); row(t, { { dials[Practice::MStep], 76 }, { dials[Practice::MBars], 92 }, { dials[Practice::MTarget], 80 } }, 10);
    top = r.removeFromTop(30); neck.setBounds(top.removeFromRight(110).reduced(0, 1)); top.removeFromRight(14); last.setBounds(top.removeFromRight(96).reduced(0, 1)); top.removeFromRight(6); load.setBounds(top.removeFromRight(110).reduced(0, 1)); top.removeFromRight(6); cue.setBounds(top.removeFromRight(96).reduced(0, 1)); top.removeFromRight(14); clock = top.removeFromRight(110); auto low = r.removeFromBottom(H); r.removeFromTop(10); r.removeFromBottom(14); wave = r;
    row(low.removeFromLeft(398).withSizeKeepingCentre(398, 28), { { &play, 112 }, { &again, 92 }, { &setA, 34 }, { &setB, 34 }, { &loop, 96 } }, 6); const int w = (low.getWidth() - 14 - 36) / 4; low.removeFromLeft(14); row(low, { { dials[Practice::CountIn], w - 24 }, { dials[Practice::TSpeed], w + 24 }, { dials[Practice::TShift], w }, { dials[Practice::TLevel], w } }, 12);
}
void PracticeView::placeStrip() { timing.setBounds(drumTab ? Rectangle<int>(grid.getX(), grid.getBottom() + 6, grid.getWidth(), 24) : strip); }
Rectangle<float> PracticeView::beatCell(int i) const { const auto a = lamps.toFloat().reduced(6, 0); const float w = a.getWidth() / float(jmax(1, u.beats())); return { a.getX() + w * float(i), a.getY(), w, a.getHeight() }; }
float PracticeView::xOf(double s) const { const auto a = wave.toFloat().reduced(6, 0); return a.getX() + a.getWidth() * float(s / jmax(0.001, u.length())); }
double PracticeView::timeAt(float x) const { const auto a = wave.toFloat().reduced(6, 0); return jlimit(0.0, 1.0, double((x - a.getX()) / a.getWidth())) * u.length(); }
int PracticeView::handleAt(Point<float> q) const { if (u.length() <= 0 || u.value(Practice::TLoop) < 0.5f || ! wave.toFloat().contains(q)) return 0; const float a = std::abs(q.x - xOf(u.loopA())), b = std::abs(q.x - xOf(u.loopB())); return jmin(a, b) > 7 ? 0 : a < b ? 1 : 2; }
String PracticeView::clockText() const { return u.length() > 0 ? mmss(u.position()) + " / " + mmss(u.length()) : String(); }

void PracticeView::paint(Graphics& g)
{
    const float x = float(Pad + Left + Gap / 2), h = float(getHeight()); g.setColour(Colours::black.withAlpha(0.38f)); g.fillRect(x, 12.0f, 1.0f, h - 24); g.setColour(Colours::white.withAlpha(0.12f)); g.fillRect(x + 1, 12.0f, 1.0f, h - 24);
    for (int i = 0; i < 2; ++i) { const bool here = drumTab == (i == 1), runs = i ? u.drumsOn() : u.metronomeOn(); const auto t = tabs[i].toFloat(); put(g, T(i ? "Drums" : "Metronom"), t, 19, 2, here ? paper : runs ? glow : soft.withAlpha(0.6f)); if (here) { g.setColour(ember); g.fillRect(t.getX(), t.getBottom() - 2, t.getWidth() - 4, 2.0f); } }
    if (drumTab) paintGrid(g); else recess(g, lamps.toFloat(), 3); if (! drumTab && now.isNotEmpty()) put(g, now, lamps.toFloat().reduced(8, 3).removeFromTop(14), 12.5f, 1, glow, Justification::centredRight);
    for (int i = 0; i < u.beats() && ! drumTab; ++i)
    {
        const auto c = beatCell(i).getCentre(); const int a = u.accent(i); const bool on = u.click.beat == i && flash > 0.02f; const float r = a == Metronome::Strong ? 9.0f : 6.0f;
        if (a == Metronome::Off) { g.setColour(soft.withAlpha(on ? 1.0f : 0.45f)); g.drawEllipse(Rectangle<float>(r * 2, r * 2).withCentre(c), 1.4f); } else lampDot(g, c, r, on);
    }
    const auto w = wave.toFloat(); const bool has = u.file() != File(); put(g, has ? u.file().getFileNameWithoutExtension() : T("Backing-Track"), { w.getX(), 12, float(clock.getX()) - w.getX() - 10, 30 }, 21, 2, paper); put(g, shownClock, clock.toFloat(), 14, 1, soft, Justification::centredRight); recess(g, w, 3);
    if (const auto* t = u.track())
    {
        const auto in = w.reduced(6, 8).withTrimmedBottom(16.0f * float(int(cueLane(false)) + int(cueLane(true)))); const bool lp = u.value(Practice::TLoop) > 0.5f; const float a = xOf(u.loopA()), b = xOf(u.loopB()), at = xOf(u.position()); if (lp) { g.setColour(glow.withAlpha(0.10f)); g.fillRect(a, w.getY() + 1, b - a, w.getHeight() - 2); }
        const int n = int(in.getWidth() / 3); for (int i = 0; i < n; ++i) { float q = 0; const int k0 = i * Track::Bars / n, k1 = jmax(k0 + 1, (i + 1) * Track::Bars / n); for (int k = k0; k < k1; ++k) q = jmax(q, t->peak[(size_t) k]); const float bx = in.getX() + 3 * float(i), bh = jmax(1.5f, in.getHeight() * q); const bool out = lp && (bx < a || bx > b); g.setColour(bx < at ? ember.withAlpha(out ? 0.35f : 0.9f) : soft.withAlpha(out ? 0.25f : 0.6f)); g.fillRect(bx, in.getCentreY() - bh / 2, 2.0f, bh); }
        paintCues(g); if (lp) for (int k = 0; k < 2; ++k) { const float hx = k ? b : a; g.setColour(glow); g.fillRect(hx - 0.75f, w.getY() + 1, 1.5f, w.getHeight() - 2); const auto flag = Rectangle<float>(k ? hx - 15 : hx, w.getY() + 1, 15, 15); g.fillRect(flag); put(g, k ? "B" : "A", flag, 11.5f, 2, night, Justification::centred); }
        g.setColour(paper); g.fillRect(at - 0.75f, w.getY() + 2, 1.5f, w.getHeight() - 4);
    }
    else put(g, u.state() == Practice::State::Loading ? T("Lädt …") : u.state() == Practice::State::Failed ? u.error() : T("Audiodatei hierher ziehen oder laden"), w.reduced(12, 0), 15, 0, u.state() == Practice::State::Failed ? warn : soft, Justification::centred);
    if (over) { g.setColour(glow); g.drawRoundedRectangle(w.reduced(1), 3, 1.5f); }
}
void PracticeView::tick()
{
    if (! isVisible()) return; timing.tick(); const bool on = u.metronomeOn(), counts = u.counting(), tr = u.value(Practice::MTrain) > 0.5f, ready = u.state() == Practice::State::Ready; start.look(on); start.setButtonText(on ? "Stopp" : "Start"); neck.look(p.showNeck); train.look(tr); play.look(u.playing()); play.setButtonText(counts ? "Einzähler" : u.playing() ? "Pause" : "Abspielen"); loop.look(u.value(Practice::TLoop) > 0.5f);
    for (int i : { (int) Practice::MStep, (int) Practice::MBars, (int) Practice::MTarget }) dials[i]->setVisible(tr && ! drumTab); for (auto* d : dials) d->refresh(); bpm.refresh(); play.setEnabled(u.file() != File()); again.setEnabled(u.file() != File()); for (auto* b : { &setA, &setB, &loop, &cue }) b->setEnabled(ready); if (songSeen != p.songs.revision) { songSeen = p.songs.revision; repaint(wave); } last.setEnabled(! u.recent().isEmpty());
    if (const int h = u.click.hits; h != seenHits) { seenHits = h; flash = 1; repaint(lamps); } else if (flash > 0) { flash = flash > 0.05f ? flash * 0.72f : 0; if (flash == 0) repaint(lamps); }
    // Beim Steigern zeigt das Tempofeld weiter das Songtempo, das laufende Tempo steht daneben.
    const auto t = tr && on ? String(roundToInt(u.click.tempo.load())) : String(); if (t != now) { now = t; repaint(0, 0, Left + Pad, 44); repaint(lamps); }
    beat.look(u.drumsOn()); beat.setButtonText(u.drumsOn() ? "Stopp" : "Start"); fillIn.setEnabled(u.drumsOn()); fillIn.look(u.drums.fillWanted || u.drums.filling); const int lb = u.loopBars(); bars.setVisible(drumTab && lb > 0); if (lb > 0) bars.setButtonText("Loop: " + (lb == 1 ? T("1 Takt") : String(lb) + " " + T("Takte")));
    if (drumTab) { const int s = u.drumsOn() ? u.drums.step.load() : -1, c = roundToInt(u.value(Practice::DGroove)) * 8 + roundToInt(u.value(Practice::DCymbal)); if (s != gridStep || c != gridKey) { gridStep = s; gridKey = c; repaint(grid); } }
    const auto k = u.file().getFullPathName() + String(int(u.state())) + String(u.loopA(), 3) + "/" + String(u.loopB(), 3) + String(int(loop.lit)) + String(u.beats()) + String(int(on)) + String(int(u.drumsOn())); if (k != key) { key = k; repaint(); } if (const auto c = clockText(); c != shownClock) { shownClock = c; repaint(clock); } if (const int x = roundToInt(xOf(u.position()) * 2); x != headX) { headX = x; repaint(wave); }
}

// ---- Bedienung
void PracticeView::mouseDown(const MouseEvent& e)
{
    grab = 0; for (int i = 0; i < 2; ++i) if (tabs[i].contains(e.getPosition())) { setTab(i == 1); return; } if (! drumTab && lamps.contains(e.getPosition())) { for (int i = 0; i < u.beats(); ++i) if (beatCell(i).contains(e.position)) u.setAccent(i, u.accent(i) == Metronome::Strong ? Metronome::Normal : u.accent(i) == Metronome::Normal ? Metronome::Off : Metronome::Strong); repaint(lamps); return; }
    if (! wave.contains(e.getPosition())) return; if (u.track() && e.mods.isPopupMenu()) { const int i = cueAt(e.position); cueMenu(i >= 0 ? cues()[(size_t) i].at : timeAt(e.position.x), i, nullptr); return; }
    if (const int i = cueAt(e.position); i >= 0) { marks = p.songs.song().cues; pick = i; pickAt = marks[(size_t) i].at; pickX = e.position.x; moved = false; grab = 5; return; } if (u.track() == nullptr) { if (e.getNumberOfClicks() == 1 && u.state() != Practice::State::Loading) grab = 4; return; } grab = handleAt(e.position); if (grab == 0) { grab = 3; u.seek(timeAt(e.position.x)); tick(); }
}
void PracticeView::mouseDrag(const MouseEvent& e) { const double t = timeAt(e.position.x); if (grab == 1) u.setLoop(jmin(t, u.loopB() - Practice::MinLoop), u.loopB()); else if (grab == 2) u.setLoop(u.loopA(), jmax(t, u.loopA() + Practice::MinLoop)); else if (grab == 3) u.seek(t); else if (grab == 5)
    {
        const float d = e.position.x - pickX; if (! moved && std::abs(d) < 3) return; moved = true; marks[(size_t) pick].at = jlimit(0.0, u.length(), pickAt + double(d) / (wave.toFloat().getWidth() - 12) * u.length() * (e.mods.isShiftDown() ? 0.1 : 1.0)); repaint(wave);
    }
    if (grab) tick();
}
void PracticeView::mouseUp(const MouseEvent& e)
{
    if (grab == 5) { const auto l = marks; const int i = pick; grab = 0; pick = -1; if (moved) { auto r = l; r.push_back(r[(size_t) i]); r.erase(r.begin() + i); p.songs.setCues(r); } else cueMenu(l[(size_t) i].at, i, nullptr); repaint(wave); return; }      // die gezogene Marke kommt ans Ende und gewinnt an gleicher Stelle
    if (std::exchange(grab, 0) == 4 && wave.contains(e.getPosition())) choose();
}
void PracticeView::mouseMove(const MouseEvent& e) { setMouseCursor(handleAt(e.position) || cueAt(e.position) >= 0 ? MouseCursor::LeftRightResizeCursor : (! drumTab && lamps.contains(e.getPosition())) || tabs[0].contains(e.getPosition()) || tabs[1].contains(e.getPosition()) || wave.contains(e.getPosition()) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }
String PracticeView::getTooltip()
{
    const auto m = getMouseXYRelative(); if (cueAt(m.toFloat()) >= 0) return T("Ziehen verschiebt den Wechsel, mit Umschalttaste fein. Klick öffnet das Menü."); if (wave.contains(m) && p.songs.cuesFit()) return T("Rechtsklick: Wechsel an dieser Stelle");
    return ! drumTab && lamps.contains(getMouseXYRelative()) ? T("Klick auf einen Schlag: betont, normal oder stumm") : String();
}
void PracticeView::setTab(bool d)
{
    drumTab = d; settings::set("ueben", d ? "drums" : ""); for (int i : { (int) Practice::MMeter, (int) Practice::MDivide, (int) Practice::MSound, (int) Practice::MLevel }) dials[i]->setVisible(! d); for (int i : { (int) Practice::DGroove, (int) Practice::DKit, (int) Practice::DCymbal, (int) Practice::DLevel, (int) Practice::DFill, (int) Practice::DStart }) dials[i]->setVisible(d);
    start.setVisible(! d); train.setVisible(! d); beat.setVisible(d); fillIn.setVisible(d); bars.setVisible(false); for (int i : { (int) Practice::MStep, (int) Practice::MBars, (int) Practice::MTarget }) dials[i]->setVisible(! d && u.value(Practice::MTrain) > 0.5f); gridStep = -2; placeStrip(); tick(); repaint();
}
// Der Takt, der gerade laeuft: Becken, Snare, Kick
void PracticeView::paintGrid(Graphics& g)
{
    const auto a = grid.toFloat(); recess(g, a, 3); const auto& G = grooves[jlimit(0, NumGrooves - 1, roundToInt(u.value(Practice::DGroove)))]; const int n = G.meter.beats * G.steps, bar0 = gridStep >= 0 ? jmin(gridStep, G.length() - 1) / n * n : 0; auto in = a.reduced(10, 6); const auto names = in.removeFromLeft(50); const float w = in.getWidth() / float(n), h = in.getHeight() / 3;
    if (gridStep >= 0) { g.setColour(glow.withAlpha(0.22f)); g.fillRect(in.getX() + w * float(gridStep % n), a.getY() + 1, w, a.getHeight() - 2); } g.setColour(soft.withAlpha(0.25f)); for (int b = 1; b < G.meter.beats; ++b) g.fillRect(in.getX() + w * float(b * G.steps) - 0.5f, in.getY(), 1.0f, in.getHeight());
    static const char* const rows[] { "Becken", "Snare", "Kick" }; for (int k = 0; k < 3; ++k)
    {
        const float y = in.getY() + h * float(k); put(g, T(rows[k]), { names.getX(), y, names.getWidth(), h }, jmin(12.0f, h), 1, soft);
        for (int i = 0; i < n; ++i) { const int s = bar0 + i, o = G.level(G.other, s), v = k == 2 ? G.level(G.kick, s) : k == 1 ? jmax(G.level(G.snare, s), G.second == DStick ? o : 0) : jmax(G.level(G.hat, s), G.second == DStick ? 0 : o); const auto c = Point<float>(in.getX() + w * (float(i) + 0.5f), y + h / 2); const float r = jmin(w, h) * (v == 3 ? 0.36f : v == 2 ? 0.27f : v == 1 ? 0.18f : 0.07f); const bool now2 = s == gridStep; g.setColour(v == 0 ? soft.withAlpha(0.35f) : now2 ? glow : ember.withAlpha(v == 1 ? 0.6f : 0.95f)); g.fillEllipse(Rectangle<float>(r * 2, r * 2).withCentre(c)); }
    }
}
void PracticeView::loopMenu()
{
    const int b = u.loopBars(); if (b <= 0) return; const double t = u.loopTempo() / b; PopupMenu m; for (int i : { 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 16, 20, 24, 32, 48, 64 }) if (const double q = t * i; q >= 35 && q <= 280) m.addItem(i, (i == 1 ? T("1 Takt") : String(i) + " " + T("Takte")) + ",  " + String(roundToInt(q)) + " BPM", true, i == b); m.addSeparator(); m.addItem(1000, T("Selbst erkennen")); Component::SafePointer<PracticeView> s(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(bars), [s](int r) { if (s && r > 0) { s->u.setLoopBars(r == 1000 ? 0 : r); s->tick(); } });
}
void PracticeView::mark(bool end)
{
    const double at = u.position(); if (! end) u.setLoop(at, u.loopB() > at + Practice::MinLoop ? u.loopB() : u.length()); else { u.setLoop(u.loopA() < at - Practice::MinLoop ? u.loopA() : 0, at); u.set(Practice::TLoop, 1); } tick();
}

// ---- Wechsel
static String fine(double s) { const int c = jmax(0, roundToInt(s * 100)); return String(c / 6000) + ":" + String(c / 100 % 60).paddedLeft('0', 2) + "." + String(c % 100).paddedLeft('0', 2); }
bool PracticeView::cueLane(bool b) const { if (! p.songs.cuesFit()) return false; for (auto& c : cues()) if (c.boost() == b) return true; return false; }
Rectangle<float> PracticeView::laneOf(bool b) const { auto r = wave.toFloat().reduced(1, 2); if (b && cueLane(false)) r.removeFromBottom(16); return r.removeFromBottom(15); }
String PracticeView::tagText(int i) const { const auto& c = cues()[(size_t) i]; return grab == 5 && moved && i == pick ? fine(c.at) : p.songs.cueName(c); }
Rectangle<float> PracticeView::tagOf(int i) const
{
    const auto& l = cues(); const auto& c = l[(size_t) i]; const auto a = laneOf(c.boost()); double next = u.length(); for (auto& o : l) if (o.boost() == c.boost() && o.at > c.at) next = jmin(next, o.at);      // beim Ziehen kann die Reihenfolge wechseln
    const float x = xOf(jmin(c.at, u.length())), wide = jmin(120.0f, GlyphArrangement::getStringWidth(text(11.5f, 1), tagText(i)) + 11), room = jmax(7.0f, xOf(next) - x - 1); const float w = jmin(wide, room); return { jmin(x, a.getRight() - w), a.getY(), w, a.getHeight() };
}
int PracticeView::cueAt(Point<float> q) const { if (! p.songs.cuesFit() || ! wave.toFloat().contains(q)) return -1; const auto& l = cues(); for (int i = (int) l.size(); --i >= 0;) if (tagOf(i).expanded(2, 1).contains(q)) return i; return -1; }
void PracticeView::paintCues(Graphics& g)
{
    const auto& l = cues(); const float dim = p.songs.song().autoCue ? 1.0f : 0.4f;
    for (bool b : { false, true })
    {
        if (! cueLane(b)) continue; const auto a = laneOf(b); g.setColour(night); g.fillRect(a); const auto tint = b ? ember : ivory;
        for (int i = 0; i < (int) l.size(); ++i) if (l[(size_t) i].boost() == b)
        {
            double next = u.length(); for (auto& o : l) if (o.boost() == b && o.at > l[(size_t) i].at) next = jmin(next, o.at); const auto t = tagOf(i); const float x = xOf(jmin(l[(size_t) i].at, u.length())); const bool off = l[(size_t) i].what == Cue::BoostOff;
            if (! off) { g.setColour(tint.withAlpha(0.22f * dim)); g.fillRect(x, a.getY(), xOf(next) - x, a.getHeight()); } g.setColour(tint.withAlpha(0.45f * dim)); g.fillRect(x - 0.5f, wave.toFloat().getY() + 2, 1.0f, a.getY() - wave.toFloat().getY() - 2);
            if (off) { g.setColour(tint.withAlpha(dim)); g.drawRect(t, 1.0f); } else { g.setColour(tint.withAlpha(dim)); g.fillRect(t); } if (t.getWidth() > 16) put(g, tagText(i), t.withTrimmedLeft(5), 11.5f, 1, off ? tint.withAlpha(dim) : night, Justification::centredLeft);
        }
    }
}
void PracticeView::putCue(double at, int what, int index)
{
    auto l = p.songs.song().cues; if (isPositiveAndBelow(index, (int) l.size())) l.erase(l.begin() + index); const Cue c { jlimit(0.0, u.length(), at), what }; std::erase_if(l, [&](const Cue& o) { return o.boost() == c.boost() && std::abs(o.at - c.at) < 0.05; }); l.push_back(c); p.songs.setCues(l); tick();
}
void PracticeView::dropCue(int i) { auto l = p.songs.song().cues; if (! isPositiveAndBelow(i, (int) l.size())) return; l.erase(l.begin() + i); p.songs.setCues(l); tick(); }
void PracticeView::cueTime(int i)
{
    const auto l = p.songs.song().cues; if (! isPositiveAndBelow(i, (int) l.size())) return; const auto was = l[(size_t) i]; dialog = std::make_unique<AlertWindow>(T("Zeitpunkt des Wechsels"), T("Minuten:Sekunden, zum Beispiel 1:23.5"), MessageBoxIconType::NoIcon); dialog->setLookAndFeel(&getLookAndFeel()); dialog->addTextEditor("t", fine(was.at)); dialog->addButton(T("Übernehmen"), 1, KeyPress(KeyPress::returnKey)); dialog->addButton(T("Abbrechen"), 0, KeyPress(KeyPress::escapeKey)); Component::SafePointer<PracticeView> s(this); const auto song = p.songs.name();
    dialog->enterModalState(true, ModalCallbackFunction::create([s, was, song](int ok)
    {
        if (! s) return; const auto t = s->dialog->getTextEditorContents("t").trim().replaceCharacter(',', '.'); s->dialog.reset(); if (! ok || ! t.containsAnyOf("0123456789") || ! t.containsOnly("0123456789:.") || s->p.songs.name() != song) return;
        const auto& now = s->p.songs.song().cues; const auto it = std::find(now.begin(), now.end(), was); if (it != now.end()) s->putCue(t.contains(":") ? t.upToFirstOccurrenceOf(":", false, false).getIntValue() * 60 + t.fromFirstOccurrenceOf(":", false, false).getDoubleValue() : t.getDoubleValue(), was.what, int(it - now.begin()));
    }));
}
void PracticeView::cueMenu(double at, int index, Component* target)      // index -1: neuer Wechsel an der Stelle at
{
    PopupMenu m; const auto o = target ? PopupMenu::Options().withTargetComponent(target) : PopupMenu::Options(); Component::SafePointer<PracticeView> s(this);
    if (! p.songs.cuesFit())
    {
        m.addSectionHeader(T("Wechsel gehören zu einem Song")); m.addItem(1, T("Songs …")); m.showMenuAsync(o, [s](int r) { if (s && r == 1 && s->openSongs) s->openSongs(); }); return;
    }
    const auto& q = p.songs.song(); const bool old = index >= 0; const int what = old ? q.cues[(size_t) index].what : -1; const bool room = old || (int) q.cues.size() < Cue::Max; const auto& k = p.sets.info(q.preset); const bool here = p.presetFile == library::presets().getChildFile(q.preset);
    m.addSectionHeader((old ? p.songs.cueName(q.cues[(size_t) index]) + "  " : T("Wechsel bei") + " ") + fine(at)); for (int c = 0; c < NumScenes; ++c) if ((k.scenes >> c & 1) || (here && p.sceneUsed(c))) m.addItem(c + 1, p.songs.cueName({ 0, c }), room, c == what); m.addSeparator(); for (int b : { (int) Cue::BoostOn, (int) Cue::BoostOff }) m.addItem(b + 1, p.songs.cueName({ 0, b }), room, b == what); m.addSeparator();
    if (old) { m.addItem(40, T("Zeitpunkt eingeben …")); m.addItem(41, T("0,1 s früher")); m.addItem(42, T("0,1 s später")); m.addItem(43, T("Ab 3 s davor abspielen")); m.addSeparator(); m.addItem(44, T("Entfernen")); }
    else { m.addItem(30, T("Automatisch wechseln"), true, q.autoCue); PopupMenu all; all.addItem(31, T("Wirklich alle entfernen")); m.addSubMenu(T("Alle Wechsel entfernen"), all, ! q.cues.empty()); }
    const auto song = p.songs.name(); const auto was = q.cues;
    m.showMenuAsync(o, [s, at, index, what, song, was](int r)
    {
        if (! s || r == 0 || s->p.songs.name() != song || s->p.songs.song().cues != was) return; auto& so = s->p.songs;
        if (r <= Cue::NumWhat) s->putCue(at, r - 1, index); else if (r == 30) so.edit(song, [](Songs::Song& e) { e.autoCue = ! e.autoCue; }); else if (r == 31) so.setCues({}); else if (r == 40) s->cueTime(index); else if (r == 41 || r == 42) s->putCue(at + (r == 41 ? -0.1 : 0.1), what, index); else if (r == 43) { s->u.seek(at - 3); s->u.play(); } else if (r == 44) s->dropCue(index); s->tick(); s->repaint(s->wave);
    });
}
void PracticeView::wholeLoop() { u.setLoop(0, u.length()); u.set(Practice::TLoop, 1); tick(); }
void PracticeView::choose()
{
    const auto start0 = u.file().existsAsFile() ? u.file().getParentDirectory() : File::getSpecialLocation(File::userMusicDirectory); chooser = std::make_unique<FileChooser>(T("Audiodatei wählen"), start0, "*." + String(Practice::extensions()).replace(";", ";*.")); Component::SafePointer<PracticeView> s(this);
    chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [s](const FileChooser& c) { if (s && c.getResult() != File()) s->u.open(c.getResult()); });
}
void PracticeView::recentMenu()
{
    PopupMenu m; const auto l = u.recent(); for (int i = 0; i < l.size(); ++i) m.addItem(i + 1, l[i].getFileNameWithoutExtension(), true, l[i] == u.file()); m.addSeparator(); m.addItem(100, T("Liste leeren")); Component::SafePointer<PracticeView> s(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(last), [s, l](int r) { if (! s || r == 0) return; if (r == 100) s->u.forgetRecent(); else s->u.open(l[r - 1]); s->tick(); });
}
bool PracticeView::isInterestedInFileDrag(const StringArray& f) { return f.size() == 1 && File(f[0]).hasFileExtension(Practice::extensions()); }
void PracticeView::filesDropped(const StringArray& f, int, int) { over = false; u.open(File(f[0])); repaint(); }
} // namespace ui
