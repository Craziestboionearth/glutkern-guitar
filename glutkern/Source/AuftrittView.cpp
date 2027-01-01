#include "AuftrittView.h"
using namespace juce;
using namespace auftritt;

namespace ui
{
static constexpr float TextX = 232, ButtonW = 190; static constexpr uint32 TestMs = 20000;
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static Colour colourOf(Grade g) { return g == Good ? Colour(0xff7fc79a) : g == Hint ? glow : g == Bad ? Colour(0xffff5a45) : soft; }
static String word(Grade g) { return T(g == Good ? "In Ordnung" : g == Hint ? "Hinweis" : g == Bad ? "Problem" : g == Open ? "Nicht prüfbar" : "Läuft noch"); }

CheckPage::CheckPage(GlutkernProcessor& pr) : p(pr)
{
    source = [this] { return auftritt::device(p); }; for (auto* c : std::initializer_list<Component*> { &close, &again, &view }) addAndMakeVisible(c); for (auto* c : { &audio, &feet, &maps, &deck, &sets, &level }) body.addAndMakeVisible(c); view.setViewedComponent(&body, false); view.setScrollBarsShown(true, false); setWantsKeyboardFocus(true);
    close.quiet = true; close.onClick = [this] { setVisible(false); }; again.onClick = [this] { start(); }; audio.onClick = [] { auftritt::settings(); }; for (auto* b : { &feet, &deck }) { b->lamp = true; b->onClick = [this] { test(! testOn); }; b->setTooltip(T("Zeigt, welche Schalter ankommen und was darauf liegt. Solange der Test läuft, lösen sie nichts aus.")); }
    maps.onClick = [this] { if (openMidi) openMidi(); }; sets.onClick = [this] { if (openSets) openSets(); }; level.onClick = [this] { listenAgain(); judge(); };
}
CheckPage::~CheckPage() { setVisible(false); if (job) job->stop = true; pool.removeAllJobs(true, 20000); }
bool CheckPage::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { setVisible(false); return true; } return false; }
void CheckPage::visibilityChanged() { if (isVisible()) return; test(false); p.probe.listen = false; if (job) { job->stop = true; job.reset(); } }      // die Schalter wirken sofort wieder, egal wie die Seite zugeht
void CheckPage::open() { setVisible(true); toFront(true); grabKeyboardFocus(); view.setViewPosition(0, 0); start(); }
void CheckPage::start()
{
    test(false); presses.clear(); haveDropouts = false; count = 0; alive = p.remote.alive; aliveAt = Time::getMillisecondCounter(); scanned = loud = {}; scanned.text = T("Presets, Modelle, Boxen und Tracks werden gelesen."); for (auto& l : lines) l = {}; if (job) job->stop = true; job = std::make_shared<Job>(); listenAgain();
    pool.addJob([this, j = job, name = p.sets.name()] { auto r = scan(p, name, [&] { return j->stop.load(); }); j->r = std::move(r); j->done = true; }); judge();
}
void CheckPage::listenAgain() { meter = {}; p.probe.samples = 0; p.probe.in = p.probe.chain = p.probe.out = 0; p.probe.listen = true; }

// ---- Schalter testen
void CheckPage::test(bool on)
{
    if (on == testOn) return; testOn = on; testAt = Time::getMillisecondCounter(); p.probe.quiet = on ? 1.0f : 0.0f; p.remote.quietUntil = on ? jmax(1u, testAt + 1000) : 0u; ear.listen(on); int a, n, b, k; auto& f = p.probe.fifo; f.prepareToRead(f.getNumReady(), a, n, b, k); f.finishedRead(n + k); p.remote.takeKeys(); if (on) presses.clear(); feet.look(on); deck.look(on); if (isVisible()) judge();
}
void CheckPage::press(const String& device, const midi::Last& m)
{
    testAt = Time::getMillisecondCounter(); for (auto& x : presses) if (x.kind == m.kind && x.num == m.num && x.chan == m.chan && x.device == device) { x.count += m.val >= 64; return; }
    Press x; x.device = device; x.kind = m.kind; x.num = m.num; x.chan = m.chan; x.count = 1; x.deck = isDeck(device); x.what = meaning(p, m.kind, m.num, m.chan); presses.push_back(x); if (presses.size() > 24) presses.erase(presses.begin());
}
void CheckPage::key(const String& c)      // Befehle des Glutkern-Plugins im Stream Deck, siehe Remote::handle
{
    testAt = Time::getMillisecondCounter(); const std::pair<const char*, int> all[] { { "main", action::LoopMain }, { "dub", action::LoopMain }, { "play", action::LoopMain }, { "stop", action::LoopStop }, { "undo", action::LoopUndo }, { "clear", action::LoopClear }, { "redo", action::LoopRedo }, { "half", action::LoopHalf }, { "reverse", action::LoopReverse }, { "fade", action::LoopFade }, { "end", action::LoopEnd }, { "arm", action::LoopArm }, { "snap", GLoopSnap + 1 }, { "save", action::LoopSave }, { "load", action::LoopLoad }, { "boost_down", action::Boost }, { "level", GLoopLvl + 1 } };
    for (auto& [n, t] : all) if (c == n) { const auto what = p.targetName(t); for (auto& x : presses) if (x.name == c) { ++x.count; return; } Press x; x.name = c; x.kind = -1; x.count = 1; x.deck = true; x.what = what; presses.push_back(x); return; }
}
String CheckPage::shown(const Press& x) const
{
    auto s = x.kind < 0 ? T("Glutkern-Taste") : (x.kind == midi::CC ? "CC " : x.kind == midi::PC ? "PC " : "Note ") + String(x.num) + ", " + fill(T("Kanal %1"), { String(x.chan) }) + (x.device.isNotEmpty() ? ", " + x.device : String()); return s + ":  " + (x.what.isEmpty() ? T("nicht belegt") : x.what) + (x.count > 1 ? "  (" + String(x.count) + U8("×)") : String());
}

