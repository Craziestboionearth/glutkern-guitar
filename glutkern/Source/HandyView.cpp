#include "HandyView.h"
using namespace juce;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }
static void wrap(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c) { g.setColour(c); g.setFont(text(h, w)); g.drawFittedText(s, r.toNearestInt(), Justification::topLeft, 4, 1.0f); }

HandyView::HandyView(GlutkernProcessor& pr) : p(pr)
{
    for (auto* b : { &close, &power, &forget, &take }) addAndMakeVisible(b); close.quiet = true; close.onClick = [this] { shut(); }; power.lamp = true; setWantsKeyboardFocus(true);
    power.onClick = [this] { p.handy.enable(! Handy::enabled()); count = 0; waited = 0; tick(); }; forget.onClick = [this] { p.handy.server.forgetAll(); count = 0; tick(); }; take.onClick = [this] { p.handy.takeOver(); };
}
void HandyView::open() { count = waited = 0; setVisible(true); toFront(true); grabKeyboardFocus(); tick(); }
void HandyView::shut() { setVisible(false); }
bool HandyView::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { shut(); return true; } return false; }
void HandyView::resized() { auto r = getLocalBounds().reduced(24, 18); close.setBounds(r.removeFromTop(40).removeFromRight(36)); power.setBounds(26, 128, 250, 38); take.setBounds(26, 236, 170, 36); forget.setBounds(26, getHeight() - 56, 200, 36); }
void HandyView::tick()
{
    if (! isVisible() || count++ % 6 != 0) return; auto& s = p.handy.server; if (count % 60 == 1) { on = Handy::enabled(); address = HandyServer::addresses(); }
    state = s.state; if (state == HandyServer::Ready && s.pairingCode().isEmpty()) s.openPairing(); waited = state == HandyServer::Busy ? waited + 1 : 0;
    code = state == HandyServer::Ready ? s.pairingCode() : String(); devices = s.devices(); String k = code + address.joinIntoString(",") + String(state) + String(int(on)) + String(int(waited > 10)); const auto now = Time::currentTimeMillis(); for (auto& d : devices) k << "|" << d.name << int(now - d.seen < 12000);
    if (k == key) return; key = k; qr = code.isNotEmpty() && ! address.isEmpty() ? std::make_unique<Qr>((p.handy.url(address[0]) + "/#k=" + code).toStdString()) : nullptr;
    power.setButtonText(on ? "Fernbedienung ausschalten" : "Fernbedienung einschalten"); power.look(on); take.setVisible(on && waited > 10); forget.setVisible(! devices.empty() && state == HandyServer::Ready); repaint();
}
void HandyView::paint(Graphics& g)
{
    const auto all = getLocalBounds().toFloat(); plate(g, all, 0); put(g, T("Handy-Fernbedienung"), { 26, 18, 500, 40 }, 24, 2, paper);
    const float mid = 500; wrap(g, T("Steuere Presets, Szenen und Looper im Browser deines Handys.") + " " + T("Handy und Mac müssen im selben WLAN sein."), { 26, 70, mid - 60, 52 }, 15, 0, soft);
    if (on && waited > 10) wrap(g, T("Ein anderes Glutkern-Fenster nutzt die Fernbedienung gerade."), { 26, 186, mid - 60, 44 }, 15, 1, glow);
    if (state == HandyServer::Ready)
    {
        put(g, T("Gekoppelte Handys"), { 26, 186, mid - 60, 24 }, 14, 2, glow); const auto now = Time::currentTimeMillis(); float y = 214; if (devices.empty()) put(g, T("Noch keins"), { 26, y, mid - 60, 24 }, 15, 0, soft);
        for (auto& d : devices) { if (y > float(getHeight()) - 90) break; const bool here = now - d.seen < 12000; lampDot(g, { 33, y + 12 }, 3.2f, here); put(g, d.name + (here ? "  " + T("verbunden") : String()), { 48, y, mid - 90, 24 }, 15, here ? 1 : 0, here ? paper : soft); y += 26; }
    }
    auto box = Rectangle<float>(mid, 70, all.getWidth() - mid - 26, all.getHeight() - 94); recess(g, box, 5); auto r = box.reduced(24);
    if (qr == nullptr || ! qr->ok) { wrap(g, ! on ? T("Schalte die Fernbedienung ein, dann erscheint hier der Code zum Koppeln.") : address.isEmpty() ? T("Dieser Mac ist mit keinem WLAN oder Netzwerk verbunden.") : String(), r, 16, 0, soft); return; }
    const float side = jmin(r.getHeight(), 330.0f); auto q = r.removeFromLeft(side).withSizeKeepingCentre(side, side); g.setColour(Colours::white); g.fillRoundedRectangle(q, 4); const float m = side / float(Qr::N + 8); g.setColour(Colours::black); RectangleList<float> dots; for (int y = 0; y < Qr::N; ++y) for (int x = 0; x < Qr::N; ++x) if (qr->at(x, y)) dots.addWithoutMerging({ q.getX() + float(x + 4) * m, q.getY() + float(y + 4) * m, m + 0.3f, m + 0.3f }); Path dark; dark.setUsingNonZeroWinding(true); for (auto& d : dots) dark.addRectangle(d); g.fillPath(dark);
    r.removeFromLeft(26); r = r.withTop(q.getY()); wrap(g, T("Scanne den Code mit der Handykamera."), r.removeFromTop(50), 17, 1, paper); wrap(g, T("Oder öffne diese Adresse im Handy-Browser und tippe den Code ein:"), r.removeFromTop(62), 15, 0, soft);
    put(g, p.handy.url(address[0]).fromFirstOccurrenceOf("//", false, false), r.removeFromTop(30), 19, 1, paper); put(g, code.substring(0, 3) + " " + code.substring(3), r.removeFromTop(56), 40, 2, glow); r.removeFromTop(8);
    wrap(g, T("Nur gekoppelte Handys können steuern. Neue koppeln geht nur, solange dieses Fenster offen ist."), r, 14, 0, soft);
}
}
