#include "CoachView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void write(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static String signedMs(float v) { return String(roundToInt(std::abs(v))) + " ms"; }

void timingScale(Graphics& g, Rectangle<float> r, const coach::Coach& c, float reach, int dots)
{
    recess(g, r, 3); const auto in = r.reduced(8, 2); const float mid = in.getCentreX(), px = in.getWidth() * 0.5f / reach; g.setColour(glow.withAlpha(0.10f)); g.fillRect(mid - coach::TightMs * px, r.getY() + 1, 2 * coach::TightMs * px, r.getHeight() - 2); g.setColour(soft.withAlpha(0.7f)); g.fillRect(mid - 0.75f, r.getY() + 1, 1.5f, r.getHeight() - 2);
    const auto& q = c.result(); const int n = (int) q.dev.size(), from = jmax(0, n - dots); const float size = jlimit(5.0f, 11.0f, r.getHeight() * 0.32f);
    for (int i = from; i < n; ++i)      // aelter = blasser. Toene neben dem Raster sind nur ein Ring
    {
        const float age = float(n - 1 - i) / float(dots), a = 0.95f - 0.75f * age, x = mid + jlimit(-reach, reach, q.dev[(size_t) i]) * px; const auto e = Rectangle<float>(size, size).withCentre({ x, r.getCentreY() }); g.setColour((i == n - 1 ? glow : ember).withAlpha(a)); if (q.off[(size_t) i]) g.drawEllipse(e.reduced(1), 1.3f); else g.fillEllipse(e);
    }
    if (q.used >= 4) { const float x = mid + jlimit(-reach, reach, q.bias) * px; Path t; t.addTriangle(x - 5, r.getY() + 1, x + 5, r.getY() + 1, x, r.getY() + 8); g.setColour(paper); g.fillPath(t); }      // Durchschnitt
}
String timingWords(const coach::Coach& c, bool brief)
{
    const auto& q = c.result(); if (q.used < 4) return brief ? T("Übungs-Coach") : T("Starte das Metronom oder die Drums und spiel mit. Nach ein paar Tönen siehst du hier, wie du liegst.");
    const auto about = c.deviceKnown() ? String() : String("~ ");      // Latenz unbekannt: nur ungefaehr
    if (brief) return about + (std::abs(q.bias) < coach::OnMs ? T("auf dem Klick") : signedMs(q.bias) + " " + T(q.bias < 0 ? "davor" : "dahinter"));
    return std::abs(q.bias) < coach::OnMs ? T("Du liegst im Schnitt genau auf dem Klick.") : T(q.bias < 0 ? "Du liegst im Schnitt %d ms vor dem Klick." : "Du liegst im Schnitt %d ms hinter dem Klick.").replace("%d", String(roundToInt(std::abs(q.bias))));
}

// ---- Streifen im Uebungsbereich
TimingStrip::TimingStrip(GlutkernProcessor& pr) : p(pr) { setMouseCursor(MouseCursor::PointingHandCursor); setTooltip(T("Links von der Mitte warst du vor dem Klick, rechts dahinter. Klicken zeigt mehr und deinen Fortschritt.")); setTitle(T("Übungs-Coach")); }
void TimingStrip::tick() { const bool o = p.practice.metronomeOn() || p.practice.drumsOn(); if (p.coach.changes() != seen || o != on) { seen = p.coach.changes(); on = o; repaint(); } }
void TimingStrip::paint(Graphics& g) { auto r = getLocalBounds().toFloat(); auto t = r.removeFromRight(124); timingScale(g, r, p.coach, 60, 16); const bool has = p.coach.result().used >= 4; write(g, timingWords(p.coach, true), t.withTrimmedLeft(10), 13.5f, 1, has ? paper : soft); }
void TimingStrip::mouseUp(const MouseEvent& e) { if (getLocalBounds().contains(e.getPosition()) && open) open(); }

