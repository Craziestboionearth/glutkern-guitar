// Mund vor der Kamera: Ablauf, Anlernen und Glaettung. Die Erkennung selbst steht in Kamera.mm.
#include "PluginProcessor.h"
#include "Mund.h"
using namespace juce;

namespace mund
{
static constexpr int64 Ready = 1'300'000'000, Hold = 900'000'000;      // je Anlernschritt: Zeit zum Formen, dann messen

float Ruhig::step(float in, float dt, float lead)
{
    if (! live) { live = true; x = last = in; v = 0; return in; }
    dt = jlimit(0.004f, 0.2f, dt); const auto k = [dt](float hz) { const float r = MathConstants<float>::twoPi * hz * dt; return r / (r + 1); };
    v += ((in - last) / dt - v) * k(6); last = in; x += (in - x) * k(2.5f + 9.0f * std::abs(v)); const float run = jmax(0.0f, std::abs(v) - 0.9f); return x + (v > 0 ? run : -run) * lead;      // ruhig gehalten: nur glaetten
}
String Anlage::text() const { String s; for (float f : { shut, open, round, rest, spread }) s << String(f, 4) << " "; return s.trim(); }
Anlage Anlage::from(const String& s)
{
    Anlage x; const auto a = StringArray::fromTokens(s, " ", ""); if (a.size() != 5) return x; float f[5]; for (int i = 0; i < 5; ++i) { f[i] = a[i].getFloatValue(); if (! std::isfinite(f[i])) return x; }
    if (f[1] < f[0] + 0.05f || f[3] < f[2] + 0.02f || f[4] < f[3] + 0.02f) return x; x.shut = f[0]; x.open = f[1]; x.round = f[2]; x.rest = f[3]; x.spread = f[4]; x.own = true; return x;
}
void Anlage::map(float h, float w, float& o, float& wd) const { o = jlimit(0.0f, 1.0f, (h - shut) / (open - shut)); wd = w < rest ? 0.5f * jlimit(0.0f, 1.0f, (w - round) / (rest - round)) : 0.5f + 0.5f * jlimit(0.0f, 1.0f, (w - rest) / (spread - rest)); }

Auge::Auge() : clock([] { return video::hostNow(); }) { fit = Anlage::from(settings::get("mund_form")); }
Auge::~Auge() { *alive = false; stop(); }
std::vector<kamera::Geraet> Auge::cameras() const { auto* s = kamera::system(); return s ? s->geraete() : std::vector<kamera::Geraet>(); }
Image Auge::picture(std::vector<Point<float>>& l) const { const std::lock_guard<std::mutex> g(m); l = lip; return preview; }
float Auge::left() const { return at < Shut || at > Uu ? 0.0f : jlimit(0.0f, 1.0f, 1 - float(clock() - since) / float(Ready + Hold)); }
void Auge::want(bool w) { if (w == on) return; on = w; trouble = None; at = Idle; if (on) start(); else stop(); }
void Auge::start()
{
    auto* s = kamera::system(); if (! on || ! s) return; stop();
    { const std::lock_guard<std::mutex> g(eye); if (! face) face = s->gesicht(); if (! face) { trouble = Unable; return; } } if (shared) return;
    switch (s->freigabe())
    {
        case kamera::Freigabe::Offen: if (! waiting.exchange(true)) s->fragen([this, a = alive] { MessageManager::callAsync([this, a] { if (*a) { waiting = false; start(); } }); }); return;
        case kamera::Freigabe::Nein: trouble = Denied; return; case kamera::Freigabe::Gesperrt: trouble = Restricted; return; case kamera::Freigabe::Ja: break;
    }
    trouble = None; gone = false; cam = s->schnell(settings::get("video_kamera").toStdString(), *this); if (! cam) trouble = NoCamera;
}
void Auge::stop() { cam.reset(); form.seen = false; serial = 0; { const std::lock_guard<std::mutex> g(eye); a.reset(); b.reset(); lastNs = faceNs = 0; } const std::lock_guard<std::mutex> g(m); preview = {}; lip.clear(); }
void Auge::lend(bool s) { if (shared == s) return; shared = s; if (on) { trouble = None; start(); } }
void Auge::reread() { { const std::lock_guard<std::mutex> g(m); fit = Anlage::from(settings::get("mund_form")); } if (on && ! shared) start(); }
void Auge::choose(const String& id) { settings::set("video_kamera", id); if (on && ! shared) start(); }
void Auge::learn() { if (! on || ! form.seen) return; at = Shut; since = clock(); const std::lock_guard<std::mutex> g(m); heard.clear(); }
void Auge::forget() { at = Idle; settings::set("mund_form", {}); const std::lock_guard<std::mutex> g(m); fit = {}; }
void Auge::tick()
{
    if (! on) return; ++ticks; if (gone.exchange(false) && cam) { stop(); trouble = CameraLost; }
    if (form.seen && clock() - lastNsSeen() > 500'000'000) form.seen = false;      // die Kamera ist stehen geblieben
    if (ticks % 100 == 0 && ! cam && ! shared && ! waiting && trouble != None && trouble != Unable) { auto* s = kamera::system(); if (s->freigabe() == kamera::Freigabe::Ja && ! s->geraete().empty()) start(); }      // wieder angesteckt oder erlaubt
    const int64 t = clock() - since; if (at >= Shut && at <= Uu && t > Ready + Hold)
    {
        std::vector<std::pair<float, float>> h; { const std::lock_guard<std::mutex> g(m); h.swap(heard); } if (h.size() < 5) { at = Failed; since = clock(); return; }
        const auto mid = [&](auto f) { std::vector<float> v; for (auto& q : h) v.push_back(f(q)); std::nth_element(v.begin(), v.begin() + (long) v.size() / 2, v.end()); return v[v.size() / 2]; }; got[at][0] = mid([](auto& q) { return q.first; }); got[at][1] = mid([](auto& q) { return q.second; });
        if (at == Uu) finish(); else at = Step(int(at.load()) + 1); since = clock();
    }
    else if ((at == Done || at == Failed) && t > 4'000'000'000) at = Idle;
}
void Auge::finish()
{
    Anlage n; n.shut = got[Shut][0] + 0.02f; n.open = got[Shut][0] + 0.88f * (got[Aa][0] - got[Shut][0]); n.round = got[Uu][1] + 0.06f * (got[Ii][1] - got[Uu][1]); n.spread = got[Ii][1] - 0.06f * (got[Ii][1] - got[Uu][1]); const float gap = n.spread - n.round; n.rest = jlimit(n.round + 0.3f * gap, n.spread - 0.25f * gap, got[Shut][1]);
    const auto good = Anlage::from(n.text()); if (! good.own || got[Aa][0] - got[Shut][0] < 0.10f || gap < 0.07f) { at = Failed; return; } { const std::lock_guard<std::mutex> g(m); fit = good; } settings::set("mund_form", good.text()); at = Done;
}

// Kamera-Thread
void Auge::verloren(const std::string&) { if (! shared) gone = true; }
void Auge::bild(kamera::Bild p, int64_t ns)
{
    const std::lock_guard<std::mutex> e(eye); if (! face) return; kamera::Mundform f; const bool there = face->sieh(p, f); const float dt = lastNs ? float(ns - lastNs) * 1e-9f : 0.033f; lastNs = ns; seenAt = clock();
    if (there)
    {
        faceNs = ns; Anlage now; { const std::lock_guard<std::mutex> g(m); now = fit; if (at >= Shut && at <= Uu && clock() - since > Ready) heard.emplace_back(f.hoch, f.breit); } float o, w; now.map(f.hoch, f.breit, o, w);
        form.open = jlimit(0.0f, 1.0f, a.step(o, dt, 0.022f)); form.wide = jlimit(0.0f, 1.0f, b.step(w, dt, 0.022f)); form.seen = true;
    }
    else if (ns - faceNs > 350'000'000) { form.seen = false; a.reset(); b.reset(); }      // kurz verdeckt: der Mund bleibt stehen
    Image i; const int n = serial; if (n % 2 == 0) { const int w = 320, h = jlimit(1, 640, roundToInt(320.0 * p.height() / jmax(1, p.width()))); i = Image(Image::ARGB, w, h, false, SoftwareImageType()); Image::BitmapData d(i, Image::BitmapData::writeOnly); if (! kamera::system()->verkleinern(p, d.data, w, h, d.lineStride)) i = {}; }
    { const std::lock_guard<std::mutex> g(m); if (i.isValid()) preview = i; lip.clear(); if (there) for (auto& q : f.lippen) lip.push_back({ q.first, q.second }); } const float late = float(clock() - ns) * 1e-6f; if (late > 0 && late < 1000) ms = ms + (late - ms) * (n ? 0.1f : 1.0f); serial = n + 1;
}
}