// ---- Bewerten
void CheckPage::judge()
{
    dev = source(); dev.running = Time::getMillisecondCounter() - aliveAt < 1500; if (! haveDropouts && dev.open) { firstDropouts = dev.dropouts; haveDropouts = true; } if (dev.dropouts < firstDropouts) firstDropouts = 0;      // anderes Geraet, neue Zaehlung
    lines[Interface] = judgeInterface(dev, dev.dropouts - firstDropouts); Pressed f, d; for (auto& x : presses) { auto& q = x.deck ? d : f; (x.what.isEmpty() ? q.unknown : q.any) = true; }
    int n = 0; const auto own = p.ownKey(); for (auto& m : p.maps()) n += m.target != 0 && (m.only.isEmpty() || m.only == own); lines[Feet] = judgeFeet(dev, n, f); lines[Deck] = judgeDeck(dev, d);
    for (int r : { (int) Feet, (int) Deck }) { if (testOn) lines[r].more.add(T("Test läuft: Tritte und Tasten lösen jetzt nichts aus. 20 Sekunden nach dem letzten Druck wirken sie wieder.")); int left = 8; for (auto i = presses.rbegin(); i != presses.rend() && left > 0; ++i) if (i->deck == (r == Deck)) { lines[r].more.add(shown(*i)); --left; } }
    if (job && job->done) { scanned = job->r.set; loud = job->r.loud; job.reset(); } lines[Set] = scanned; if (lines[Set].more.size() > 12) { const int rest = lines[Set].more.size() - 11; lines[Set].more.removeRange(11, rest); lines[Set].more.add(fill(T("und %1 weitere"), { String(rest) })); }
    const bool silent = p.engine.muted || (p.engine.tuning && p.engine.tuneMute); if (! dev.running && ! meter.done()) { lines[Level] = { Open, T("Ohne laufendes Audio lässt sich der Pegel nicht prüfen."), {} }; if (loud.grade != Busy) lines[Level] = join(lines[Level], loud); } else lines[Level] = loud.grade == Busy ? meter.line(silent) : join(meter.line(silent), loud);
    total = verdict(lines, NumRows); audio.setVisible(dev.app); String k; for (auto& l : lines) k << int(l.grade) << l.text << l.more.joinIntoString("|") << "\n"; if (k != seen) { seen = k; arrange(); repaint(); }
}
void CheckPage::tick()
{
    if (! isVisible()) return; if (p.showLive) { setVisible(false); return; } const auto now = Time::getMillisecondCounter(); if (const auto a = p.remote.alive.load(); a != alive) { alive = a; aliveAt = now; }
    if (testOn)
    {
        std::vector<midi::Last> got; int a, n, b, k; auto& f = p.probe.fifo; f.prepareToRead(f.getNumReady(), a, n, b, k); for (int i = 0; i < n; ++i) got.push_back(p.probe.seen[a + i]); for (int i = 0; i < k; ++i) got.push_back(p.probe.seen[b + i]); f.finishedRead(n + k);
        const auto had = presses.size(); int hits = 0; if (ear.on) for (auto& h : ear.take()) { press(h.device, h.m); ++hits; } else for (auto& m : got) { press({}, m); ++hits; } for (auto& c : p.remote.takeKeys()) { key(c); ++hits; }
        if (now - testAt > TestMs) test(false); else { p.probe.quiet = 1.0f; p.remote.quietUntil = jmax(1u, now + 1000); if (hits > 0 || had != presses.size()) judge(); }
    }
    const bool was = meter.done(); const float in = p.probe.in.exchange(0), chain = p.probe.chain.exchange(0), out = p.probe.out.exchange(0); meter.feed(p.probe.samples.exchange(0) / jmax(1.0, p.getSampleRate()), in, chain, out);
    const float i2 = jmax(in, inL * 0.86f), o2 = jmax(out, outL * 0.86f); if (std::abs(i2 - inL) + std::abs(o2 - outL) > 0.0005f || ! was) { inL = i2; outL = o2; body.repaint(bars().getSmallestIntegerContainer()); }
    if (++count % 30 == 0 || was != meter.done() || (job && job->done)) judge();
}