// ---- Seite
static constexpr float tempos[][2] { { 0, 1000 }, { 0, 80 }, { 80, 110 }, { 110, 140 }, { 140, 1000 } };
static String tempoName(int i) { return i == 0 ? T("Alle Tempi") : i == 1 ? T("Unter 80 BPM") : i == 4 ? T("Ab 140 BPM") : String(i == 2 ? "80 - 110 BPM" : "110 - 140 BPM"); }

CoachPage::CoachPage(GlutkernProcessor& pr) : p(pr), bpm(pr, GTempo, [&pr](double v) { pr.setTempo(v); }), raster(pr), adjust(pr)
{
    for (auto* c : std::initializer_list<Component*> { &close, &start, &keep, &days, &weeks, &tempo, &more, &bpm, &raster, &adjust }) addAndMakeVisible(c); close.quiet = true; close.onClick = [this] { setVisible(false); }; start.lamp = keep.lamp = days.lamp = weeks.lamp = true; setWantsKeyboardFocus(true);
    start.onClick = [this] { if (p.practice.drumsOn()) p.practice.setDrums(false); else p.perform(action::MetroToggle); tick(); }; start.menu = [this] { midiMenu(p, start, action::MetroToggle); }; keep.onClick = [this] { p.coach.setKeeping(! p.coach.keeping()); tick(); }; byWeek = settings::get("coach_ansicht") != "tage"; const auto view = [this](bool w) { byWeek = w; settings::set("coach_ansicht", w ? "wochen" : "tage"); fill(); }; days.onClick = [view] { view(false); }; weeks.onClick = [view] { view(true); }; tempo.onClick = tempo.menu = [this] { tempoMenu(); }; more.onClick = more.menu = [this] { moreMenu(); };
    raster.bar = adjust.bar = true; raster.set(p.coach.param(coach::Coach::Raster), T("Du spielst"), nullptr, 0, glow); adjust.set(p.coach.param(coach::Coach::Adjust), T("Ausgleich"), nullptr, 0, glow); raster.setTooltip(T("Welche Notenwerte du spielst. Der Coach erkennt es normalerweise selbst.")); adjust.setTooltip(T("Zusätzliche Verzögerung, etwa durch Bluetooth-Kopfhörer. Mit Kabel bleibt er auf 0.")); keep.setTooltip(T("Merkt sich jeden Durchgang ab 16 Tönen für den Fortschritt")); tempo.setTooltip(T("Zeigt nur Durchgänge in diesem Tempo"));
}
void CoachPage::open() { fill(); setVisible(true); toFront(true); grabKeyboardFocus(); key.clear(); tick(); }
void CoachPage::fill() { data = coach::buckets(p.coach.runs(), byWeek, byWeek ? Weeks : Days, juce::Time::currentTimeMillis(), tempos[range][0], tempos[range][1]); hover = -1; days.look(! byWeek); weeks.look(byWeek); tempo.setButtonText(tempoName(range)); tempo.look(range > 0); repaint(); }
void CoachPage::tempoMenu() { PopupMenu m; for (int i = 0; i < (int) std::size(tempos); ++i) m.addItem(i + 1, tempoName(i), true, i == range); Component::SafePointer<CoachPage> s(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(tempo), [s](int r) { if (s && r > 0) { s->range = r - 1; s->fill(); } }); }
void CoachPage::moreMenu() { PopupMenu m; const bool any = ! p.coach.runs().empty(); m.addItem(1, T("Letzten Durchgang löschen"), any); m.addItem(2, T("Ganzen Verlauf löschen …"), any); Component::SafePointer<CoachPage> s(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(more), [s](int r) { if (s) s->act(r); }); }
void CoachPage::act(int r)
{
    if (r == 1) { p.coach.removeLast(); fill(); } if (r != 2) return; dialog = std::make_unique<AlertWindow>(T("Ganzen Verlauf löschen?"), T("Die Datei mit deinem Fortschritt kommt in den Papierkorb."), AlertWindow::NoIcon); dialog->addButton(T("Löschen"), 1, KeyPress(KeyPress::returnKey)); dialog->addButton(T("Abbrechen"), 0, KeyPress(KeyPress::escapeKey));
    Component::SafePointer<CoachPage> s(this); dialog->enterModalState(true, ModalCallbackFunction::create([s](int k) { if (! s) return; s->dialog->setVisible(false); if (k == 1) { s->p.coach.clear(); s->fill(); } }), false);
}
void CoachPage::resized()
{
    auto r = getLocalBounds().reduced(24, 18); close.setBounds(r.removeFromTop(40).removeFromRight(36)); r.removeFromTop(4 + 32 + 8); const int tall = r.getHeight() > 420 ? 84 : 64; auto top = r.removeFromTop(tall); tiles = top.removeFromRight(390); top.removeFromRight(20); meter = top; r.removeFromTop(20 + 8);
    auto c = r.removeFromTop(44); const auto put = [&](Component& q, int w, int h) { q.setBounds(c.removeFromLeft(w).withSizeKeepingCentre(w, h)); c.removeFromLeft(12); }; put(start, 86, 30); put(bpm, 124, 30); c.removeFromLeft(8); put(raster, 210, 44); put(adjust, 150, 44); keep.setBounds(c.removeFromRight(150).withSizeKeepingCentre(150, 30));
    r.removeFromTop(16); auto h = r.removeFromTop(30); more.setBounds(h.removeFromRight(36)); h.removeFromRight(6); tempo.setBounds(h.removeFromRight(140)); h.removeFromRight(14); weeks.setBounds(h.removeFromRight(90)); h.removeFromRight(6); days.setBounds(h.removeFromRight(80)); r.removeFromTop(10); charts = r;
}
void CoachPage::tick()
{
    if (! isVisible()) return; start.look(p.practice.metronomeOn() || p.practice.drumsOn()); start.setButtonText(start.lit ? "Stopp" : "Start"); keep.look(p.coach.keeping()); bpm.refresh(); raster.refresh(); adjust.refresh();
    if (p.coach.changes() != seen) { seen = p.coach.changes(); if (! p.coach.live()) fill(); repaint(0, 0, getWidth(), meter.getBottom() + 24); } if (const auto k = String(p.coach.deviceMs(), 1) + String(int(p.coach.saves())) + String(p.coach.value(coach::Coach::Adjust)); k != key) { key = k; repaint(); }
}
void CoachPage::mouseMove(const MouseEvent& e) { int h = -1; for (int w = 0; w < NumCharts && ! data.empty(); ++w) if (const auto a = plot(w); a.expanded(0, 24).contains(e.position)) h = jlimit(0, (int) data.size() - 1, int((e.position.x - a.getX()) / a.getWidth() * float(data.size()))); if (h != hover) { hover = h; repaint(charts); } }
void CoachPage::mouseExit(const MouseEvent&) { if (hover >= 0) { hover = -1; repaint(charts); } }
bool CoachPage::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { setVisible(false); return true; } if (k == KeyPress::spaceKey) { start.onClick(); return true; } return false; }

