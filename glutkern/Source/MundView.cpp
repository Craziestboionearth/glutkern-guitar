#include "MundView.h"
using namespace juce;
using namespace gk;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }

MouthView::MouthView(GlutkernProcessor& pr) : p(pr)
{
    for (auto* b : { &learn, &more }) addChildComponent(b); learn.setTooltip(T("Vier Mundformen zeigen, dann passt die Erkennung genau zu dir")); more.setTooltip(T("Kamera wählen"));
    learn.onClick = [this] { if (p.mouth) { if (p.mouth->problem() == mund::Auge::Denied) { if (auto* s = kamera::system()) s->einstellungen(); } else p.mouth->learn(); } }; more.onClick = more.menu = [this] { menu(); };
}
int MouthView::mode() const { return slot >= 0 && p.chain().slot[slot].type == TTalk ? roundToInt(info(TTalk).k[1].value(p.valueNow(knobOf(slot, 1)))) : -1; }
bool MouthView::uses(int m, int k) { const bool self = m == Talk::Voice || m == Talk::Cam; return k == 0 ? ! self : k == 2 ? ! self && m != Talk::Pedal && m != Talk::Level : true; }
void MouthView::show(int s) { slot = s; last = -2; setVisible(mode() >= 0); tick(); }
void MouthView::menu()
{
    if (! p.mouth) return; const auto l = p.mouth->cameras(); const auto now = settings::get("video_kamera"); bool any = false; for (auto& c : l) any = any || String(c.id) == now; PopupMenu m; m.addSectionHeader(T("Kamera")); for (size_t i = 0; i < l.size(); ++i) m.addItem(int(i) + 1, String::fromUTF8(l[i].name.c_str()), true, any ? String(l[i].id) == now : i == 0);
    if (l.empty()) m.addItem(-1, T("Keine Kamera gefunden"), false); m.addSeparator(); m.addItem(1000, T("Angelerntes vergessen"), p.mouth->learned());
    Component::SafePointer<MouthView> s(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(more), [s, l](int r) { if (! s || ! s->p.mouth) return; if (r == 1000) s->p.mouth->forget(); else if (r > 0 && r <= (int) l.size()) s->p.mouth->choose(String(l[size_t(r - 1)].id)); });
}
String MouthView::line(bool& bad) const
{
    using A = mund::Auge; bad = false; const int m = mode();
    switch (m)
    {
        case Talk::Pedal: return T("Der Regler Mund formt das Wort. Rechtsklick darauf legt ihn auf ein Expression-Pedal.");
        case Talk::Note: return T("Jeder Anschlag spricht das Wort. Folgen gehen mit jedem Ton eine Silbe weiter.");
        case Talk::Level: return T("Kräftig spielen öffnet den Mund, leise spielen schließt ihn.");
        case Talk::Beat: return T("Spricht im Songtempo und rastet auf deinen Anschlag ein. Die Wortlänge bestimmt den Takt.");
        case Talk::Voice: return T("Sprich oder sing leise ins Mikrofon am zweiten Eingang, die Gitarre übernimmt deine Worte.");
        default: break;
    }
    if (! p.mouth) return T("Die Kamera gibt es nur in der App, nicht im Plugin. Hier spricht jeder Anschlag das Wort."); const auto& e = *p.mouth;
    switch (e.step()) { case A::Shut: return T("Mund locker schließen"); case A::Aa: return T("Weit auf: Aaa"); case A::Ii: return T("Breit ziehen: Iii"); case A::Uu: return T("Spitz machen: Uuu"); case A::Done: return T("Gelernt"); case A::Failed: bad = true; return T("Hat nicht geklappt. Schau in die Kamera und übertreib ruhig."); default: break; }
    switch (e.problem()) { case A::Denied: bad = true; return T("Glutkern darf die Kamera nicht benutzen."); case A::Restricted: bad = true; return T("Die Kamera ist auf diesem Mac gesperrt."); case A::NoCamera: bad = true; return T("Keine Kamera gefunden"); case A::CameraLost: bad = true; return T("Die Verbindung zur Kamera ist weg."); case A::Unable: bad = true; return T("Die Mund-Erkennung startet nicht."); default: break; }
    if (e.asking()) return T("macOS fragt gerade, ob Glutkern die Kamera benutzen darf."); if (! e.running() || e.pictures() == 0) return T("Kamera startet …"); if (! e.hasFace()) { bad = true; return T("Kein Gesicht im Bild: jeder Anschlag spricht das Wort."); }
    return T("Bild") + " " + String(roundToInt(e.delay())) + " ms " + T("alt");
}
void MouthView::tick()
{
    if (! isVisible()) return; const int m = mode(); if (m < 0) { setVisible(false); return; } const bool cam = m == Talk::Cam && p.mouth != nullptr; if (m != last) { last = m; learn.setVisible(cam); more.setVisible(cam); resized(); repaint(); }
    if (cam) { const bool no = p.mouth->problem() == mund::Auge::Denied; learn.setButtonText(no ? T("Erlauben …") : T("Anlernen")); learn.setEnabled(no || p.mouth->hasFace()); learn.look(p.mouth->learned() || (p.mouth->step() >= mund::Auge::Shut && p.mouth->step() <= mund::Auge::Uu)); }
    bool bad; const auto s = line(bad); const int n = cam ? p.mouth->pictures() : 0; if (s != said || n != seen) { said = s; seen = n; repaint(); }
}
void MouthView::resized() { auto r = getLocalBounds(); if (learn.isVisible()) { auto b = r.removeFromBottom(24); more.setBounds(b.removeFromRight(30)); b.removeFromRight(4); learn.setBounds(b); r.removeFromBottom(4); } area = r; }
void MouthView::paint(Graphics& g)
{
    bool bad; const auto s = line(bad); const auto r = area.toFloat(); const auto col = bad ? warn : soft; const bool cam = last == Talk::Cam && p.mouth != nullptr;
    if (! cam) { g.setColour(col); g.setFont(text(12.5f)); g.drawFittedText(s, area.reduced(4, 6), Justification::centred, 7, 0.9f); return; }
    std::vector<Point<float>> lips; const auto im = p.mouth->picture(lips); const int st = p.mouth->step(); const bool teach = st >= mund::Auge::Shut && st <= mund::Auge::Uu; recess(g, r, 4); const auto in = r.reduced(3);
    if (im.isValid())
    {
        // gespiegelt wie im Spiegel, auf das Gesicht gezoomt
        Graphics::ScopedSaveState ss(g); Path clip; clip.addRoundedRectangle(in, 3); g.reduceClipRegion(clip); const float w = float(im.getWidth()), h = float(im.getHeight()); float z = jmax(in.getWidth() / w, in.getHeight() / h); Point<float> c(0.5f, 0.5f); if (! lips.empty()) { c = {}; for (auto& q : lips) c += q / float(lips.size()); c.y -= 0.06f; z *= 1.5f; }
        const float hx = in.getWidth() / (2 * z * w), hy = in.getHeight() / (2 * z * h); c = { jlimit(jmin(hx, 0.5f), jmax(1 - hx, 0.5f), c.x), jlimit(jmin(hy, 0.5f), jmax(1 - hy, 0.5f), c.y) }; const auto t = AffineTransform::translation(-c.x * w, -c.y * h).scaled(-z, z).translated(in.getCentreX(), in.getCentreY());
        g.setOpacity(teach ? 0.45f : 0.85f); g.drawImageTransformed(im, t); if (lips.size() > 2) { Path q; for (size_t i = 0; i < lips.size(); ++i) { const auto a = Point<float>(lips[i].x * w, lips[i].y * h).transformedBy(t); if (i) q.lineTo(a); else q.startNewSubPath(a); } q.closeSubPath(); g.setColour(ember); g.strokePath(q, PathStrokeType(2, PathStrokeType::curved)); }
        if (! teach) { g.setColour(Colours::black.withAlpha(0.6f)); g.fillRect(in.withTop(in.getBottom() - (bad || st == mund::Auge::Failed ? 32.0f : 17.0f))); }
    }
    const auto low = in.withTop(in.getBottom() - (bad ? 32.0f : 17.0f)).reduced(5, 0);
    if (teach) { g.setColour(paper); g.setFont(text(16, 2)); g.drawFittedText(s, in.reduced(6).toNearestInt(), Justification::centred, 2, 0.8f); g.setColour(ember); g.fillRect(in.withTop(in.getBottom() - 4).withWidth(in.getWidth() * (1 - p.mouth->left()))); }
    else if (im.isValid()) { g.setColour(bad ? warn : paper); g.setFont(text(11.5f)); g.drawFittedText(s, low.toNearestInt(), Justification::centred, bad ? 2 : 1, 0.8f); }
    else { g.setColour(col); g.setFont(text(12.5f)); g.drawFittedText(s, in.reduced(6).toNearestInt(), Justification::centred, 4, 0.85f); }
}
} // namespace ui