// ---- Aufteilung und Bild
void CheckPage::resized() { auto r = getLocalBounds().reduced(24, 18); auto top = r.removeFromTop(74); close.setBounds(top.removeFromRight(36).removeFromTop(40)); top.removeFromRight(8); again.setBounds(top.removeFromRight(190).removeFromTop(40).reduced(0, 2)); r.removeFromTop(8); view.setBounds(r.reduced(2)); arrange(); }
void CheckPage::arrange()
{
    const float w = float(jmax(400, view.getWidth() - 14)), tw = w - TextX - ButtonW - 44; float y = 0; for (int i = 0; i < NumRows; ++i)
    {
        auto& s = shape[i]; const auto& l = lines[i]; AttributedString a; a.setWordWrap(AttributedString::byWord); a.setLineSpacing(3); a.append(l.text, text(16), paper); const auto extra = colourOf(l.grade == Good || l.grade == Busy || l.grade == Open ? Open : Hint); for (auto& m : l.more) a.append((a.getText().isEmpty() ? "" : "\n") + m, text(14.5f), extra);
        s.text.createLayout(a, tw); s.y = y; s.h = jmax(i == Feet ? 96.0f : 74.0f, s.text.getHeight() + 30 + (i == Level ? 26.0f : 0.0f)); y += s.h;
    }
    body.setSize(roundToInt(w), jmax(view.getHeight(), roundToInt(y))); const auto at = [&](Btn& b, int row, int nth) { b.setBounds(roundToInt(w - ButtonW - 16), roundToInt(shape[row].y) + 14 + nth * 38, int(ButtonW), 34); }; at(audio, Interface, 0); at(feet, Feet, 0); at(maps, Feet, 1); at(deck, Deck, 0); at(sets, Set, 0); at(level, Level, 0); body.repaint();
}
Rectangle<float> CheckPage::bars() const { const auto& s = shape[Level]; return { TextX, s.y + s.h - 30, float(body.getWidth()) - TextX - ButtonW - 44, 20 }; }
void CheckPage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); put(g, T("Auftritts-Check"), { 26, 18, 420, 34 }, 24, 2, paper); lampDot(g, { 36, 74 }, 6, total.grade != Open && total.grade != Busy, colourOf(total.grade)); const auto w = GlyphArrangement::getStringWidth(text(19, 2), total.text) + 14; put(g, total.text, { 56, 58, w, 32 }, 19, 2, colourOf(total.grade)); put(g, total.more.joinIntoString(",  "), { 56 + w + 6, 59, float(getWidth()) - w - 330, 32 }, 15, 0, soft);
    recess(g, view.getBounds().toFloat().expanded(2), 5);
}
void CheckPage::paintRows(Graphics& g)
{
    const char* const names[NumRows] { "Interface", "Fußschalter", "Stream Deck", "Setlist", "Pegel" }; const float w = float(body.getWidth()); for (int i = 0; i < NumRows; ++i)
    {
        const auto& s = shape[i]; const auto& l = lines[i]; if (i > 0) { g.setColour(line); g.fillRect(14.0f, s.y, w - 28, 1.0f); } lampDot(g, { 26, s.y + 25 }, 5, l.grade != Open && l.grade != Busy, colourOf(l.grade)); put(g, T(names[i]), { 48, s.y + 12, TextX - 58, 26 }, 18, 2, paper); put(g, word(l.grade), { 48, s.y + 37, TextX - 58, 20 }, 14, 1, colourOf(l.grade)); s.text.draw(g, { TextX, s.y + 15, w - TextX - ButtonW - 44, s.h });
    }
    auto b = bars(); const float half = b.getWidth() / 2; for (int i = 0; i < 2; ++i)      // Spitzen von -60 bis 0 dB, daneben laeuft beim Eingang mit, wie lange schon gespielt wurde
    {
        auto r = b.withWidth(half - 14).translated(float(i) * (half + 7), 0); put(g, T(i ? "Ausgang" : "Eingang"), r.removeFromLeft(74), 13, 1, soft); r = r.withSizeKeepingCentre(r.getWidth(), 6); const float l = jlimit(0.0f, 1.0f, (Decibels::gainToDecibels((i ? outL : inL) + 1e-6f) + 60) / 60); g.setColour(raised); g.fillRoundedRectangle(r, 3); g.setColour(l > 0.985f ? colourOf(Bad) : l > 0.95f ? glow : colourOf(Good)); if (l > 0) g.fillRoundedRectangle(r.withWidth(r.getWidth() * l), 3);
        if (i == 0 && ! meter.done()) { g.setColour(ember); g.fillRoundedRectangle(r.translated(0, 9).withHeight(2).withWidth(r.getWidth() * meter.progress()), 1); }
    }
}
}