String CoachPage::summary() const
{
    const coach::Bucket *now = nullptr, *old = nullptr; for (auto i = data.rbegin(); i != data.rend(); ++i) if (i->notes > 0) { if (! now) now = &*i; else { old = &*i; break; } } if (! now) return {}; if (! old) return T("Ab dem zweiten Eintrag siehst du hier, was sich verändert.");
    const int d = roundToInt(now->tight * 100) - roundToInt(old->tight * 100); const auto t = T(d == 0 ? "Genau getroffen: gleich wie beim Eintrag davor" : d > 0 ? "Genau getroffen: %d Punkte besser als beim Eintrag davor" : "Genau getroffen: %d Punkte weniger als beim Eintrag davor"); return t.replace("%d", String(std::abs(d)));
}
String CoachPage::dayName(int64 t, bool brief) const { const juce::Time a(t); return (byWeek && ! brief ? T("Woche ab") + " " : String()) + a.formatted(lang::current == 0 ? "%d.%m." : lang::current == 1 ? "%d %b" : "%d/%m"); }
float CoachPage::valueOf(int w, const coach::Bucket& b) const { return w == Tight ? b.tight * 100 : w == Spread ? b.spread : b.seconds / 60; }
String CoachPage::wordOf(int w, float v) const { return w == Tight ? String(roundToInt(v)) + " %" : w == Spread ? U8("± ") + String(roundToInt(v)) + " ms" : v > 0 && v < 1 ? "< 1 min" : String(roundToInt(v)) + " min"; }
Rectangle<float> CoachPage::plot(int w) const { const float gap = 18, wide = (float(charts.getWidth()) - gap * (NumCharts - 1)) / NumCharts; return Rectangle<float>(float(charts.getX()) + (wide + gap) * float(w), float(charts.getY()), wide, float(charts.getHeight())).reduced(14, 0).withTrimmedTop(48).withTrimmedBottom(26); }
void CoachPage::chart(Graphics& g, int w) const
{
    const auto a = plot(w); const auto card = Rectangle<float>(a.getX() - 14, float(charts.getY()), a.getWidth() + 28, float(charts.getHeight())); recess(g, card, 3); static const char* const names[] { "Genau getroffen", "Streuung", "Geübt" };
    int at = hover; if (at < 0) for (int i = (int) data.size(); --i >= 0 && at < 0;) if (data[(size_t) i].notes > 0) at = i; const bool has = at >= 0 && data[(size_t) at].notes > 0; auto head = Rectangle<float>(a.getX(), card.getY() + 8, a.getWidth(), 32);
    write(g, T(names[w]), head.withHeight(16), 13.5f, 1, soft); write(g, at < 0 ? String() : dayName(data[(size_t) at].from, false), head.withTrimmedTop(16), 12, 0, soft); write(g, has ? wordOf(w, valueOf(w, data[(size_t) at])) : String("-"), head, 21, 2, has ? paper : soft, Justification::centredRight);
    float top = w == Tight ? 100.0f : w == Spread ? 20.0f : 10.0f; if (w != Tight) for (auto& b : data) while (b.notes > 0 && valueOf(w, b) > top) top *= top < 40 ? 2.0f : 1.5f; const auto y = [&](float v) { return a.getBottom() - a.getHeight() * v / top; };
    for (float f : { 0.5f, 1.0f }) { g.setColour(soft.withAlpha(0.14f)); g.fillRect(a.getX(), y(top * f), a.getWidth(), 1.0f); } g.setColour(soft.withAlpha(0.45f)); g.fillRect(a.getX(), a.getBottom(), a.getWidth(), 1.0f); if (a.getHeight() > 60) write(g, wordOf(w, top), { a.getX(), y(top) + 1, 70, 13 }, 10.5f, 0, soft.withAlpha(0.8f));
    const float step = a.getWidth() / float(data.size()), wide = jmin(20.0f, step - 4);
    for (size_t i = 0; i < data.size(); ++i)
    {
        const float x = a.getX() + step * (float(i) + 0.5f); if (data[i].notes > 0) { const float t = jmin(y(valueOf(w, data[i])), a.getBottom() - 2); Path q; q.addRoundedRectangle(x - wide / 2, t, wide, a.getBottom() - t, jmin(4.0f, (a.getBottom() - t) / 2), jmin(4.0f, (a.getBottom() - t) / 2), true, true, false, false); g.setColour((int) i == at ? glow : ember.withAlpha(0.85f)); g.fillPath(q); }
        const int every = byWeek ? 4 : 5, back = int(data.size() - 1 - i); if (back % every == 0) write(g, dayName(data[i].from, true), back == 0 ? Rectangle<float>(a.getRight() - 50, a.getBottom() + 5, 50, 14) : Rectangle<float>(x - 25, a.getBottom() + 5, 50, 14), 11, 0, soft, back == 0 ? Justification::centredRight : Justification::centred);
    }
}
void CoachPage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); const auto& c = p.coach; const auto& q = c.result(); write(g, T("Übungs-Coach"), { 26, 18, 500, 40 }, 24, 2, paper);
    const float all = float(jmax(0.0, c.deviceMs())) + c.value(coach::Coach::Adjust); write(g, c.deviceKnown() ? T("Latenz herausgerechnet:") + " " + String(all, 1) + " ms" : T("Latenz des Interfaces unbekannt"), { 530, 18, float(getWidth()) - 610, 40 }, 14, c.deviceKnown() ? 0 : 1, c.deviceKnown() ? soft : warn, Justification::centredRight);
    const auto b = Rectangle<float>(24, 62, float(getWidth()) - 48, 32); recess(g, b, 3); write(g, timingWords(c, false), b.reduced(12, 0), 14, 1, paper);
    const auto m = meter.toFloat(); timingScale(g, m, c, 80, 32); const float px = (m.getWidth() - 16) * 0.5f / 80; for (int ms : { -60, -40, -20, 0, 20, 40, 60 }) write(g, ms == 0 ? T("Klick") : String(std::abs(ms)), Rectangle<float>(60, 16).withCentre({ m.getCentreX() + float(ms) * px, m.getBottom() + 11 }), 12, ms == 0 ? 1 : 0, ms == 0 ? paper : soft, Justification::centred); write(g, T("davor"), { m.getX(), m.getBottom() + 3, 90, 16 }, 12, 1, soft); write(g, T("dahinter"), { m.getRight() - 90, m.getBottom() + 3, 90, 16 }, 12, 1, soft, Justification::centredRight);
    const bool has = q.used >= 4; const std::pair<const char*, String> t[] { { "Genau getroffen", has ? String(roundToInt(q.tight * 100)) + " %" : "-" }, { "Streuung", has ? U8("± ") + String(roundToInt(q.spread)) + " ms" : "-" }, { "Töne", q.notes > 0 ? String(q.notes) : "-" } }; const float w = float(tiles.getWidth()) / 3;
    for (int i = 0; i < 3; ++i) { const Rectangle<float> z(float(tiles.getX()) + w * float(i), float(tiles.getY()), w - 8, float(tiles.getHeight())); write(g, T(t[i].first), z.withHeight(18), 13, 1, soft); write(g, t[i].second, z.withTrimmedTop(18).withHeight(38), 27, 2, i < 2 && ! has ? soft : paper); if (tiles.getHeight() > 70) write(g, i == 0 ? T("höchstens 20 ms daneben") : i == 1 ? T("kleiner = gleichmäßiger") : has ? coach::rasterName(q.raster, q.unit) : String(), z.withTrimmedTop(58).withHeight(18), 11, 0, soft); }
    const float y = float(days.getY()); write(g, T("Fortschritt"), { 26, y, 180, 30 }, 19, 2, paper); bool any = false; for (auto& d : data) any = any || d.notes > 0; write(g, any ? summary() : String(), { 210, y, float(days.getX()) - 224, 30 }, 13.5f, 0, soft);
    if (any) { for (int i = 0; i < NumCharts; ++i) chart(g, i); return; }
    recess(g, charts.toFloat(), 3); write(g, ! c.saves() && c.keeping() && p.wrapperType != AudioProcessor::wrapperType_Standalone ? T("Im Plugin merkt sich der Coach nichts, weil er die Latenz der DAW nicht kennt. Üb dafür in der Glutkern-App.") : range > 0 ? T("In diesem Tempo gibt es hier noch keinen Durchgang.") : T("Noch kein Durchgang. Ab 16 Tönen zum Klick erscheint hier dein Fortschritt."), charts.toFloat().reduced(16, 0), 15, 0, soft, Justification::centred);
}
} // namespace ui
