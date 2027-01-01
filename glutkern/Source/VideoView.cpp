#include "VideoView.h"
#include "RawView.h"
using namespace juce;
using video::Recorder;

namespace ui
{
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }

VideoPage::VideoPage(GlutkernProcessor& pr) : p(pr)
{
    for (auto* b : { &close, &rec, &camera, &less, &more }) addAndMakeVisible(b); for (auto* b : { &allow, &finder }) addChildComponent(b); close.quiet = true; close.onClick = [this] { setVisible(false); }; setWantsKeyboardFocus(true); if (! p.video) return;
    auto& v = *p.video; rec.lamp = true; rec.onClick = [this, &v] { v.toggle(); tick(); }; rec.menu = [this] { midiMenu(p, rec, action::VideoRecord); }; camera.onClick = camera.menu = [this] { cameraMenu(); }; allow.onClick = [] { if (auto* s = kamera::system()) s->einstellungen(); }; finder.onClick = [&v] { v.saved().revealToUser(); };
    less.onClick = [this, &v] { v.setOffset(v.offset() - 10); tick(); }; more.onClick = [this, &v] { v.setOffset(v.offset() + 10); tick(); }; for (auto* b : { &less, &more }) b->setTooltip(T("Falls Bild und Ton bei deiner Kamera nicht zusammenpassen: Plus zeigt das Bild später, Minus früher"));
}
void VideoPage::shut() { if (p.video) p.video->shut(); if (p.showLive) return; if (awake) Desktop::getInstance().setScreenSaverEnabled(true); awake = false; }
void VideoPage::visibilityChanged() { if (! p.video) return; if (isVisible()) { shown = -1; key.clear(); p.video->open(); tick(); } else shut(); }
bool VideoPage::keyPressed(const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { if (p.video && p.video->recording()) p.video->stop(); else setVisible(false); return true; }      // ein Druck beendet nur die Aufnahme, erst der naechste die Seite
    if (k == KeyPress::spaceKey) { rec.onClick(); return true; } return false;
}
PopupMenu VideoPage::cameraItems(std::vector<kamera::Geraet>& l) { PopupMenu m; l = p.video->cameras(); const auto now = p.video->chosen(); bool any = false; for (auto& c : l) any = any || String(c.id) == now; for (size_t i = 0; i < l.size(); ++i) m.addItem(int(i) + 1, String::fromUTF8(l[i].name.c_str()), true, any ? String(l[i].id) == now : i == 0); if (l.empty()) m.addItem(9999, T("Keine Kamera gefunden"), false); return m; }
void VideoPage::cameraMenu() { std::vector<kamera::Geraet> l; auto m = cameraItems(l); Component::SafePointer<VideoPage> s(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(camera), [s, l](int r) { if (s && r > 0 && r <= (int) l.size()) { s->p.video->choose(String(l[size_t(r - 1)].id)); s->key.clear(); s->count = 0; } }); }
std::pair<String, bool> VideoPage::note() const
{
    const auto& v = *p.video; const bool have = v.saved() != File(); const auto why = v.detail().isEmpty() ? String() : " " + v.detail();
    switch (v.problem())
    {
        case Recorder::Denied: return { T("Glutkern darf die Kamera nicht benutzen. Erlaube es in den Systemeinstellungen unter Datenschutz & Sicherheit, Kamera."), true }; case Recorder::Restricted: return { T("Die Kamera ist auf diesem Mac gesperrt, etwa durch die Bildschirmzeit oder eine Geräteverwaltung."), true };
        case Recorder::NoCamera: return { T("Keine Kamera gefunden. Schließ eine an oder nimm dein iPhone als Kamera."), true }; case Recorder::CameraLost: return { T("Die Verbindung zur Kamera ist weg.") + (have ? " " + T("Die Aufnahme bis dahin ist gesichert.") : why), true };
        case Recorder::NoPicture: return { T("Die Kamera liefert kein Bild.") + (have ? " " + T("Die Aufnahme bis dahin ist gesichert.") : String()), true }; case Recorder::DiskFull: return { T("Zu wenig Platz auf der Festplatte.") + (have ? " " + T("Die Aufnahme bis dahin ist gesichert.") : String()), true };
        case Recorder::CannotCreate: return { T("Das Video lässt sich nicht anlegen.") + why, true }; case Recorder::WriteFailed: return { T("Beim Schreiben ist etwas schiefgegangen.") + why, true }; case Recorder::None: break;
    }
    if (v.asking()) return { T("macOS fragt gerade, ob Glutkern die Kamera benutzen darf."), false }; if (v.starting()) return { T("Kamera startet …"), false }; if (v.finishing()) return { T("Wird fertig geschrieben …"), false };
    if (p.mouth && p.mouth->running()) return { T("Aufgenommen wird dein fertiger Sound, nicht das Mikrofon der Kamera. Die Kamera bleibt auch danach an, solange die Talkbox auf Kamera steht."), false };
    return { T("Aufgenommen wird dein fertiger Sound samt Drums und Backing-Track, nicht das Mikrofon der Kamera. Die Kamera ist nur an, solange diese Seite offen ist."), false };
}
void VideoPage::tick()
{
    if (! p.video) return; auto& v = *p.video;      // Bildschirm wach halten; die Live-Ansicht stellt ihn selbst zurueck, deshalb erst eine Runde nach ihr
    if (const bool want = v.recording() || (awake && (p.showLive || liveWas)); want != awake) { awake = want; Desktop::getInstance().setScreenSaverEnabled(! want); } liveWas = p.showLive; if (! isVisible()) return; v.tick(); const bool on = v.recording(), live = v.pictures() > 0; for (int c = 0; c < 2; ++c) level[c] = jmax(v.tap.peak(c), level[c] * 0.86f); repaint(meters); if (v.pictures() != shown) { shown = v.pictures(); repaint(picture); }
    if (count++ % 30 == 0 && ! on) { String n; for (auto& c : v.cameras()) if (n.isEmpty() || String(c.id) == v.chosen()) n = String::fromUTF8(c.name.c_str()); camera.setButtonText(n.isEmpty() ? T("Keine Kamera gefunden") : n); }
    rec.look(on); rec.setButtonText(on ? "Stopp" : "Aufnahme"); rec.setEnabled(on ? ! v.finishing() : live); camera.setEnabled(! on); allow.setVisible(v.problem() == Recorder::Denied); finder.setVisible(! on && v.saved().existsAsFile());
    const auto k = String(int(v.seconds())) + note().first + v.saved().getFileName() + String(int(on)) + String(int(live)) + String(v.offset()) + "," + String(v.dropped()); if (k != key) { key = k; repaint(); }
}
void VideoPage::resized()
{
    auto r = getLocalBounds().reduced(24, 18); close.setBounds(r.removeFromTop(40).removeFromRight(36)); r.removeFromTop(8); side = r.removeFromRight(300); r.removeFromRight(24); picture = r; auto s = side;
    s.removeFromTop(22); camera.setBounds(s.removeFromTop(34)); s.removeFromTop(16); clockArea = s.removeFromTop(58); s.removeFromTop(6); rec.setBounds(s.removeFromTop(48)); s.removeFromTop(18); meters = s.removeFromTop(48); s.removeFromTop(10);
    offsetArea = s.removeFromBottom(30); auto o = offsetArea; more.setBounds(o.removeFromRight(34)); o.removeFromRight(70); less.setBounds(o.removeFromRight(34)); s.removeFromBottom(12); auto f = s.removeFromBottom(92); savedArea = f.removeFromTop(50); f.removeFromTop(8); finder.setBounds(f.removeFromTop(34)); allow.setBounds(finder.getBounds()); s.removeFromBottom(8); noteArea = s;
}
void VideoPage::paint(Graphics& g)
{
    plate(g, getLocalBounds().toFloat(), 0); put(g, T("Video-Aufnahme"), { 26, 18, 500, 40 }, 24, 2, paper); const auto area = picture.toFloat(); recess(g, area, 5); if (! p.video) return; const auto& v = *p.video; const bool on = v.recording();
    if (const auto i = v.picture(); i.isValid()) { const auto in = area.reduced(8); const auto to = RectanglePlacement(RectanglePlacement::centred).appliedTo(i.getBounds().toFloat(), in); g.setImageResamplingQuality(Graphics::mediumResamplingQuality); g.drawImage(i, to); if (v.rolling()) lampDot(g, { to.getX() + 20, to.getY() + 20 }, 6, true); }
    else put(g, v.asking() || v.starting() ? T("Kamera startet …") : T("Kein Bild"), area, 16, 0, soft, Justification::centred);
    put(g, T("Kamera"), side.toFloat().withHeight(18), 12, 1, soft); put(g, clockText(v.seconds()), clockArea.toFloat(), 46, 2, on ? glow : v.seconds() > 0 ? paper : soft, Justification::centred);
    auto q = meters.toFloat(); put(g, T("Ton im Video"), q.removeFromTop(20), 12, 1, soft); for (int c = 0; c < 2; ++c) { const auto b = q.removeFromTop(6); q.removeFromTop(5); const float l = jlimit(0.0f, 1.0f, (Decibels::gainToDecibels(level[c] + 1e-6f) + 60) / 60); g.setColour(night); g.fillRoundedRectangle(b, 2); g.setColour(l > 0.995f ? Colour(0xffff3b2a) : l > 0.8f ? glow : Colour(0xff7fc79a)); g.fillRoundedRectangle(b.withWidth(b.getWidth() * l), 2); }
    const auto [n, bad] = note(); g.setColour(bad ? warn : soft); g.setFont(text(15, 0)); g.drawFittedText(n, noteArea, Justification::topLeft, 7, 1.0f);
    if (finder.isVisible()) { auto s = savedArea.toFloat(); put(g, T("Gesichert") + (v.dropped() > 0 ? ", " + T("ausgelassene Bilder:") + " " + String(v.dropped()) : String()), s.removeFromTop(18), 12, 1, soft); g.setColour(paper); g.setFont(text(14, 1)); g.drawFittedText(v.saved().getFileName(), s.toNearestInt(), Justification::topLeft, 2, 0.8f); }
    auto o = offsetArea.toFloat(); put(g, T("Bild-Versatz"), o.withTrimmedRight(142), 13, 1, soft); put(g, (v.offset() > 0 ? "+" : "") + String(v.offset()) + " ms", { float(less.getRight()), o.getY(), float(more.getX() - less.getRight()), o.getHeight() }, 13, 1, paper, Justification::centred);
}
}
