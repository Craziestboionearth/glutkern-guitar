#include "MundView.h"
#include <map>
#include "PluginEditor.h"
#include "UebungView.h"
#include "RawView.h"
#include "RueckView.h"
#include "VerlaufView.h"
#include "T3kView.h"
#include "LoopMore.h"
#include "SetView.h"
#include "LiveView.h"
#include "SongView.h"
#include "HandyView.h"
#include "TonView.h"
#include "GitarreView.h"
#include "BoostView.h"
#include "AuftrittView.h"
#include "StimmungView.h"
#include "MidiAusView.h"
#include "Ausgang.h"
#include "BewegungView.h"
#include "GriffbrettView.h"
#include "SicherView.h"
#include "BoardView.h"
#include "FinderView.h"
#include "VideoView.h"
using namespace juce;
using namespace gk;

namespace ui
{
#if JUCE_WINDOWS      // Bahnschrift ist die DIN von Windows
Font text(float h, int w) { return w == 0 ? Font(FontOptions("Segoe UI", h * 1.04f, Font::plain)) : Font(FontOptions("Bahnschrift", h * (w == 2 ? 1.08f : 1.04f), Font::bold)); }
static Font narrow(float h) { return Font(FontOptions("Bahnschrift", h, Font::plain).withStyle("Bold Condensed")); }
#else
Font text(float h, int w) { return w == 0 ? Font(FontOptions("Helvetica Neue", h * 0.97f, Font::plain).withStyle("Medium")) : Font(FontOptions("DIN Alternate", h * (w == 2 ? 1.08f : 1.04f), Font::plain).withStyle("Bold")); }
static Font narrow(float h) { return Font(FontOptions("DIN Condensed", h, Font::plain).withStyle("Bold")); }
#endif
Colour colourOf(int c) { static const uint32 v[] { 0xff6f9aa8, 0xffd3822b, 0xffa8402f, 0xffb0905f, 0xffd6b955, 0xff7f6cae, 0xffbd6078, 0xff378a7c }; return Colour(v[jlimit(0, 7, c)]); }
static String nm(int t) { return T(info(t).name); }
static int voiceKnob(int t) { return t == TTube ? 6 : t == TCab ? 0 : -1; }   // Roehrenamp und Box heissen wie ihr Klang
static int listVoice(int t) { return t == TDrive ? 3 : t == TDist ? 5 : t == TFuzz ? 4 : t == TTalk ? 6 : t == THarm ? 1 : t == TSynth || t == TGlitch || t == TSlice || t == TFilt ? 0 : voiceKnob(t); }   // Klangwahl steht in der Liste rechts statt an einem Regler
int voiceOf(int t) { return listVoice(t); }
static String caption(GlutkernProcessor& p, int s) { const int t = p.chain().slot[s].type, k = listVoice(t); const auto f = p.blockFile(s); return f != File() ? library::prettyName(f) : k < 0 ? String() : (t == THarm ? info(t).k[0].text(p.valueNow(knobOf(s, 0))) + " " : t == TTalk || t == TGlitch || t == TSlice || t == TFilt ? nm(t) + " " : t == TCab ? T("Box ") : "") + info(t).k[(size_t) k].text(p.valueNow(knobOf(s, k))); }
static String voiced(GlutkernProcessor& p, int s) { const int t = p.chain().slot[s].type, k = voiceKnob(t); return k < 0 ? nm(t) : (t == TCab ? T("Box ") : "") + info(t).k[(size_t) k].text(p.valueNow(knobOf(s, k))); }
static void put(Graphics& g, const String& s, Rectangle<float> r, float h, int w, Colour c, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(text(h, w)); g.drawText(s, r, j, true); }

// Hammerschlaglack: viele flache Dellen, von oben links beleuchtet. Einmal gerechnet, dann gekachelt.
static const Image& hammer()
{
    static const Image im = [] {
        const int n = 220, m = 330; Random rn(11); std::vector<Point<float>> q; for (int i = 0; i < m; ++i) q.push_back({ rn.nextFloat() * n, rn.nextFloat() * n }); std::vector<float> z((size_t) (n * n));
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) { float a = 1e9f, b = 1e9f; for (auto& o : q) { float dx = std::abs(o.x - float(x)), dy = std::abs(o.y - float(y)); dx = jmin(dx, n - dx); dy = jmin(dy, n - dy); const float d = dx * dx + dy * dy * 1.25f; if (d < a) { b = a; a = d; } else if (d < b) b = d; } z[(size_t) (y * n + x)] = jmin(1.0f, (std::sqrt(b) - std::sqrt(a)) / 6.5f); }
        for (int k = 0; k < 2; ++k) { auto c = z; for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) { float v = 0; for (int j = -1; j < 2; ++j) for (int i = -1; i < 2; ++i) v += c[(size_t) (((y + j + n) % n) * n + (x + i + n) % n)]; z[(size_t) (y * n + x)] = v / 9; } }
        Image t(Image::ARGB, n, n, true); for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) { const auto at = [&](int i, int j) { return z[(size_t) (((j + n) % n) * n + (i + n) % n)]; }; const float l = (at(x + 1, y) - at(x - 1, y)) * 0.5f + (at(x, y + 1) - at(x, y - 1)); t.setPixelAt(x, y, (l > 0 ? Colours::white : Colours::black).withAlpha(jlimit(0.0f, 0.24f, std::abs(l) * (l > 0 ? 0.30f : 0.36f)))); } return t; }();
    return im;
}
static const Image& felt()
{
    static const Image im = [] { const int n = 160; Random rn(5); Image t(Image::ARGB, n, n, true); for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) { const float v = rn.nextFloat() - 0.5f; t.setPixelAt(x, y, (v > 0 ? Colours::white : Colours::black).withAlpha(std::abs(v) * 0.13f)); } return t; }(); return im;
}
static void tex(Graphics& g, const Image& im, const Path& q, float scale = 0.5f, float alpha = 1) { FillType f(im, AffineTransform::scale(scale)); f.setOpacity(alpha); g.setFillType(f); g.fillPath(q); g.setOpacity(1); }
void plate(Graphics& g, Rectangle<float> r, float rad)
{
    // Lack bleibt Hammerschlag, aber nur als Hauch: Schrift und Regler liegen auf einer ruhigen Flaeche.
    // Ganze Seiten liegen im Fenster bei (18, 66) und setzen Verlauf und Koernung des Gehaeuses fort, damit keine Kante entsteht.
    const bool page = rad <= 0 && r.getHeight() < float(GlutkernEditor::H) && r.getWidth() > float(GlutkernEditor::W) * 0.9f; const auto w = page ? Rectangle<float>(-18, -66, float(GlutkernEditor::W), float(GlutkernEditor::H)) : r;
    Path q; q.addRoundedRectangle(r, rad); g.setGradientFill(ColourGradient(panel.brighter(0.07f), 0, w.getY(), panel.darker(0.24f), 0, w.getBottom(), false)); g.fillPath(q); { FillType f(hammer(), AffineTransform::scale(0.27f).translated(w.getX(), w.getY())); f.setOpacity(0.17f); g.setFillType(f); g.fillPath(q); g.setOpacity(1); }
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.055f), w.getCentreX(), w.getY(), Colours::white.withAlpha(0.0f), w.getCentreX(), w.getY() + jmax(w.getWidth() * 0.55f, 1.0f), true)); g.fillPath(q); tex(g, felt(), q, 0.5f, 0.30f);   // feines Korn, sonst zeigt der Verlauf Stufen
}
void recess(Graphics& g, Rectangle<float> r, float rad)
{
    if (rad >= 3) rad += 2; g.setColour(Colours::white.withAlpha(0.09f)); g.fillRoundedRectangle(r.translated(0, 1), rad); g.setColour(night); g.fillRoundedRectangle(r, rad); g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.38f), 0, r.getY(), Colours::black.withAlpha(0.0f), 0, r.getY() + jmin(10.0f, r.getHeight() * 0.5f), false)); g.fillRoundedRectangle(r, rad);
}
void strand(Graphics& g, const Path& q, float w, float alpha)
{
    const auto st = [&](float k) { return PathStrokeType(w * k, PathStrokeType::curved, PathStrokeType::rounded); };
    for (const auto& [k, a] : { std::pair<float, float> { 5.2f, 0.07f }, { 3.6f, 0.11f }, { 2.3f, 0.20f } }) { g.setColour(ember.withAlpha(a * alpha)); g.strokePath(q, st(k)); } g.setColour(Colour(0xffff8f3f).withAlpha(alpha)); g.strokePath(q, st(1)); g.setColour(Colour(0xffffe2b0).withAlpha(alpha)); g.strokePath(q, st(0.45f));
}
void glass(Graphics& g, Rectangle<float> r, float rad)
{
    g.setColour(Colours::white.withAlpha(0.2f)); g.fillRoundedRectangle(r.translated(0, 1), rad + 1); g.setColour(Colour(0xff12100c)); g.fillRoundedRectangle(r, rad + 1); auto i = r.reduced(2);
    ColourGradient k(Colour(0xfffff3cf), i.getCentreX(), i.getBottom() + i.getHeight() * 0.1f, Colour(0xffd8b878), i.getX(), i.getY(), true); g.setGradientFill(k); g.fillRoundedRectangle(i, rad); g.setGradientFill(ColourGradient(Colour(0xff50300c).withAlpha(0.34f), 0, i.getY(), Colour(0x0050300c), 0, i.getY() + jmin(12.0f, i.getHeight() * 0.35f), false)); g.fillRoundedRectangle(i, rad);
}
static void screw(Graphics& g, Point<float> c, float r, float a)
{
    const auto b = Rectangle<float>(r * 2, r * 2).withCentre(c); g.setColour(Colours::black.withAlpha(0.4f)); g.fillEllipse(b.expanded(1).translated(0, 0.6f)); g.setGradientFill(ColourGradient(Colour(0xffd3d6cf), c.x, b.getY(), Colour(0xff7b827c), c.x, b.getBottom(), false)); g.fillEllipse(b); g.setColour(Colour(0xff363c39)); g.drawLine({ c.getPointOnCircumference(r * 0.86f, a), c.getPointOnCircumference(r * 0.86f, a + MathConstants<float>::pi) }, r * 0.3f);
}
void lampDot(Graphics& g, Point<float> c, float r, bool on, Colour col)
{
    if (on) { g.setGradientFill(ColourGradient(col.withAlpha(0.6f), c.x, c.y, col.withAlpha(0.0f), c.x + r * 3.2f, c.y, true)); g.fillEllipse(Rectangle<float>(r * 6.4f, r * 6.4f).withCentre(c)); } const auto b = Rectangle<float>(r * 2, r * 2).withCentre(c); g.setColour(Colour(0xff101412)); g.fillEllipse(b.expanded(1.2f)); if (on) g.setGradientFill(ColourGradient(Colour(0xfffff1cf), c.x, c.y, col, c.x + r, c.y, true)); else g.setColour(Colour(0xff4d3a2c)); g.fillEllipse(b);
}
static void rule(Graphics& g, float x0, float x1, float y) { g.setColour(Colours::black.withAlpha(0.30f)); g.fillRect(x0, y, x1 - x0, 1.0f); g.setColour(Colours::white.withAlpha(0.06f)); g.fillRect(x0, y + 1, x1 - x0, 1.0f); }

// Aufwendige Flaechen werden nur einmal gezeichnet und danach als fertiges Bild benutzt.
template <typename F> static void once(Graphics& g, Rectangle<float> area, uint64 key, F&& draw)
{
    static std::map<uint64, Image> store; const float k = jmax(0.25f, g.getInternalContext().getPhysicalPixelScaleFactor()); const auto box = area.getSmallestIntegerContainer(); const auto mix = [&](int64 v) { key = (key ^ (uint64) v) * 1099511628211ull; key ^= key >> 29; };
    mix(box.getWidth()); mix(box.getHeight()); mix(roundToInt(k * 1000)); mix(roundToInt((area.getX() - float(box.getX())) * 8)); mix(roundToInt((area.getY() - float(box.getY())) * 8)); mix(roundToInt(area.getWidth() * 8)); mix(roundToInt(area.getHeight() * 8));
    auto it = store.find(key); if (it == store.end())
    {
        if (store.size() > 160) store.clear(); Image im(Image::ARGB, jmax(1, roundToInt(float(box.getWidth()) * k)), jmax(1, roundToInt(float(box.getHeight()) * k)), true); { Graphics q(im); q.addTransform(AffineTransform::translation(-float(box.getX()), -float(box.getY())).scaled(k)); draw(q); } it = store.emplace(key, im).first;
    }
    g.setOpacity(1); g.drawImage(it->second, box.toFloat());
}

// Das Zeichen: ein Gluehfaden als G. Zugleich der Weg eines Reglers mit seinem Zeiger.
static void filament(Graphics& g, Point<float> c, float R)
{
    Path q; q.addCentredArc(c.x, c.y, R, R, 0, 0.86f, -4.712389f, true); q.lineTo(c.x + R * 0.12f, c.y); const auto st = [&](float w) { return PathStrokeType(R * w, PathStrokeType::curved, PathStrokeType::rounded); };
    const int n = R > 60 ? 48 : 12; for (int i = 0; i < n; ++i) { const float f = float(i) / float(n); g.setColour(Colour(0xffff6a1c).withAlpha(1.15f / float(n) * (0.25f + 1.1f * f * f))); g.strokePath(q, st(1.25f - 0.92f * f)); }
    g.setGradientFill(ColourGradient(Colour(0xffffa246), c.x, c.y - R, Colour(0xffff6a1e), c.x, c.y + R, false)); g.strokePath(q, st(0.33f)); g.setColour(Colour(0xffffd590)); g.strokePath(q, st(0.20f)); g.setColour(Colour(0xfffffaea)); g.strokePath(q, st(0.09f));
}
static void lampWell(Graphics& g, Point<float> c, float R)
{
    const auto e = [&](float k) { return Rectangle<float>(R * 2 * k, R * 2 * k).withCentre(c); }; g.setColour(Colours::black.withAlpha(0.35f)); g.fillEllipse(e(1.03f).translated(0, R * 0.05f)); g.setGradientFill(ColourGradient(Colour(0xfff1ead3), c.x, c.y - R, Colour(0xff8d8a78), c.x, c.y + R, false)); g.fillEllipse(e(1)); g.setGradientFill(ColourGradient(Colour(0xff6f6d5f), c.x, c.y - R, Colour(0xffe2dcc6), c.x, c.y + R, false)); g.fillEllipse(e(0.93f));
    g.setGradientFill(ColourGradient(Colour(0xff4a2413), c.x, c.y, Colour(0xff130d0b), c.x + R * 0.88f, c.y, true)); g.fillEllipse(e(0.88f));
}
void drawMark(Graphics& g, Rectangle<float> r) { const auto c = r.getCentre(); const float R = r.getWidth() / 2 * 0.94f; lampWell(g, c, R); filament(g, c, R * 0.49f); }
Image makeIcon(int n, int layer)
{
    Image im(Image::ARGB, n, n, true); Graphics g(im); const float s = float(n); const bool full = layer != 0; auto r = full ? Rectangle<float>(s, s) : Rectangle<float>(s, s).reduced(s * 0.0977f); const auto c = r.getCentre(); const float R = r.getWidth() * 0.375f; Path b; b.addRoundedRectangle(r, full ? 0.0f : r.getWidth() * 0.2237f);
    if (layer != 2)
    {
        if (! full) DropShadow(Colours::black.withAlpha(0.4f), int(s * 0.02f), { 0, int(s * 0.01f) }).drawForPath(g, b); g.setGradientFill(ColourGradient(Colour(0xff8ba096), 0, r.getY(), Colour(0xff46564f), 0, r.getBottom(), false)); g.fillPath(b); tex(g, hammer(), b, s / 1500.0f, 0.9f); if (! full) { g.setColour(Colours::white.withAlpha(0.25f)); g.strokePath(b, PathStrokeType(s * 0.004f)); }
        lampWell(g, c, R);
    }
    if (layer != 1) filament(g, c, R * 0.49f); return im;
}
static void miniKnob(Graphics& g, Point<float> c, float r, float v, Colour cap, Colour mark)
{
    g.setColour(Colours::black.withAlpha(0.4f)); g.fillEllipse(Rectangle<float>(r * 2.15f, r * 2.15f).withCentre(c.translated(0, r * 0.2f))); g.setColour(cap); g.fillEllipse(Rectangle<float>(r * 2, r * 2).withCentre(c)); g.setGradientFill(ColourGradient(cap.brighter(0.55f), c.x, c.y - r, cap, c.x, c.y + r, false)); g.fillEllipse(Rectangle<float>(r * 1.86f, r * 1.86f).withCentre(c)); g.setGradientFill(ColourGradient(cap.brighter(0.12f), c.x, c.y - r * 0.7f, cap.brighter(0.34f), c.x, c.y + r * 0.7f, false)); g.fillEllipse(Rectangle<float>(r * 1.45f, r * 1.45f).withCentre(c));
    const float a = -2.35f + 4.7f * v; g.setColour(mark); g.drawLine({ c.getPointOnCircumference(r * 0.1f, a), c.getPointOnCircumference(r * 0.95f, a) }, jmax(1.0f, r * 0.2f));
}
static void gearRaw(Graphics&, Rectangle<float>, int, bool, const float*, float);
void drawGear(Graphics& g, Rectangle<float> r, int type, bool on, const float* v, float level)
{
    const int cat = info(type).cat, q = on && (cat == CatAmp || cat == CatCab) ? jlimit(0, 10, roundToInt((Decibels::gainToDecibels(level + 1e-5f) + 50) / 5)) : 0; uint64 key = 1469598103934665603ull; const auto mix = [&](int64 x) { key = (key ^ (uint64) x) * 1099511628211ull; }; mix(type); mix(on); mix(q); mix(v != nullptr); if (v) for (int i = 0; i < NumKnobs; ++i) mix(roundToInt(v[i] * 250));
    once(g, r.expanded(r.getWidth() * 0.09f, r.getHeight() * 0.09f), key, [&](Graphics& h) { gearRaw(h, r, type, on, v, Decibels::decibelsToGain(float(q) * 5 - 50)); });
}
static void gearRaw(Graphics& g, Rectangle<float> r, int type, bool on, const float* v, float level)
{
    const auto& in = info(type); const auto full = colourOf(in.cat), base = on ? full : full.withMultipliedSaturation(0.55f).withMultipliedBrightness(0.62f); const float w = r.getWidth(), h = r.getHeight(); const auto fv = [&](int i) { return v ? v[i] : 0.35f + 0.12f * float((i * 3 + type) % 4); }; const float lv = jlimit(0.0f, 1.0f, (Decibels::gainToDecibels(level + 1e-5f) + 50) / 50); const auto dark = Colour(0xff1c1b19);
    const auto shadow = [&](Rectangle<float> b, float rad) { for (int i = 4; i > 0; --i) { const float e = w * 0.012f * float(i); g.setColour(Colours::black.withAlpha(0.13f)); g.fillRoundedRectangle(b.expanded(e * 0.7f, e * 0.5f).translated(0, h * 0.028f), rad + e); } g.setColour(Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(b.translated(0, h * 0.014f), rad); };
    const auto cloth = [&](Rectangle<float> f, Colour a, Colour b) { g.setColour(a); g.fillRect(f); Graphics::ScopedSaveState ss(g); g.reduceClipRegion(f.toNearestInt()); const float st = jmax(2.4f, w * 0.022f); g.setColour(b); for (float d = -f.getHeight(); d < f.getWidth(); d += st) { g.drawLine(f.getX() + d, f.getBottom(), f.getX() + d + f.getHeight(), f.getY(), st * 0.32f); g.drawLine(f.getX() + d, f.getY(), f.getX() + d + f.getHeight(), f.getBottom(), st * 0.18f); } };
    const auto off = [&](Rectangle<float> b, float rad) { if (! on) { g.setColour(night.withAlpha(in.cat == CatAmp || in.cat == CatCab ? 0.50f : 0.18f)); g.fillRoundedRectangle(b, rad); } };
    if (in.cat == CatAmp)
    {
        // Verstaerker-Topteil: bezogenes Gehaeuse, Keder, oben Fenster oder Bespannung, unten Bedienfeld
        auto b = r.withSizeKeepingCentre(w, jmin(h, w * 0.70f)); const float rad = w * 0.035f; const auto skin = type == TNam ? Colour(0xff25292a) : Colour(0xff6e2a22); g.setColour(dark); g.fillRoundedRectangle(b.getCentreX() - w * 0.17f, b.getY() - w * 0.035f, w * 0.34f, w * 0.07f, w * 0.02f); shadow(b, rad);
        { Path q; q.addRoundedRectangle(b, rad); g.setGradientFill(ColourGradient(skin.brighter(0.22f), 0, b.getY(), skin.darker(0.25f), 0, b.getBottom(), false)); g.fillPath(q); tex(g, felt(), q, 0.6f); } auto i = b.reduced(w * 0.055f); g.setColour(ivory); g.drawRect(i.expanded(jmax(1.0f, w * 0.010f)), jmax(1.0f, w * 0.010f)); auto strip = i.removeFromBottom(i.getHeight() * 0.40f);
        if (type == TTube)
        {
            g.setColour(Colour(0xff0f0c0a)); g.fillRect(i); if (on) { g.setGradientFill(ColourGradient(Colour(0xffff7a28).withAlpha(0.35f + 0.5f * lv), i.getCentreX(), i.getBottom(), Colour(0x00ff7a28), i.getCentreX() + i.getWidth() * 0.55f, i.getBottom(), true)); g.fillRect(i); }
            for (int k = 0; k < 4; ++k) { const float tw = i.getWidth() * 0.115f, x = i.getX() + i.getWidth() * (0.17f + 0.22f * float(k)), ty = i.getY() + i.getHeight() * 0.14f, tb = i.getBottom(); Path q; q.startNewSubPath(x - tw / 2, tb); q.lineTo(x - tw / 2, ty + tw * 0.5f); q.quadraticTo(x - tw / 2, ty + tw * 0.08f, x, ty); q.quadraticTo(x + tw / 2, ty + tw * 0.08f, x + tw / 2, ty + tw * 0.5f); q.lineTo(x + tw / 2, tb); g.setColour(Colours::white.withAlpha(0.10f)); g.fillPath(q); g.setColour(Colours::white.withAlpha(0.34f)); g.strokePath(q, PathStrokeType(jmax(0.7f, w * 0.006f))); g.setColour(Colour(0xff57534c)); g.fillRect(Rectangle<float>(tw * 0.5f, (tb - ty) * 0.5f).withCentre({ x, ty + (tb - ty) * 0.62f })); if (on) { g.setColour(Colour(0xffffb566).withAlpha(0.55f + 0.45f * lv)); g.fillRect(Rectangle<float>(tw * 0.16f, (tb - ty) * 0.44f).withCentre({ x, ty + (tb - ty) * 0.62f })); } }
        }
        else { cloth(i, Colour(0xff6e716b), Colour(0xff35393a)); const auto badge = Rectangle<float>(i.getWidth() * 0.30f, i.getHeight() * 0.36f).withCentre(i.getCentre()); g.setColour(dark); g.fillRect(badge); g.setColour(ivory); g.setFont(narrow(badge.getHeight() * 0.98f)); g.drawText("NAM", badge.translated(0, badge.getHeight() * 0.06f), Justification::centred, false); }
        g.setGradientFill(ColourGradient(ivory, 0, strip.getY(), ivory.darker(0.18f), 0, strip.getBottom(), false)); g.fillRect(strip); g.setColour(Colours::black.withAlpha(0.45f)); g.fillRect(strip.withHeight(jmax(1.0f, w * 0.008f))); auto k = strip; const auto jew = k.removeFromRight(strip.getHeight() * 0.75f); const int n = 5; for (int q = 0; q < n; ++q) miniKnob(g, { k.getX() + k.getWidth() * (float(q) + 0.62f) / float(n), k.getCentreY() }, jmin(k.getWidth() / n * 0.33f, k.getHeight() * 0.31f), fv(q), dark, paper); lampDot(g, jew.getCentre(), jmax(1.6f, strip.getHeight() * 0.11f), on, Colour(0xffff4a2c)); off(b, rad); return;
    }
    if (in.cat == CatCab)
    {
        const int box = v ? int(info(TCab).k[0].value(v[0])) : 2, kind = box < 6 ? box : boxVoices[jlimit(0, NumBoxVoices - 1, box - 6)].kind; auto b = r.withSizeKeepingCentre(jmin(w, h), jmin(w, h) * 0.98f); const float rad = w * 0.035f; shadow(b, rad); { Path q; q.addRoundedRectangle(b, rad); g.setGradientFill(ColourGradient(Colour(0xff363b3b), 0, b.getY(), Colour(0xff1f2323), 0, b.getBottom(), false)); g.fillPath(q); tex(g, felt(), q, 0.6f); } auto f = b.reduced(w * 0.065f); g.setColour(ivory); g.drawRect(f.expanded(jmax(1.0f, w * 0.010f)), jmax(1.0f, w * 0.010f)); cloth(f, Colour(0xffa58c62), Colour(0xff6a5638));
        const int cols = kind == 0 || kind == 5 ? 1 : 2, rows = kind <= 1 || kind == 5 ? 1 : kind == 4 ? 4 : 2; const float d = jmin(f.getWidth() / float(cols), f.getHeight() / float(rows)) * 0.86f;
        for (int y = 0; y < rows; ++y) for (int x = 0; x < cols; ++x) { const Point<float> c(f.getX() + f.getWidth() * (float(x) + 0.5f) / float(cols), f.getY() + f.getHeight() * (float(y) + 0.5f) / float(rows)); const float dd = d * (1 + 0.02f * lv); g.setGradientFill(ColourGradient(Colour(0xff17120c).withAlpha(0.74f), c.x, c.y, Colour(0xff17120c).withAlpha(0.42f), c.x + dd / 2, c.y, true)); g.fillEllipse(Rectangle<float>(dd, dd).withCentre(c)); g.setColour(Colour(0xffc9b184).withAlpha(0.28f)); g.fillEllipse(Rectangle<float>(d * 0.3f, d * 0.3f).withCentre(c)); }
        for (auto c : { b.getTopLeft(), b.getTopRight(), b.getBottomLeft(), b.getBottomRight() }) { const float q = w * 0.085f; Graphics::ScopedSaveState ss(g); Path cp; cp.addRoundedRectangle(b, rad); g.reduceClipRegion(cp); g.setColour(Colour(0xffb9beb6)); g.fillEllipse(Rectangle<float>(q * 2, q * 2).withCentre(c)); } off(b, rad); return;
    }
    // Bodentreter: Gussgehaeuse mit Schrauben, aufgedrucktem Namen und Tritt
    auto b = r.withSizeKeepingCentre(jmin(w, h * 0.74f), h); const float bw = b.getWidth(), rad = bw * 0.075f; const bool wah = type == TWah || type == TVolume; const auto ink = (full.getPerceivedBrightness() > 0.56f && on ? dark : paper).withAlpha(on ? 1.0f : 0.72f); for (float sx : { b.getX() - bw * 0.05f, b.getRight() - bw * 0.02f }) { g.setColour(Colour(0xff9ba19a)); g.fillRect(sx, b.getY() + h * 0.47f, bw * 0.07f, h * 0.06f); } shadow(b, rad);
    { Path q; q.addRoundedRectangle(b, rad); g.setGradientFill(ColourGradient(base.brighter(0.20f), 0, b.getY(), base.darker(0.30f), 0, b.getBottom(), false)); g.fillPath(q); tex(g, hammer(), q, 0.17f, 0.22f); const float e = jmax(0.8f, bw * 0.011f); g.setGradientFill(ColourGradient(Colours::white.withAlpha(on ? 0.50f : 0.22f), 0, b.getY(), Colours::black.withAlpha(0.25f), 0, b.getBottom(), false)); g.drawRoundedRectangle(b.reduced(e / 2), rad, e); }
    if (bw > 58) for (int i = 0; i < 4; ++i) screw(g, { i % 2 ? b.getRight() - bw * 0.06f : b.getX() + bw * 0.06f, i / 2 ? b.getBottom() - bw * 0.06f : b.getY() + bw * 0.06f }, bw * 0.026f, 0.6f + float(i) * 0.9f);
    const auto nutAt = [&] { const auto c = Point<float>(b.getCentreX(), b.getY() + h * 0.81f); const float d = bw * 0.115f; Path nut; nut.addPolygon(c, 6, d * 1.5f, 0.0f); g.setColour(Colours::black.withAlpha(0.35f)); g.fillPath(nut, AffineTransform::translation(0, h * 0.012f)); g.setColour(Colour(0xff8d938c)); g.fillPath(nut); g.setGradientFill(ColourGradient(Colour(0xfff2f3ee), c.x, c.y - d, Colour(0xff868c86), c.x, c.y + d, false)); g.fillEllipse(Rectangle<float>(d * 2, d * 2).withCentre(c)); g.setColour(Colour(0xffc9cdc6)); g.fillEllipse(Rectangle<float>(d * 1.4f, d * 1.4f).withCentre(c)); };
    if (wah) { auto t = b.reduced(bw * 0.15f, h * 0.10f).withTrimmedBottom(h * 0.13f); g.setColour(dark); g.fillRoundedRectangle(t, bw * 0.05f); g.setColour(Colour(0xff3c3f3c)); for (float y = t.getY() + h * 0.04f; y < t.getBottom() - h * 0.02f; y += h * 0.05f) g.fillRect(t.getX() + bw * 0.06f, y, t.getWidth() - bw * 0.12f, h * 0.018f); }
    else if (type == TMatch)
    {
        // Kleiner Schirm: zwei Kurven, die sich mit der Staerke annaehern
        const float am = v ? v[0] : 1.0f; const auto s = Rectangle<float>(bw * 0.78f, h * 0.33f).withCentre({ b.getCentreX(), b.getY() + h * 0.265f }); glass(g, s, bw * 0.03f); const auto in = s.reduced(bw * 0.07f, h * 0.05f); const auto curve = [&](float mix) { Path q; for (int i = 0; i <= 24; ++i) { const float x = float(i) / 24, t = 0.5f + 0.30f * std::sin(x * 7.0f + 0.4f) * (1 - 0.4f * x), o = 0.5f + 0.34f * std::cos(x * 4.2f), y = in.getY() + in.getHeight() * (o + (t - o) * mix), px = in.getX() + in.getWidth() * x; if (i) q.lineTo(px, y); else q.startNewSubPath(px, y); } return q; }; const PathStrokeType pen(jmax(1.0f, bw * 0.022f), PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour(Colour(0xff2a1a0c)); g.strokePath(curve(1), pen); g.setColour(Colour(0xffa8281a)); g.strokePath(curve(am * 0.85f), pen); nutAt();
    }
    else if (type == TTalk)
    {
        // Mund statt Regler: im Regelfeld zeigt er live, welchen Vokal die Talkbox gerade formt. Rechts geht der Schlauch hinein.
        const float o = v ? v[0] : 0.65f, wd = v ? v[3] : 0.5f; const auto c = Point<float>(b.getCentreX(), b.getY() + h * 0.27f); const float mw = bw * (0.20f + 0.13f * wd), mh = h * (0.012f + 0.115f * o), lip = h * 0.035f;
        Path hose; hose.startNewSubPath(b.getRight() - bw * 0.10f, b.getY()); hose.cubicTo(b.getRight() - bw * 0.02f, b.getY() + h * 0.20f, c.x + mw * 1.3f, c.y + h * 0.18f, c.x + mw * 0.45f, c.y + mh * 0.2f);
        const auto oval = [&](float ex, float ey) { Path q; const float x = mw + ex, y = mh + ey; q.startNewSubPath(c.x - x, c.y); q.cubicTo(c.x - x * 0.55f, c.y - y * 1.25f, c.x - x * 0.22f, c.y - y * 1.32f, c.x, c.y - y * 1.08f); q.cubicTo(c.x + x * 0.22f, c.y - y * 1.32f, c.x + x * 0.55f, c.y - y * 1.25f, c.x + x, c.y); q.cubicTo(c.x + x * 0.55f, c.y + y * 1.42f, c.x - x * 0.55f, c.y + y * 1.42f, c.x - x, c.y); q.closeSubPath(); return q; };
        const auto outer = oval(lip * 1.3f, lip), inner = oval(0, 0); g.setColour(Colours::black.withAlpha(0.35f)); g.fillPath(outer, AffineTransform::translation(0, h * 0.012f)); g.setGradientFill(ColourGradient(Colour(0xffe0564a), 0, c.y - mh - lip, Colour(0xff9c2a28), 0, c.y + mh + lip, false)); g.fillPath(outer); g.setColour(Colour(0xff1a0b0b)); g.fillPath(inner);
        { Graphics::ScopedSaveState ss(g); g.reduceClipRegion(inner); g.setColour(paper); g.fillRect(Rectangle<float>(mw * 1.5f, h * 0.03f).withCentre({ c.x, c.y - mh * 0.98f })); g.setColour(Colour(0xffc9584f)); g.fillEllipse(Rectangle<float>(mw * 1.2f, mh * 1.1f).withCentre({ c.x, c.y + mh * 1.1f })); }
        g.setColour(Colours::black.withAlpha(0.4f)); g.strokePath(hose, PathStrokeType(bw * 0.075f, PathStrokeType::curved, PathStrokeType::rounded)); g.setColour(Colour(0xffd9ddd2)); g.strokePath(hose, PathStrokeType(bw * 0.055f, PathStrokeType::curved, PathStrokeType::rounded)); g.setColour(Colours::white.withAlpha(0.7f)); g.strokePath(hose, PathStrokeType(bw * 0.014f, PathStrokeType::curved, PathStrokeType::rounded));
        nutAt();
    }
    else if (type == THarm)
    {
        // Anzeige statt Regler: im Regelfeld laufen gespielter Ton und Stimmen mit (v[7] = 2), sonst steht dort die Tonart
        const auto win = Rectangle<float>(bw * 0.80f, h * 0.30f).withCentre({ b.getCentreX(), b.getY() + h * 0.25f }); g.setColour(dark); g.fillRoundedRectangle(win, bw * 0.03f); g.setColour(Colours::black.withAlpha(0.5f)); g.drawRoundedRectangle(win, bw * 0.03f, jmax(1.0f, h * 0.008f)); const bool live = v && v[7] > 1.5f; const auto led = Colour(0xffffb03a).withAlpha(on ? 1.0f : 0.4f);
        if (live && v[0] > 0)
        {
            const auto name = [](float x) { const int m = roundToInt(x * 127); return info(THarm).k[0].list()[m % 12]; }; StringArray sung; for (int i : { 1, 2 }) if (v[i] > 0) sung.add(name(v[i])); auto r2 = win.reduced(bw * 0.05f, h * 0.02f); const auto left = r2.removeFromLeft(r2.getWidth() * (sung.size() > 1 ? 0.32f : 0.42f)), mid = r2.removeFromLeft(bw * 0.10f);
            g.setFont(narrow(win.getHeight() * 0.80f)); g.setColour(led.withMultipliedAlpha(0.6f)); g.drawFittedText(name(v[0]), left.translated(0, h * 0.012f).toNearestInt(), Justification::centred, 1, 0.5f); Path a; a.addTriangle(mid.getX(), mid.getCentreY() - h * 0.03f, mid.getX(), mid.getCentreY() + h * 0.03f, mid.getRight() - bw * 0.02f, mid.getCentreY()); g.fillPath(a);
            g.setColour(led); g.drawFittedText(sung.joinIntoString(" "), r2.translated(0, h * 0.012f).toNearestInt(), Justification::centred, 1, 0.5f);
        }
        else if (v && ! live) { g.setColour(led); g.setFont(narrow(win.getHeight() * 0.62f)); g.drawFittedText(info(type).k[0].text(v[0]) + " " + info(type).k[1].text(v[1]), win.reduced(bw * 0.04f, 0).translated(0, h * 0.008f).toNearestInt(), Justification::centred, 1, 0.45f); }
        else { g.setColour(led); g.setFont(narrow(win.getHeight() * 0.80f)); g.drawText("3 5 6", win.translated(0, h * 0.012f), Justification::centred, false); }
        nutAt();
    }
    else if (type == TSustain)
    {
        // Saite im Fenster: links klingt sie aus, rechts haelt das Pedal sie wach. Im Regelfeld (v[7] = 2) waechst die Schwingung mit dem gehaltenen Ton, beim Feedback wird sie enger und rot
        const auto box = Rectangle<float>(bw * 0.80f, h * 0.31f).withCentre({ b.getCentreX(), b.getY() + h * 0.255f }); g.setColour(dark); g.fillRoundedRectangle(box, bw * 0.03f); const bool live = v && v[7] > 1.5f; const float held = live ? v[0] : 0.6f, wild = live ? v[1] : 0.0f; const auto in2 = box.reduced(bw * 0.05f, bw * 0.03f); const auto tint = ! on ? Colour(0xff6f6a62) : Colour(0xffffa23a).interpolatedWith(Colour(0xffff4a30), wild);
        for (int layer = 0; layer < 2; ++layer) { Path w2; for (int i = 0; i <= 90; ++i) { const float u = float(i) / 90, env = jmax(std::exp(-3.2f * u), held * (0.75f + 0.25f * wild)), y = std::sin(MathConstants<float>::twoPi * u * 4) * (1 - wild) + std::sin(MathConstants<float>::twoPi * u * 12) * wild; const Point<float> q(in2.getX() + in2.getWidth() * u, in2.getCentreY() - y * env * in2.getHeight() * 0.44f); if (i) w2.lineTo(q); else w2.startNewSubPath(q); } g.setColour(tint.withAlpha(layer ? 1.0f : 0.28f)); g.strokePath(w2, PathStrokeType(bw * (layer ? 0.016f : 0.05f), PathStrokeType::curved, PathStrokeType::rounded)); }
        nutAt();
    }
    else if (type == TSynth)
    {
        // Eine Oktave Tasten: im Regelfeld leuchten die Toene auf, die der Synth gerade spielt (v[7] = 2)
        const auto box = Rectangle<float>(bw * 0.80f, h * 0.31f).withCentre({ b.getCentreX(), b.getY() + h * 0.255f }); g.setColour(dark); g.fillRoundedRectangle(box, bw * 0.03f); const auto in2 = box.reduced(bw * 0.03f, bw * 0.03f); const int lit = v && v[7] > 1.5f ? roundToInt(v[0] * 64) | roundToInt(v[1] * 64) << 6 : 0; const float kw = in2.getWidth() / 7; const auto glowing = Colour(0xffffa23a);
        static const int white[] { 0, 2, 4, 5, 7, 9, 11 }, black[] { 1, 3, -1, 6, 8, 10 }; for (int i = 0; i < 7; ++i) { const bool hot = on && (lit >> white[i] & 1); auto key = Rectangle<float>(in2.getX() + kw * float(i), in2.getY(), kw, in2.getHeight()).reduced(jmax(0.4f, bw * 0.006f), 0); g.setGradientFill(ColourGradient(hot ? glowing.brighter(0.3f) : ivory, 0, key.getY(), hot ? glowing : ivory.darker(on ? 0.10f : 0.45f), 0, key.getBottom(), false)); g.fillRoundedRectangle(key, bw * 0.012f); }
        for (int i = 0; i < 6; ++i) if (black[i] >= 0) { const bool hot = on && (lit >> black[i] & 1); g.setColour(hot ? glowing.darker(0.15f) : dark); g.fillRoundedRectangle(Rectangle<float>(kw * 0.60f, in2.getHeight() * 0.60f).withPosition(in2.getX() + kw * (float(i) + 0.70f), in2.getY()), bw * 0.010f); } nutAt();
    }
    else if (type == TGlitch || type == TSlice || type == TFilt)
    {
        // Kleine Anzeige statt Regler: das Muster, die Filterstufen oder die zerhackte Welle
        const auto win = Rectangle<float>(bw * 0.80f, h * 0.32f).withCentre({ b.getCentreX(), b.getY() + h * 0.255f }); g.setColour(dark); g.fillRoundedRectangle(win, bw * 0.03f); g.setColour(Colours::black.withAlpha(0.5f)); g.drawRoundedRectangle(win, bw * 0.03f, jmax(1.0f, h * 0.008f));
        const auto led = Colour(type == TGlitch ? 0xffff6a4a : type == TSlice ? 0xffffb03a : 0xff8fd6c0).withAlpha(on ? 1.0f : 0.4f); const auto a = win.reduced(bw * 0.055f, h * 0.035f); const int voice = v ? int(in.k[0].value(v[0]) + 0.5f) : type == TGlitch ? 0 : 3;
        if (type == TGlitch)
        {
            static const char* order[] { "01123230", "01111111", "01234321", "03152604", "00112233", "01234567" }; const float cw = a.getWidth() / 8; const auto wave = [](int part, float x) { const float q = (float(part) + x) / 8; return (0.35f + 0.65f * std::exp(-q * 2.2f)) * std::sin(q * 44 + 0.6f); };
            for (int i = 0; i < 8; ++i) { const int part = order[jlimit(0, 5, voice)][i] - '0'; const bool rev = voice == Glitch::Back && i > 0, moved = part != i || rev; Path q; for (int k = 0; k <= 8; ++k) { const float x = float(k) / 8, y = wave(part, rev ? 1 - x : voice == Glitch::Half ? x * 0.5f + (i & 1 ? 0.5f : 0.0f) : x) * (voice == Glitch::Stop ? 1 - float(i) / 8 : 1.0f); const Point<float> c(a.getX() + cw * (float(i) + 0.08f + 0.84f * x), a.getCentreY() - y * a.getHeight() * 0.46f); if (k) q.lineTo(c); else q.startNewSubPath(c); } g.setColour(moved || voice == Glitch::Stop ? led : led.withMultipliedAlpha(0.5f)); g.strokePath(q, PathStrokeType(jmax(1.0f, bw * 0.018f))); }
        }
        else
        {
            const int n = type == TSlice ? 16 : 8; const float cw = a.getWidth() / float(n); const float low = v && type == TSlice ? 1 - v[3] : 0.0f;
            for (int i = 0; i < n; ++i) { const float y = type == TSlice ? (Steps::hit(voice, i) ? 1.0f : jmax(0.08f, low)) : 0.12f + 0.88f * Steps::level(voice, voice == 2 || voice == 4 ? i * 2 : i); g.setColour(y > 0.5f || type == TFilt ? led : led.withMultipliedAlpha(0.35f)); g.fillRect(Rectangle<float>(a.getX() + cw * (float(i) + 0.12f), a.getBottom() - a.getHeight() * y, cw * 0.76f, a.getHeight() * y)); }
        }
        nutAt();
    }
    else
    {
        const int n = jlimit(2, 6, (int) in.k.size()), top = n <= 3 ? n : (n + 1) / 2; for (int i = 0; i < n; ++i) { const int row = i < top ? 0 : 1, cnt = row ? n - top : top, col = row ? i - top : i; miniKnob(g, { b.getX() + bw * 0.08f + bw * 0.84f * (float(col) + 0.5f) / float(cnt), b.getY() + h * (n <= 3 ? 0.22f : row ? 0.36f : 0.155f) }, bw * (n <= 2 ? 0.13f : n == 3 ? 0.11f : 0.092f), fv(i), dark, paper); }
        nutAt();
    }
    auto lab = Rectangle<float>(bw * 0.90f, h * 0.15f).withCentre({ b.getCentreX(), b.getY() + h * (wah ? 0.90f : 0.545f) }); g.setColour(ink); g.setFont(narrow(jmin(h * 0.155f, 27.0f))); g.drawFittedText(nm(type), lab.toNearestInt(), Justification::centred, 1, 0.55f); lampDot(g, { wah ? b.getRight() - bw * 0.1f : b.getCentreX(), b.getY() + h * (wah ? 0.055f : 0.665f) }, bw * 0.032f, on, Colour(0xffff4a2c)); off(b, rad);
}

// ---- Aussehen der Standardteile
Look::Look()
{
    setDefaultSansSerifTypefaceName("Helvetica Neue");
    setColour(PopupMenu::backgroundColourId, raised); setColour(PopupMenu::textColourId, paper); setColour(PopupMenu::headerTextColourId, soft); setColour(PopupMenu::highlightedBackgroundColourId, ivory); setColour(PopupMenu::highlightedTextColourId, night); setColour(ComboBox::textColourId, paper); setColour(ComboBox::backgroundColourId, raised); setColour(ComboBox::outlineColourId, line); setColour(ComboBox::arrowColourId, soft);
    setColour(TextEditor::backgroundColourId, night); setColour(TextEditor::textColourId, paper); setColour(TextEditor::outlineColourId, line); setColour(TextEditor::focusedOutlineColourId, ember); setColour(TextEditor::highlightColourId, ember.withAlpha(0.4f)); setColour(CaretComponent::caretColourId, glow); setColour(ListBox::backgroundColourId, Colours::transparentBlack); setColour(ToggleButton::textColourId, paper); setColour(ToggleButton::tickColourId, ember); setColour(ToggleButton::tickDisabledColourId, soft); setColour(Label::textColourId, paper);
    setColour(AlertWindow::backgroundColourId, raised); setColour(AlertWindow::textColourId, paper); setColour(AlertWindow::outlineColourId, line); setColour(TextButton::buttonColourId, night); setColour(TextButton::textColourOffId, paper); setColour(Slider::thumbColourId, glow); setColour(Slider::trackColourId, ember); setColour(Slider::backgroundColourId, line); setColour(Slider::textBoxTextColourId, paper); setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
}
void Look::drawPopupMenuBackground(Graphics& g, int w, int h) { g.fillAll(raised); g.setColour(line.brighter(0.2f)); g.drawRect(0, 0, w, h); }
void Look::drawComboBox(Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& c) { auto r = Rectangle<float>(float(w), float(h)).reduced(0.5f); recess(g, r.withTrimmedBottom(1), 3); if (c.hasKeyboardFocus(true)) { g.setColour(glow); g.drawRoundedRectangle(r, 3, 1); } Path a; const float x = float(w) - 13, y = float(h) / 2; a.startNewSubPath(x - 4, y - 2); a.lineTo(x, y + 2.5f); a.lineTo(x + 4, y - 2); g.setColour(soft); g.strokePath(a, PathStrokeType(1.6f)); }
void Look::positionComboBoxText(ComboBox& c, Label& l) { l.setBounds(8, 1, c.getWidth() - 28, c.getHeight() - 2); l.setFont(getComboBoxFont(c)); }
void Look::drawScrollbar(Graphics& g, ScrollBar&, int x, int y, int w, int h, bool vert, int s, int len, bool over, bool down) { if (len <= 0) return; g.setColour(soft.withAlpha(over || down ? 0.7f : 0.35f)); auto r = vert ? Rectangle<int>(x + 2, s, w - 4, len) : Rectangle<int>(s, y + 2, len, h - 4); g.fillRoundedRectangle(r.toFloat(), 3); }
void Look::fillTextEditorBackground(Graphics& g, int w, int h, TextEditor& e) { const auto r = Rectangle<float>(float(w), float(h)); g.setColour(e.findColour(TextEditor::backgroundColourId)); g.fillRoundedRectangle(r, 5); g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.32f), 0, 0, Colours::black.withAlpha(0.0f), 0, jmin(9.0f, r.getHeight() * 0.5f), false)); g.fillRoundedRectangle(r, 5); }
void Look::drawTextEditorOutline(Graphics& g, int w, int h, TextEditor& e) { const bool f = e.isEnabled() && e.hasKeyboardFocus(true) && ! e.isReadOnly(); g.setColour(f ? ember : Colours::white.withAlpha(0.07f)); g.drawRoundedRectangle(Rectangle<float>(float(w), float(h)).reduced(0.75f), 5, f ? 1.5f : 1.0f); }
void Look::drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down) { const auto r = b.getLocalBounds().toFloat().reduced(1); g.setColour(raised.brighter(down ? 0.02f : over ? 0.22f : 0.12f)); g.fillRoundedRectangle(r, 5); g.setColour(b.hasKeyboardFocus(true) ? glow : Colours::white.withAlpha(0.10f)); g.drawRoundedRectangle(r, 5, 1); }
void Look::drawPopupMenuItem(Graphics& g, const Rectangle<int>& a, bool sep, bool active, bool over, bool tick, bool sub, const String& s, const String& keys, const Drawable* icon, const Colour* col) { const bool h = over && active; static const Colour ink = night; if (h) { g.setColour(ivory); g.fillRoundedRectangle(a.toFloat().reduced(3, 1), 4); } LookAndFeel_V4::drawPopupMenuItem(g, a, sep, active, false, tick, sub, s, keys, icon, h ? &ink : col); }
void Look::drawTooltip(Graphics& g, const String& t, int w, int h) { g.fillAll(raised); g.setColour(line.brighter(0.3f)); g.drawRect(0, 0, w, h); put(g, t, Rectangle<float>(float(w), float(h)).reduced(6, 0), 13, 0, paper, Justification::centred); }

void Btn::mouseDown(const MouseEvent& e) { if (e.mods.isPopupMenu()) { if (menu) menu(); } else Button::mouseDown(e); }
void Btn::mouseUp(const MouseEvent& e) { if (! e.mods.isPopupMenu()) Button::mouseUp(e); }
void Btn::paintButton(Graphics& g, bool over, bool down)
{
    // Schalter tragen unten einen Gluehfaden, der eingeschaltet leuchtet; gewaehlte Tasten werden elfenbeinfarben
    auto r = getLocalBounds().toFloat().reduced(1).withTrimmedBottom(1); const bool ivo = lit && ! lamp, hot = lit && lamp; const float rad = jmin(5.0f, r.getHeight() * 0.2f); const auto fg = ! isEnabled() ? soft.withAlpha(0.45f) : ivo ? night : hot ? Colour(0xffffe3b8) : paper;
    if (! quiet || over || ivo)
    {
        const float a = isEnabled() ? 1.0f : 0.5f; const auto f = ivo ? ivory : raised.brighter(over && isEnabled() ? 0.16f : 0.05f); g.setColour(Colours::black.withAlpha(0.30f * a)); g.fillRoundedRectangle(r.translated(0, 1.4f), rad); if (down) r = r.translated(0, 1); g.setGradientFill(ColourGradient(f.brighter(ivo ? 0.2f : 0.07f).withAlpha(a), 0, r.getY(), f.darker(0.10f).withAlpha(a), 0, r.getBottom(), false)); g.fillRoundedRectangle(r, rad);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha((ivo ? 0.5f : 0.13f) * a), 0, r.getY(), Colours::white.withAlpha(0.0f), 0, r.getY() + r.getHeight() * 0.7f, false)); g.drawRoundedRectangle(r.reduced(0.5f), rad, 1);
    }
    if (icon == None)
    {
        const bool low = r.getHeight() < 26; auto t = r.reduced(4, 0);
        if (lamp) { const float w = low ? 16.0f : jlimit(12.0f, 30.0f, r.getWidth() * 0.34f), y = r.getBottom() - (low ? 2.4f : 5.0f), s = low ? 1.5f : 2.0f; Path q; q.startNewSubPath(r.getCentreX() - w / 2, y); q.lineTo(r.getCentreX() + w / 2, y); if (hot) strand(g, q, s); else { g.setColour(Colours::black.withAlpha(0.55f)); g.strokePath(q, PathStrokeType(s, PathStrokeType::curved, PathStrokeType::rounded)); } if (r.getHeight() < 32) t.removeFromBottom(3); }
        g.setColour(fg); g.setFont(ui::text(jmin(14.5f, r.getHeight() * 0.56f), 1)); g.drawFittedText(T(getButtonText()), t.toNearestInt(), Justification::centred, 1, 0.7f); return;
    }
    Path q; const auto c = r.getCentre(); const float k = jmin(r.getWidth(), r.getHeight()) * 0.2f; g.setColour(fg);
    switch (icon)
    {
        case Left: q.startNewSubPath(c.x + k * 0.6f, c.y - k); q.lineTo(c.x - k * 0.5f, c.y); q.lineTo(c.x + k * 0.6f, c.y + k); break; case Right: q.startNewSubPath(c.x - k * 0.6f, c.y - k); q.lineTo(c.x + k * 0.5f, c.y); q.lineTo(c.x - k * 0.6f, c.y + k); break;
        case Cross: q.startNewSubPath(c.x - k, c.y - k); q.lineTo(c.x + k, c.y + k); q.startNewSubPath(c.x + k, c.y - k); q.lineTo(c.x - k, c.y + k); break; case Plus: q.startNewSubPath(c.x - k, c.y); q.lineTo(c.x + k, c.y); q.startNewSubPath(c.x, c.y - k); q.lineTo(c.x, c.y + k); break;
        case Heart: q.startNewSubPath(c.x, c.y + k * 1.2f); q.cubicTo(c.x - k * 2.3f, c.y - k * 0.3f, c.x - k * 0.9f, c.y - k * 1.8f, c.x, c.y - k * 0.5f); q.cubicTo(c.x + k * 0.9f, c.y - k * 1.8f, c.x + k * 2.3f, c.y - k * 0.3f, c.x, c.y + k * 1.2f); q.closeSubPath(); if (lit) { g.fillPath(q); return; } break;
        case Undo: case Redo: { const float s = icon == Undo ? 1.0f : -1.0f; q.startNewSubPath(c.x + s * k * 1.1f, c.y + k * 0.9f); q.quadraticTo(c.x + s * k * 1.2f, c.y - k * 0.6f, c.x - s * k * 0.9f, c.y - k * 0.3f); q.startNewSubPath(c.x - s * k * 0.1f, c.y - k * 1.2f); q.lineTo(c.x - s * k * 1.05f, c.y - k * 0.3f); q.lineTo(c.x - s * k * 0.1f, c.y + k * 0.6f); break; }
        case Power: q.addCentredArc(c.x, c.y, k * 1.1f, k * 1.1f, 0, 0.6f, 5.68f, true); q.startNewSubPath(c.x, c.y - k * 1.35f); q.lineTo(c.x, c.y - k * 0.1f); break; default: break;
    }
    g.strokePath(q, PathStrokeType(1.9f, PathStrokeType::curved, PathStrokeType::rounded));
}
void midiMenu(GlutkernProcessor& p, Component& c, int target, int slot, int val)
{
    if (slot >= 0) target = p.switchTarget(slot); if (target == 0) return; const auto* mp = p.mapOf(target); const midi::Map cur = mp ? *mp : midi::Map(); const bool has = mp != nullptr, own = has && cur.only.isNotEmpty(), knob = ! midi::isAction(target) && ! midi::isSwitch(target) && ! (target <= NumGlobals && p.global(target - 1)->isBoolean());
    PopupMenu m; m.addSectionHeader(p.targetName(target) + (has ? ": " + p.mapText(target) + (own ? T(" (nur dieses Preset)") : "") : T(": nicht belegt"))); m.addItem(1, p.learningTarget() == target ? T("Lernen abbrechen") : knob ? T("Lernen: jetzt Regler oder Pedal bewegen") : T("Lernen: jetzt Fußschalter drücken"));
    PopupMenu nums; for (int k = 0; k < 128; k += 16) { PopupMenu x; bool here = false; for (int i = k; i < k + 16; ++i) { midi::Map probe; probe.num = i; probe.uid = -1; const bool me = has && cur.kind == midi::CC && cur.num == i; const auto who = me ? String() : p.shares(probe); here = here || me; x.addItem(1000 + i, "CC " + String(i) + (who.isEmpty() ? String() : "   (" + who + ")"), true, me); } nums.addSubMenu("CC " + String(k) + T(" bis ") + String(k + 15), x, true, nullptr, here); } m.addSubMenu(T("CC-Nummer wählen"), nums);
    if (has) { PopupMenu md; for (int i : knob ? std::vector<int> { midi::Knob, midi::Relative, midi::Press } : std::vector<int> { midi::Press, midi::Release, midi::Every, midi::TapHold, midi::Hold, midi::Short, midi::Long }) if (target == action::Boost || midi::isSwitch(target) || (i != midi::TapHold && (i != midi::Hold || ! midi::isAction(target)))) md.addItem(2000 + i, midi::modeName(i), true, cur.mode == i); m.addSubMenu(T("Auslösen: ") + midi::modeName(cur.mode), md); }
    const int grp = slot >= 0 ? p.groupForSlot(slot) : 0; if (grp != 0) m.addItem(3, T("Für jedes Pedal an dieser Stelle:") + " " + p.targetName(grp), true, target == grp);
    if (has) m.addItem(4, T("Nur in diesem Preset"), p.ownKey().isNotEmpty(), own); m.addSeparator(); if (has) m.addItem(2, T("Zuordnung entfernen"));
    if (p.movable(val)) { const bool any = p.moveOf(val) >= 0, room = p.moveCount() < NumMoves; m.addSeparator(); m.addSectionHeader(T("Von selbst bewegen")); if (any) { m.addItem(5010, T("Bewegung einstellen …"), true, true); m.addItem(5011, T("Bewegung entfernen")); } else { const char* n[] { "Mit einem LFO", "Mit deinem Anschlag", "Mit deiner Lautstärke" }; for (int i = 0; i < 3; ++i) m.addItem(5000 + i, T(n[i]), room); } }
    Component::SafePointer<Component> s(&c);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(slot >= 0 && dynamic_cast<ChainView*>(&c) ? nullptr : &c), [&p, target, slot, s, val](int r) { if (s && r >= 5000) { if (r == 5011) p.removeMove(p.moveOf(val)); else p.moveWish = r == 5010 ? p.moveOf(val) : p.addMove(val, r - 5000); s->repaint(); } else if (s && r != 0) midiPick(p, *s, target, slot, r); });
}
void midiPick(GlutkernProcessor& p, Component& c, int target, int slot, int r)
{
    const auto* mp = p.mapOf(target); const midi::Map cur = mp ? *mp : midi::Map(); const bool has = mp != nullptr, own = has && cur.only.isNotEmpty(); const int grp = slot >= 0 ? p.groupForSlot(slot) : 0; Component::SafePointer<Component> s(&c);
    if (r == 1) p.learn(p.learningTarget() == target ? 0 : target, own); else if (r == 2) p.clearTarget(target); else if (r >= 2000) p.assign(target, cur.kind, cur.num, r - 2000, own); else if (r >= 1000) p.assign(target, midi::CC, r - 1000, has ? cur.mode : -1, own);
    else if (r == 4) { p.clearTarget(target); p.assign(target, cur.kind, cur.num, cur.mode, ! own); }
    else if (r == 3) { const int to = target == grp ? p.targetForValue(onOf(slot)) : grp; if (has) { p.clearTarget(target); p.assign(to, cur.kind, cur.num, cur.mode, own); } else p.learn(to); }
    if (p.onMaps) p.onMaps(); if (s) s->repaint();   // onMaps baut die MIDI-Seite neu auf, der angeklickte Knopf kann danach weg sein
}

// ---- Regler
void Dial::set(RangedAudioParameter* a, const String& n, const Spec* s, int t, Colour c) { if (dragging && par) { par->endChangeGesture(); dragging = false; } par = a; name = n; spec = s; target = t; col = c; shown = moved = -1; val = -1; for (int i = 0; i < NumVals && a; ++i) if (p.value(i) == a) val = i; setTitle(n); repaint(); }
float Dial::wander() const { if (! par || val < 0) return -1; const float w = p.movedTo(val); return w < 0 || val < MixBase ? w : par->convertTo0to1(fromWay(val, w)); }
StringArray Dial::choices() const { if (spec) return spec->choices ? spec->shownList() : StringArray(); if (auto* c = dynamic_cast<AudioParameterChoice*>(par)) { auto x = c->choices; for (auto& q : x) q = T(lang::key(q)); return x; } if (par && par->isBoolean()) return { T("Aus"), T("An") }; return {}; }
String Dial::valueText() const { if (! par) return {}; if (spec) return spec->text(par->getValue()); const auto c = choices(); return c.isEmpty() ? par->getCurrentValueAsText() : c[roundToInt(par->getValue() * float(c.size() - 1))]; }
// Klein nach gross um eine Mitte: nur wenn beide Seiten etwa gleich weit reichen. Pegel von -60 bis +6 fuellen sich dagegen von links.
static bool centred(float lo, float hi) { return lo < 0 && hi > 0 && -lo < hi * 3.5f && hi < -lo * 3.5f; }
Rectangle<float> Dial::choiceArea() const { const int n = choices().size(), cols = n > 5 ? 2 : 1, rows = (n + cols - 1) / cols; auto r = getLocalBounds().toFloat(); r.removeFromTop(jlimit(12.0f, 15.0f, r.getHeight() * 0.12f) + 5); return r.withSizeKeepingCentre(jmin(r.getWidth() - 4, cols == 2 ? 164.0f : 128.0f), jmin(26.0f, r.getHeight() / float(jmax(2, rows))) * float(rows)); }
Rectangle<float> Dial::choiceCell(int i) const { const int n = choices().size(), cols = n > 5 ? 2 : 1, rows = (n + cols - 1) / cols; const auto a = choiceArea(); const float w = a.getWidth() / float(cols), h = a.getHeight() / float(rows); return { a.getX() + w * float(i / rows), a.getY() + h * float(i % rows), w, h }; }
void Dial::refresh() { if (par && (std::abs(par->getValue() - shown) > 1e-5f || std::abs(wander() - moved) > 0.003f)) repaint(); }
void Dial::paint(Graphics& g)
{
    if (! par) return; const float v = shown = par->getValue(); moved = wander(); auto r = getLocalBounds().toFloat(); const bool over = isMouseOver() || dragging, learning = p.learningTarget() == target && target != 0; const auto ch = choices(); const auto nameCol = learning ? glow : soft; const String label = learning ? T("MIDI …") : name;
    if (bar)
    {
        auto top = r.removeFromTop(15); const auto wide = [](const String& q) { return GlyphArrangement::getStringWidth(text(12, 1), q); }; const float room = top.getWidth() - (ch.isEmpty() ? wide(valueText()) + 4 : 0), need = wide(label);      // die Schrift unter Windows laeuft breiter
        put(g, label, top, need > room ? jmax(9.0f, 12 * room / need) : 12, 1, nameCol); if (ch.isEmpty()) put(g, valueText(), top, 12, 1, over ? paper : soft, Justification::centredRight); r = r.reduced(0, 2);
        if (! ch.isEmpty()) { recess(g, r.withTrimmedBottom(1), 3); put(g, ch[roundToInt(v * float(ch.size() - 1))], r.reduced(8, 0), 13, 1, paper); return; }
        const auto t = r.withSizeKeepingCentre(r.getWidth(), 4); recess(g, t, 2); const bool two = par->getNormalisableRange().start < 0 && par->getNormalisableRange().end > 0; const auto X = [&](float n) { return t.getX() + 5 + (t.getWidth() - 10) * n; }; const float n0 = two ? X(par->convertTo0to1(0)) : 0, z = centred(par->getNormalisableRange().start, par->getNormalisableRange().end) ? n0 : t.getX() + 2, x = X(v); if (two) { g.setColour(soft.withAlpha(0.7f)); g.fillRect(n0 - 0.5f, t.getY() - 5, 1.0f, 3.0f); }
        if (std::abs(x - z) > 5) { Path q; q.startNewSubPath(z, t.getCentreY()); q.lineTo(x, t.getCentreY()); strand(g, q, 1.8f, 0.9f); }
        const auto k = Rectangle<float>(11, 15).withCentre({ x, t.getCentreY() }); g.setColour(Colours::black.withAlpha(0.40f)); g.fillRoundedRectangle(k.translated(0, 1.4f), 3.5f); g.setGradientFill(ColourGradient(over ? Colours::white : paper, 0, k.getY(), ivory.darker(0.20f), 0, k.getBottom(), false)); g.fillRoundedRectangle(k, 3.5f); g.setColour(night.withAlpha(0.75f)); g.fillRect(x - 0.6f, k.getY() + 4, 1.2f, k.getHeight() - 8); if (moved >= 0) lampDot(g, { X(moved), t.getCentreY() + 9 }, 2.4f, true, glow); return;
    }
    const float lh = jlimit(12.0f, 15.0f, r.getHeight() * 0.12f); auto cap = r.removeFromTop(lh + 5); put(g, label, cap, lh, 1, nameCol, Justification::centred);
    if (ch.size() > 7)
    {
        const auto box = r.withSizeKeepingCentre(jmin(r.getWidth() - 4, 168.0f), 32); recess(g, box, 4); put(g, ch[roundToInt(v * float(ch.size() - 1))], box.reduced(10, 0).withTrimmedRight(14), 14, 1, over ? glow : paper, Justification::centredLeft); Path t; const auto c = Point<float>(box.getRight() - 14, box.getCentreY()); t.addTriangle(c.x - 4.5f, c.y - 2.5f, c.x + 4.5f, c.y - 2.5f, c.x, c.y + 3.5f); g.setColour(soft); g.fillPath(t); return;
    }
    if (! ch.isEmpty())
    {
        const int i = roundToInt(v * float(ch.size() - 1)); const auto box = choiceArea(); recess(g, box, 4);
        for (int k = 0; k < ch.size(); ++k) { const auto c = choiceCell(k); if (k == i) { g.setColour(ivory); g.fillRoundedRectangle(c.reduced(2), 3); } put(g, ch[k], c.reduced(3, 0), jmin(13.0f, c.getHeight() * 0.62f), 1, k == i ? night : soft, Justification::centred); } return;
    }
    auto val = r.removeFromBottom(lh + 6); put(g, valueText(), val, lh + 1, 1, over ? glow : paper, Justification::centred);
    // Wert als Gluehfaden in einer Rille, so wie das Zeichen: Bogen und Zeiger. Ist der Baustein aus, bleibt der Faden dunkel.
    const float d = jmin(r.getWidth() - 10, r.getHeight() - 6); const auto c = r.getCentre().translated(0, 3); const float R = d / 2, a0 = -2.36f, a1 = 2.36f, a = a0 + (a1 - a0) * v; const bool bi = spec ? spec->lo < 0 && spec->hi > 0 : par->getNormalisableRange().start < 0 && par->getNormalisableRange().end > 0; const float zero = bi ? (spec ? spec->norm(0) : par->convertTo0to1(0)) : 0, z0 = a0 + (a1 - a0) * zero, z = (spec ? centred(spec->lo, spec->hi) : centred(par->getNormalisableRange().start, par->getNormalisableRange().end)) ? z0 : a0, gr = R * 0.94f, gw = jlimit(3.0f, 6.0f, R * 0.09f);
    const auto arc = [&](float from, float to) { Path q; q.addCentredArc(c.x, c.y, gr, gr, 0, jmin(from, to), jmax(from, to), true); return q; }; const auto groove = arc(a0, a1); const PathStrokeType pen(gw, PathStrokeType::curved, PathStrokeType::rounded); g.setColour(Colours::white.withAlpha(0.10f)); g.strokePath(groove, pen, AffineTransform::translation(0, 1)); g.setColour(night); g.strokePath(groove, pen);
    if (bi) { g.setColour(soft); g.drawLine({ c.getPointOnCircumference(gr + gw * 0.9f, z0), c.getPointOnCircumference(gr + gw * 0.9f + jmax(3.0f, R * 0.07f), z0) }, 1.6f); } if (std::abs(a - z) > 0.03f) { if (awake) strand(g, arc(z, a), gw * 0.46f); else { g.setColour(soft.withAlpha(0.45f)); g.strokePath(arc(z, a), PathStrokeType(gw * 0.42f, PathStrokeType::curved, PathStrokeType::rounded)); } }
    const float k = R * 0.76f; const auto e = [&](float f) { return Rectangle<float>(k * 2 * f, k * 2 * f).withCentre(c); }; { const auto s = c.translated(0, k * 0.20f); ColourGradient sh(Colours::black.withAlpha(0.55f), s.x, s.y, Colours::black.withAlpha(0.0f), s.x + k * 1.22f, s.y, true); sh.addColour(0.72, Colours::black.withAlpha(0.50f)); g.setGradientFill(sh); g.fillEllipse(e(1.22f).translated(0, k * 0.20f)); }
    Path sk; for (int i = 0; i < 144; ++i) { const auto q = c.getPointOnCircumference(k * (1.0f - 0.014f * (1 + std::cos(float(i) * MathConstants<float>::twoPi / 6))), a + float(i) * MathConstants<float>::twoPi / 144); if (i) sk.lineTo(q); else sk.startNewSubPath(q); } sk.closeSubPath(); g.setGradientFill(ColourGradient(Colour(over ? 0xff57564f : 0xff484742), c.x, c.y - k, Colour(0xff0f0f0e), c.x, c.y + k, false)); g.fillPath(sk);
    g.setGradientFill(ColourGradient(Colour(0xff1b1a19), c.x, c.y - k * 0.8f, Colour(0xff3a3935), c.x, c.y + k * 0.8f, false)); g.fillEllipse(e(0.80f)); const auto cp = awake ? col.withMultipliedSaturation(0.92f) : col.withMultipliedSaturation(0.45f).withMultipliedBrightness(0.62f); g.setGradientFill(ColourGradient(cp.brighter(0.34f), c.x, c.y - k * 0.72f, cp.darker(0.34f), c.x, c.y + k * 0.72f, false)); g.fillEllipse(e(0.74f)); g.setGradientFill(ColourGradient(cp.darker(0.10f), c.x, c.y - k * 0.66f, cp.brighter(0.12f), c.x, c.y + k * 0.66f, false)); g.fillEllipse(e(0.68f));
    { const float w = jmax(2.4f, R * 0.062f); Path q; q.startNewSubPath(c.getPointOnCircumference(k * 0.36f, a)); q.lineTo(c.getPointOnCircumference(k * 0.90f, a)); g.setColour(Colours::black.withAlpha(0.35f)); g.strokePath(q, PathStrokeType(w, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(0, w * 0.4f)); g.setColour(paper); g.strokePath(q, PathStrokeType(w, PathStrokeType::curved, PathStrokeType::rounded)); }
    if (moved >= 0)      // bewegter Regler: Kappe und Faden zeigen die Stellung, der duenne Bogen den Weg und das Licht, wo er gerade klingt
    {
        const int id = this->val; const auto m = p.moveReach(id); const auto spot = [&](float d) { const float n = jlimit(0.0f, 1.0f, toWay(id, id < MixBase ? v : par->convertFrom0to1(v)) + d); return a0 + (a1 - a0) * (id < MixBase ? n : par->convertTo0to1(fromWay(id, n))); }; Path q; const float ro = R * 1.06f; q.addCentredArc(c.x, c.y, ro, ro, 0, spot(m.getStart()), spot(m.getEnd()), true); g.setColour(glow.withAlpha(0.75f)); g.strokePath(q, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded)); lampDot(g, c.getPointOnCircumference(ro, a0 + (a1 - a0) * moved), jlimit(2.4f, 3.6f, R * 0.055f), true, glow);
    }
}
void Dial::pickChoice(int i) { const int n = choices().size(); if (n < 2) return; par->beginChangeGesture(); par->setValueNotifyingHost(float(jlimit(0, n - 1, i)) / float(n - 1)); par->endChangeGesture(); repaint(); }
void Dial::mouseDown(const MouseEvent& e)
{
    if (! par) return; if (e.mods.isPopupMenu()) { midiMenu(p, *this, target, -1, val); return; } const auto ch = choices();
    if (! ch.isEmpty())
    {
        if (bar || ch.size() > 7)
        {
            // Lange Listen als Menue, bei Amps und Boxen getrennt nach neuen und klassischen Stimmen
            PopupMenu m; const int now = roundToInt(par->getValue() * float(ch.size() - 1)), old = ch.size() == info(TTube).k[6].count() ? 7 : ch.size() == info(TCab).k[0].count() ? 6 : 0; const auto add = [&](int i) { m.addItem(i + 1, ch[i], true, i == now); };
            if (old) { m.addSectionHeader(T("Nach Vorbild")); for (int i = old; i < ch.size(); ++i) { if (i > old && (i - old) % 13 == 0) m.addColumnBreak(); add(i); } m.addSeparator(); m.addSectionHeader("Glutkern"); for (int i = 0; i < old; ++i) add(i); } else for (int i = 0; i < ch.size(); ++i) add(i);
            Component::SafePointer<Dial> s(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(this), [s](int r) { if (s && r > 0) s->pickChoice(r - 1); }); return;
        }
        for (int i = 0; i < ch.size(); ++i) if (choiceCell(i).contains(e.position)) pickChoice(i); return;
    }
    start = par->getValue(); dragging = true; par->beginChangeGesture(); repaint();
}
void Dial::mouseDrag(const MouseEvent& e) { if (! dragging) return; const float d = bar ? float(e.getDistanceFromDragStartX()) / float(getWidth()) : float(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 1200.0f : 220.0f); par->setValueNotifyingHost(jlimit(0.0f, 1.0f, start + d)); repaint(); }
void Dial::mouseUp(const MouseEvent&) { if (dragging) { dragging = false; par->endChangeGesture(); repaint(); } }
void Dial::mouseDoubleClick(const MouseEvent&) { if (! par || ! choices().isEmpty()) return; par->beginChangeGesture(); par->setValueNotifyingHost(spec ? spec->norm(spec->def) : par->getDefaultValue()); par->endChangeGesture(); repaint(); }
void Dial::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w) { if (! par || dragging || ! choices().isEmpty()) return; par->beginChangeGesture(); par->setValueNotifyingHost(jlimit(0.0f, 1.0f, par->getValue() + (w.isReversed ? -w.deltaY : w.deltaY) * 0.12f)); par->endChangeGesture(); repaint(); }

// ---- Zahlenfeld
int Stepper::part(Point<float> q) const { return ! getLocalBounds().toFloat().contains(q) ? -1 : q.x < 28 ? 0 : q.x > float(getWidth()) - 28 ? 2 : 1; }
String Stepper::shownText() const { const double v = now(); if (index == GTempo) return String(v, std::abs(v - std::round(v)) > 0.04 ? 1 : 0) + (p.tempoFromHost() ? " DAW" : " BPM"); return (v > 0 ? "+" : v < 0 ? U8("−") : String()) + String(std::abs(roundToInt(v))) + " " + T("HT"); }
void Stepper::refresh() { if (const auto t = shownText(); t != seen) { seen = t; repaint(); } }
void Stepper::paint(Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(0, 1); recess(g, r, 3); const bool lit = index == GTranspose && std::abs(now()) > 0.5; const float y = r.getCentreY(); for (int i : { 0, 2 }) { const float x = i ? r.getRight() - 14 : r.getX() + 14; const auto b = Rectangle<float>(24, r.getHeight() - 6).withCentre({ x, y }); g.setColour(raised.brighter(hover == i ? 0.3f : 0.1f)); g.fillRoundedRectangle(b, 2.5f); g.setColour(paper); g.drawLine(x - 4.5f, y, x + 4.5f, y, 1.7f); if (i) g.drawLine(x, y - 4.5f, x, y + 4.5f, 1.7f); }
    put(g, shownText(), r.reduced(29, 0), 15.5f, 1, lit ? glow : hover == 1 ? Colours::white : paper, Justification::centred);
}
void Stepper::mouseMove(const MouseEvent& e) { const int h = part(e.position); if (h != hover) { hover = h; repaint(); } setMouseCursor(h == 1 ? MouseCursor::IBeamCursor : MouseCursor::PointingHandCursor); }
void Stepper::mouseDown(const MouseEvent& e) { if (e.mods.isPopupMenu()) { midiMenu(p, *this, index + 1); return; } start = now(); dragged = false; if (const int k = part(e.position); k == 0 || k == 2) { set(std::round(start) + (k - 1)); repaint(); } }
void Stepper::mouseDrag(const MouseEvent& e) { if (e.mods.isPopupMenu() || part(e.mouseDownPosition) != 1) return; const double d = double(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (index == GTempo ? 3.0 : 12.0); if (! dragged && e.getDistanceFromDragStart() < 4) return; dragged = true; set(std::round(start + d)); repaint(); }
void Stepper::mouseUp(const MouseEvent& e) { if (! e.mods.isPopupMenu() && ! dragged && part(e.mouseDownPosition) == 1) type(); }
void Stepper::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w) { if (w.isInertial) return; wheel += (w.isReversed ? -w.deltaY : w.deltaY) * (index == GTempo ? 12 : 5); if (const int k = int(wheel)) { wheel -= k; set(std::round(now()) + k); repaint(); } }
void Stepper::type()
{
    edit = std::make_unique<TextEditor>(); edit->setBounds(getLocalBounds().reduced(28, 2)); edit->setFont(ui::text(16, 1)); edit->setJustification(Justification::centred); edit->setInputRestrictions(6, "0123456789.,+-"); edit->setColour(TextEditor::backgroundColourId, night); edit->setColour(TextEditor::textColourId, glow); edit->setColour(TextEditor::outlineColourId, ember); edit->setColour(TextEditor::focusedOutlineColourId, ember); addAndMakeVisible(*edit);
    const double v = now(); edit->setText(String(v, std::abs(v - std::round(v)) > 0.04 ? 1 : 0), dontSendNotification); edit->onReturnKey = [this] { commit(); }; edit->onFocusLost = [this] { commit(); }; edit->onEscapeKey = [this] { if (edit) edit->setText({}, dontSendNotification); commit(); }; edit->grabKeyboardFocus(); edit->selectAll();
}
void Stepper::commit()
{
    if (! edit) return; const auto t = edit->getText().replaceCharacter(',', '.').trim(); std::shared_ptr<TextEditor> old(edit.release()); old->onFocusLost = nullptr; old->setVisible(false); MessageManager::callAsync([old] {});   // erst nach dem eigenen Rueckruf loeschen
    if (t.containsAnyOf("0123456789")) set(t.getDoubleValue()); repaint();
}

// ---- Signalkette
ChainView::ChainView(GlutkernProcessor& pr) : p(pr), semis(pr, GTranspose, [&pr](double v) { pr.setTranspose(roundToInt(v)); }), bpm(pr, GTempo, [&pr](double v) { pr.setTempo(v); }), gateThr(pr), gateRel(pr) { for (auto* c : std::initializer_list<Component*> { &shift, &semis, &bpm, &tuning }) addAndMakeVisible(c); tuning.onClick = [this] { if (openTune) openTune(); }; tuning.menu = [this] { midiMenu(p, tuning, action::TuneToggle); }; tuning.setTooltip(T("Du spielst in E-Standard, Glutkern klingt tiefer. Gehört zum Preset.")); for (auto* b : { &compare, &sideA, &sideB, &abMore }) { addChildComponent(b); b->menu = [this, b] { if (b == &abMore) compareMenu(); else midiMenu(p, *b, action::CompareSwitch); }; } compare.setTooltip(T("Vergleicht zwei Einstellungen bei gleicher Lautstärke")); compare.onClick = [this] { p.compareStart(); grabKeyboardFocus(); }; sideA.onClick = [this] { p.compareTo(0); grabKeyboardFocus(); }; sideB.onClick = [this] { p.compareTo(1); grabKeyboardFocus(); }; abMore.onClick = [this] { compareMenu(); }; shift.lamp = true; shift.onClick = [this] { p.perform(action::TransToggle); }; shift.menu = [this] { midiMenu(p, shift, action::TransToggle); }; shift.setTooltip(T("Verschiebt die ganze Gitarre in Halbtönen, für alle Presets. Der Tuner hört weiter die echte Stimmung.")); setWantsKeyboardFocus(true); addAndMakeVisible(split); split.lamp = gate.lamp = denoise.lamp = true; addAndMakeVisible(denoise); denoise.onClick = [this] { auto* q = p.global(GDenoise); q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f); }; denoise.menu = [this] { midiMenu(p, denoise, GDenoise + 1); }; addAndMakeVisible(humMore); humMore.setTooltip(T("Netzbrummen abziehen und neu lernen")); humMore.onClick = humMore.menu = [this] { humMenu(); }; denoise.setTooltip(T("Blendet dein Grundrauschen in Spielpausen aus und zieht Netzbrummen auch beim Spielen ab. Töne klingen frei aus.")); split.onClick = [this] { const bool ok = p.setSplit(! p.chain().split); rebuild(); if (! ok) AlertWindow::showAsync(MessageBoxOptions().withTitle(T("Kette voll")).withMessage(T("Für eine Kopie von Amp und Box sind nicht genug der 16 Plätze frei. Weg B ist deshalb leer.")).withButton("OK"), nullptr); }; split.setTooltip(T("Teilt das Signal auf zwei parallele Wege, z. B. für zwei Amps"));
    addAndMakeVisible(boards); boards.lamp = true; boards.setTooltip(T("Effekte zusammen sichern und in jedes Preset ziehen")); boards.onClick = [this] { if (openBoards) openBoards(-1); };
    addAndMakeVisible(gate); gate.onClick = [this] { auto* q = p.global(GGate); q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f); }; gate.menu = [this] { midiMenu(p, gate, GGate + 1); }; gate.setTooltip(T("Gilt für alle Presets, sitzt direkt am Eingang. Ein eigenes Gate pro Sound setzt du mit + in die Kette."));
    for (auto* d : { &gateThr, &gateRel }) { d->bar = true; addAndMakeVisible(d); } gateThr.set(p.global(GGateThr), T("Schwelle"), nullptr, GGateThr + 1, glow); gateRel.set(p.global(GGateRel), T("Ausklang"), nullptr, GGateRel + 1, glow); }
void ChainView::rebuild()
{
    tiles.clear(); gaps.clear(); wire.clear(); hover = hoverTag = hoverGap = -1; seen = p.structure(); const auto& c = p.chain(); split.look(c.split); split.setBounds(getWidth() - 122, 12, 106, 28); compare.setBounds(1052, 12, 98, 28); sideA.setBounds(1052, 12, 34, 28); sideB.setBounds(1088, 12, 34, 28); abMore.setBounds(1124, 12, 28, 28); denoise.setBounds(16, 12, 118, 28); humMore.setBounds(138, 12, 28, 28); gate.setBounds(176, 12, 118, 28); gateThr.setBounds(306, 10, 104, 30); gateRel.setBounds(422, 10, 104, 30); shift.setBounds(560, 12, 132, 28); semis.setBounds(698, 11, 118, 30); tuning.setBounds(822, 12, 72, 28); bpm.setBounds(900, 11, 140, 30);
    const float W = float(getWidth()) - 116; const int ab = c.split ? jmax(1, jmax((int) c.lane[LaneA].size(), (int) c.lane[LaneB].size())) : 0, cols = jmax(1, (int) c.lane[Pre].size() + ab + (c.split ? (int) c.lane[Post].size() : 0)); const float extra = c.split ? 130.0f : 0.0f;
    const float pitch = jmin(150.0f, (W - extra) / float(cols)), tw = pitch - jmin(28.0f, pitch * 0.23f), th = jmin(tw * 1.20f, c.split ? (float(getHeight()) - 137) / 2 : jmin(172.0f, float(getHeight()) - 150)), yA = 64.5f + th / 2, yB = yA + th + 47, midY = c.split ? (yA + yB) / 2 : float(getHeight()) * 0.53f; mid = midY; const float total = pitch * float(cols) + extra; float x = jmax(58.0f, (float(getWidth()) - total) / 2);
    const float inX = x - 34; wire.startNewSubPath(inX, midY);
    const auto lay = [&](int l, float x0, float y) { const int n = (int) c.lane[l].size(); gaps.push_back({ l, 0, { x0, y } }); for (int i = 0; i < n; ++i) { const float cx = x0 + pitch * (float(i) + 0.5f); tiles.push_back({ c.lane[l][(size_t) i], l, i, Rectangle<float>(tw, th).withCentre({ cx, y }) }); gaps.push_back({ l, i + 1, { x0 + pitch * float(i + 1), y } }); } };
    lay(Pre, x, midY); x += pitch * float(c.lane[Pre].size()); splitter = mixer = {};
    if (c.split)
    {
        const float sx = x + 20, lx = x + 58, mx = lx + pitch * float(ab) + 40; splitter = Rectangle<float>(18, 18).withCentre({ sx, midY }); wire.lineTo(sx, midY);
        for (float y : { yA, yB }) { Path q; q.startNewSubPath(sx, midY); q.cubicTo(sx + 26, midY, sx + 8, y, lx - 8, y); q.lineTo(mx - 38, y); q.cubicTo(mx - 6, y, mx - 26, midY, mx, midY); wire.addPath(q); } lay(LaneA, lx, yA); lay(LaneB, lx, yB); mixer = Rectangle<float>(52, 52).withCentre({ mx, midY }); x = mx + 32; wire.startNewSubPath(mx, midY); lay(Post, x, midY); x += pitch * float(c.lane[Post].size());
    }
    wire.lineTo(x + 34, midY); if (selected >= 0 && c.slot[selected].type < 0) selected = -1; if (selected == Mixer && ! c.split) selected = -1; marks.erase(std::remove_if(marks.begin(), marks.end(), [&](int s) { return c.slot[s].type < 0 || c.slot[s].type != markType[s]; }), marks.end()); boards.setBounds(getWidth() - 134, getHeight() - 36, 118, 26); repaint();
}
int ChainView::aimGap() const
{
    for (size_t i = 0; i < gaps.size(); ++i) if (gaps[i].lane == aimLane && gaps[i].index == aimIndex) return (int) i; int at = (int) p.chain().lane[Pre].size(); for (auto& t : tiles) if (t.lane == Pre && info(p.chain().slot[t.slot].type).cat == CatAmp) at = jmin(at, t.index);
    for (size_t i = 0; i < gaps.size(); ++i) if (gaps[i].lane == Pre && gaps[i].index == at) return (int) i; return 0;
}
int ChainView::tileAt(Point<float> q) const { for (size_t i = 0; i < tiles.size(); ++i) if (tiles[i].r.expanded(3, 14).contains(q)) return (int) i; return -1; }
int ChainView::gapAt(Point<float> q, float reach) const { int b = -1; float d = reach; for (size_t i = 0; i < gaps.size(); ++i) { const auto v = gaps[i].c - q; const float e = std::sqrt(v.x * v.x + v.y * v.y * 0.6f); if (e < d) { d = e; b = (int) i; } } return b; }
// Schild ueber jedem Baustein: der Fussschalter, der ihn an- und ausschaltet
Rectangle<float> ChainView::tag(const Tile& t) const { const int ct = info(p.chain().slot[t.slot].type).cat; const float h = ct == CatAmp ? jmin(t.r.getHeight(), t.r.getWidth() * 0.78f) : ct == CatCab ? jmin(t.r.getWidth(), t.r.getHeight()) : t.r.getHeight(); return Rectangle<float>(jmin(62.0f, t.r.getWidth()), 17).withCentre({ t.r.getCentreX(), t.r.getCentreY() - h / 2 - 13 }); }
int ChainView::tagAt(Point<float> q) const { for (size_t i = 0; i < tiles.size(); ++i) if (tag(tiles[i]).expanded(3, 3).contains(q)) return (int) i; return -1; }
Rectangle<float> ChainView::bin() const { return Rectangle<float>(210, 34).withCentre({ float(getWidth()) / 2, float(getHeight()) - 24 }); }
void ChainView::paint(Graphics& g)
{
    auto r = getLocalBounds().toFloat().withTrimmedBottom(1); once(g, getLocalBounds().toFloat(), 71, [r](Graphics& g) { recess(g, r, 6); Path q; q.addRoundedRectangle(r, 8); g.setColour(Colour(0xff1f2826)); g.fillPath(q); g.setGradientFill(ColourGradient(Colour(0xff33413d), r.getCentreX(), r.getCentreY(), Colour(0x0033413d), r.getCentreX() + r.getWidth() * 0.55f, r.getCentreY(), true)); g.fillPath(q); tex(g, felt(), q, 0.75f, 0.45f); g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.42f), 0, r.getY(), Colours::black.withAlpha(0.0f), 0, r.getY() + 14, false)); g.fillPath(q); });
    // Patchkabel
    const auto st = [](float w) { return PathStrokeType(w, PathStrokeType::curved, PathStrokeType::rounded); }; g.setColour(Colours::black.withAlpha(0.35f)); g.strokePath(wire, st(7), AffineTransform::translation(0, 4)); put(g, T("Songtempo"), { 822, 12, 70, 28 }, 14, 1, soft, Justification::centredRight); g.setColour(Colour(0xff0f1211)); g.strokePath(wire, st(7)); g.setColour(Colours::white.withAlpha(0.16f)); g.strokePath(wire, st(1.4f), AffineTransform::translation(0, -1.8f)); if (power > 0.02f) { g.setColour(glow.withAlpha(0.55f * power)); g.strokePath(wire, st(1.6f)); }
    if (! tiles.empty() || ! gaps.empty()) { const auto b = wire.getBounds(); const float y = mid; for (auto [x, t] : { std::pair<float, String>{ b.getX(), T("Gitarre") }, { b.getRight(), T("Ausgang") } }) { Path nut; nut.addPolygon({ x, y }, 6, 12, 0.3f); g.setColour(Colour(0xffa5aba4)); g.fillPath(nut); g.setColour(Colour(0xffdfe2dc)); g.fillEllipse(Rectangle<float>(16, 16).withCentre({ x, y })); g.setColour(Colour(0xff0e1110)); g.fillEllipse(Rectangle<float>(9, 9).withCentre({ x, y })); put(g, t, Rectangle<float>(70, 16).withCentre({ x, y + 23 }), 12.5f, 1, soft, Justification::centred); } }
    if (p.chain().split) { g.setColour(paper); g.fillEllipse(splitter); g.setColour(selected == Mixer ? ivory : raised.brighter(0.15f)); g.fillEllipse(mixer); g.setColour(selected == Mixer ? night : line.brighter(0.4f)); g.drawEllipse(mixer.reduced(1), 1.5f); put(g, "Mix", mixer, 14, 2, selected == Mixer ? night : paper, Justification::centred); const auto la = gaps; for (auto& q : la) if (q.index == 0 && (q.lane == LaneA || q.lane == LaneB)) put(g, q.lane == LaneA ? "A" : "B", Rectangle<float>(20, 20).withCentre(q.c.translated(-6, -20)), 15, 2, soft, Justification::centred); }
    for (size_t i = 0; i < gaps.size(); ++i) if (dragSlot < 0 && ! carried) { const bool aim = picking && (int) i == aimGap(), h = (int) i == hoverGap || aim; if (aim) { g.setColour(glow.withAlpha(0.3f)); g.fillEllipse(Rectangle<float>(34, 34).withCentre(gaps[i].c)); } g.setColour(aim ? glow : h ? ivory : Colour(0xff4a5853)); g.fillEllipse(Rectangle<float>(h ? 24.0f : 14.0f, h ? 24.0f : 14.0f).withCentre(gaps[i].c)); g.setColour(h ? night : paper); const float k = h ? 6.0f : 3.4f; g.drawLine(gaps[i].c.x - k, gaps[i].c.y, gaps[i].c.x + k, gaps[i].c.y, h ? 2.2f : 1.3f); g.drawLine(gaps[i].c.x, gaps[i].c.y - k, gaps[i].c.x, gaps[i].c.y + k, h ? 2.2f : 1.3f); }
    const auto tile = [&](const Tile& t, Rectangle<float> a, float alpha)
    {
        const int ty = p.chain().slot[t.slot].type; if (ty < 0) return; const bool on = p.valueNow(onOf(t.slot)) > 0.5f, sel = selected == t.slot, err = p.blockError(t.slot).isNotEmpty(); float v[NumKnobs]; for (int k = 0; k < NumKnobs; ++k) v[k] = p.valueNow(knobOf(t.slot, k)); if (alpha < 1) g.beginTransparencyLayer(alpha); const int ct = info(ty).cat; const auto body = a.withSizeKeepingCentre(a.getWidth(), ct == CatAmp ? jmin(a.getHeight(), a.getWidth() * 0.78f) : ct == CatCab ? jmin(a.getWidth(), a.getHeight()) : a.getHeight());
        if (sel) { const auto m = Rectangle<float>(a.getWidth() * 0.34f, 3).withCentre({ a.getCentreX(), body.getBottom() + 8 }); const float hw = body.getWidth() * 0.86f, hh = body.getHeight() * 0.5f + 34; { Graphics::ScopedSaveState ss(g); g.addTransform(AffineTransform::scale(1, hh / hw, body.getCentreX(), body.getCentreY())); ColourGradient l(glow.withAlpha(0.34f), body.getCentreX(), body.getCentreY(), glow.withAlpha(0.0f), body.getCentreX() + hw, body.getCentreY(), true); l.addColour(0.55, glow.withAlpha(0.20f)); g.setGradientFill(l); g.fillEllipse(Rectangle<float>(hw * 2, hw * 2).withCentre(body.getCentre())); } Path q; q.startNewSubPath(m.getX(), m.getCentreY()); q.lineTo(m.getRight(), m.getCentreY()); strand(g, q, 2.0f); }
        if (picking && isMarked(t.slot)) { const auto q = body.expanded(jmin(6.0f, a.getWidth() * 0.08f), 6); g.setColour(glow.withAlpha(0.16f)); g.fillRoundedRectangle(q, 7); g.setColour(glow); g.drawRoundedRectangle(q, 7, 2); }
        drawGear(g, a, ty, on, v, level[t.slot]); const auto f = p.chain().slot[t.slot].file; const String n = (ty == TNam || ty == TCab || ty == TMatch) && f.isNotEmpty() ? library::prettyName(library::named(f)) + (p.chain().slot[t.slot].file2.isNotEmpty() ? " + B" : "") : listVoice(ty) >= 0 ? caption(p, t.slot) : voiced(p, t.slot);
        { const int goal = p.switchTarget(t.slot); const auto txt = p.mapText(goal); const auto q = tag(t).translated(a.getX() - t.r.getX(), a.getY() - t.r.getY()); const bool lern = p.learningTarget() != 0 && p.learningTarget() == goal, ho = hoverTag >= 0 && tiles[(size_t) hoverTag].slot == t.slot; if (lern || txt.isNotEmpty()) { g.setColour(lern ? glow : ho ? Colours::white : ivory.withAlpha(on ? 1.0f : 0.6f)); g.fillRoundedRectangle(q, 3); put(g, lern ? T("Drücken …") : txt, q, 12.5f, 2, night, Justification::centred); } else if (dragSlot < 0 && (sel || hover >= 0 && tiles[(size_t) hover].slot == t.slot || ho)) { g.setColour(ho ? paper : soft.withAlpha(0.7f)); g.drawRoundedRectangle(q.reduced(0.5f), 3, 1); put(g, "+ MIDI", q, 12, 1, ho ? paper : soft, Justification::centred); } }
        if (listVoice(ty) >= 0 || err || ty == TNam || (ty == TMatch && f.isNotEmpty())) put(g, n, Rectangle<float>(a.getWidth() + 18, 17).withCentre({ a.getCentreX(), body.getBottom() + 21 }), 13.0f, 1, err ? warn : on ? paper : soft.withAlpha(0.7f), Justification::centred); if (alpha < 1) g.endTransparencyLayer();
    };
    for (auto& t : tiles) tile(t, t.r, t.slot == dragSlot && moved ? 0.25f : 1.0f);
    if (carried && dropGap >= 0) { g.setColour(glow); g.fillRoundedRectangle(Rectangle<float>(5, 86).withCentre(gaps[(size_t) dropGap].c), 2.5f); }
    if (dragSlot >= 0 && moved)
    {
        if (dropGap >= 0) { const auto c = gaps[(size_t) dropGap].c; g.setColour(glow); g.fillRoundedRectangle(Rectangle<float>(5, 86).withCentre(c), 2.5f); } const auto b = bin(); const bool in = b.contains(at); g.setColour(in ? ivory : raised.brighter(0.1f)); g.fillRoundedRectangle(b, 3); put(g, T("Hier ablegen: entfernen"), b, 13, 1, in ? night : soft, Justification::centred); for (auto& t : tiles) if (t.slot == dragSlot) tile(t, t.r.withCentre(at), 0.94f);
    }
    else if (abText.isNotEmpty()) put(g, abText, Rectangle<float>(18, float(getHeight()) - 25, float(getWidth()) - 170, 18), 13, 1, glow);
    else put(g, picking ? T("Klick markiert Effekte für ein Pedalboard. Ein Klick auf + legt fest, wo der Doppelklick einsetzt.") : tiles.empty() ? T("Klick auf +, um den ersten Baustein einzusetzen") : T("Ziehen sortiert um, Doppelklick schaltet an und aus, das Schild darüber legt einen Fußschalter fest."), Rectangle<float>(18, float(getHeight()) - 25, float(getWidth()) - 170, 18), 12.5f, 0, soft.withAlpha(0.8f));
}
void ChainView::tick()
{
    { const int ab = p.comparing(); compare.setVisible(ab < 0); for (auto* b : { &sideA, &sideB, &abMore }) b->setVisible(ab >= 0); sideA.look(ab == 0); sideB.look(ab == 1); if (const auto t = compareText(); t != abText) { abText = t; repaint(); } }
    if (seen != p.structure()) rebuild(); semis.refresh(); bpm.refresh(); shift.look(p.transpose() != 0); { const auto t = p.tune(); const bool on = t.mode > 0; tuning.look(on && ! p.tuneResting()); const auto n = T(on ? Tune::name(t.mode) : "Tuning"); if (n != tuning.getButtonText()) tuning.setButtonText(n); } const bool gOn = p.globalNow(GGate) > 0.5f; gate.look(gOn); denoise.look(p.globalNow(GDenoise) > 0.5f); for (auto* d : { &gateThr, &gateRel }) { d->refresh(); d->setVisible(gOn); } { uint32 k = uint32(p.learningTarget()); for (auto& t : tiles) k = k * 31 + uint32(p.mapText(p.switchTarget(t.slot)).hashCode()); if (k != tagKey) { tagKey = k; repaint(); } } bool ch = false; for (auto& t : tiles) { const float l = jmax(p.blockLevel(t.slot), level[t.slot] * 0.8f); if (std::abs(l - level[t.slot]) > 0.004f) { level[t.slot] = l; ch = true; } } float m = 0; for (auto& t : tiles) m = jmax(m, level[t.slot]); const float q = jlimit(0.0f, 1.0f, (Decibels::gainToDecibels(m + 1e-5f) + 46) / 46); if (std::abs(q - power) > 0.01f) { power += (q - power) * 0.4f; ch = true; } if (ch) repaint();
}
void ChainView::mouseDown(const MouseEvent& e)
{
    grabKeyboardFocus(); moved = false; if (const int q = tagAt(e.position); q >= 0) { select(tiles[(size_t) q].slot); midiMenu(p, *this, 0, tiles[(size_t) q].slot); return; } const int t = tileAt(e.position); if (t >= 0) { select(tiles[(size_t) t].slot); if (e.mods.isPopupMenu()) slotMenu(tiles[(size_t) t].slot); else dragSlot = tiles[(size_t) t].slot; return; }
    if (mixer.contains(e.position) || splitter.expanded(6).contains(e.position)) { select(Mixer); return; } const int q = gapAt(e.position, 22); if (q >= 0 && picking) { aimLane = gaps[(size_t) q].lane; aimIndex = gaps[(size_t) q].index; repaint(); return; } if (q >= 0 && ! e.mods.isPopupMenu() && onAdd) onAdd(gaps[(size_t) q].lane, gaps[(size_t) q].index);
}
void ChainView::mouseDrag(const MouseEvent& e) { if (dragSlot < 0) return; if (! moved && e.getDistanceFromDragStart() < 6) return; moved = true; at = e.position; dropGap = bin().contains(at) ? -1 : gapAt(at, 150); setMouseCursor(MouseCursor::DraggingHandCursor); repaint(); }
void ChainView::mouseUp(const MouseEvent&)
{
    const int s = std::exchange(dragSlot, -1); setMouseCursor(MouseCursor::NormalCursor); if (s >= 0 && moved) { if (bin().contains(at)) { p.removeBlock(s); selected = -1; if (onSelect) onSelect(-1); } else if (dropGap >= 0) { const auto q = gaps[(size_t) dropGap]; p.moveBlock(s, q.lane, q.index); } rebuild(); } else if (s >= 0 && picking) mark(s); dropGap = -1; moved = false; repaint();
}
void ChainView::mouseMove(const MouseEvent& e) { if (const int n = tagAt(e.position); n != hoverTag) { hoverTag = n; repaint(); } const int t = tileAt(e.position), q = t >= 0 ? -1 : gapAt(e.position, 22); if (q != hoverGap || t != hover) { hoverGap = q; hover = t; setMouseCursor(q >= 0 || t >= 0 || mixer.contains(e.position) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); repaint(); } }
void ChainView::mouseExit(const MouseEvent&) { hover = hoverGap = hoverTag = -1; repaint(); }
void ChainView::mouseDoubleClick(const MouseEvent& e) { if (tagAt(e.position) >= 0) return; const int t = tileAt(e.position); if (t >= 0) { auto* q = p.value(onOf(tiles[(size_t) t].slot)); q->beginChangeGesture(); q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f); q->endChangeGesture(); repaint(); } }
bool ChainView::keyPressed(const KeyPress& k)
{
    if (picking && k == KeyPress::escapeKey) { if (openBoards) openBoards(-1); return true; }
    if (k == KeyPress('z', ModifierKeys::commandModifier, 0)) { p.undo(); return true; } if (k == KeyPress('z', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)) { p.redo(); return true; } if (p.comparing() >= 0 && ! k.getModifiers().isAnyModifierKeyDown()) { const auto c = CharacterFunctions::toLowerCase(k.getTextCharacter()); if (c == 'a' || c == 'b') { p.compareTo(c == 'b'); return true; } } if (selected < 0) return false;
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { p.removeBlock(selected); selected = -1; if (onSelect) onSelect(-1); rebuild(); return true; } if (k == KeyPress('d', ModifierKeys::commandModifier, 0)) { const int d = p.duplicateBlock(selected); rebuild(); if (d >= 0) select(d); return true; }
    if (k == KeyPress::leftKey || k == KeyPress::rightKey) { for (size_t i = 0; i < tiles.size(); ++i) if (tiles[i].slot == selected) { const int n = (int) i + (k == KeyPress::rightKey ? 1 : -1); if (isPositiveAndBelow(n, (int) tiles.size())) select(tiles[(size_t) n].slot); return true; } } return false;
}
String ChainView::compareText() const
{
    const int ab = p.comparing(); if (ab < 0) return {}; return T("Du hörst") + (ab ? " B: " : " A: ") + (p.presetName.isEmpty() ? T("Neuer Sound") : p.presetName) + (p.dirty ? (p.presetFile == File() ? ", " + T("nicht gesichert") : T(", geändert")) : String()) + ".  " + (! p.compareEven() ? T("Lautstärke nicht angeglichen.") : p.compareBusy() ? T("Lautstärke wird angeglichen …") : T("A und B sind gleich laut.")) + "  " + T("Umschalten: Tasten A und B.");
}
void ChainView::humMenu()
{
    auto& h = p.engine.hum; const bool filter = p.globalNow(GDenoise) > 0.5f, on = h.on; const float hz = h.shownHz, cut = h.shownCut; PopupMenu m;
    m.addSectionHeader(! filter ? T("Rauschfilter ist aus") : ! on ? T("Netzbrummen bleibt im Signal") : hz <= 0 ? T("Kein Netzbrummen gelernt") : T("Netzbrummen") + " " + String(roundToInt(hz)) + " Hz" + (cut >= 1 ? ", " + String(roundToInt(-cut)).replaceCharacter('-', 0x2212) + " dB" : String()));
    m.addItem(1, T("Netzbrummen abziehen, auch beim Spielen"), true, on); m.addItem(2, T("Neu lernen: Saiten kurz abdämpfen"), filter && on); m.addSeparator(); m.addItem(3, T("MIDI lernen")); Component::SafePointer<ChainView> s(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(humMore), [s](int r) { if (! s || r == 0) return; auto& q = s->p; auto& x = q.engine.hum; if (r == 1) { const bool now = ! x.on; x.on = now; settings::set("brummen", now ? "an" : "aus"); } else if (r == 2) x.relearn = true; else q.learn(GDenoise + 1); });
}
void ChainView::compareMenu()
{
    const int ab = p.comparing(); PopupMenu m; m.addItem(1, T("Gleich laut"), true, p.compareEven()); m.addItem(2, ab == 0 ? T("A nach B kopieren") : T("B nach A kopieren")); m.addItem(5, T("MIDI lernen")); m.addSeparator(); m.addItem(3, T("Mit A weiterspielen")); m.addItem(4, T("Mit B weiterspielen")); Component::SafePointer<ChainView> s(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(abMore), [s](int r) { if (! s || r == 0) return; auto& q = s->p; if (r == 1) q.setCompareEven(! q.compareEven()); else if (r == 2) q.compareCopy(); else if (r == 5) q.learn(action::CompareSwitch); else q.compareEnd(r - 3); });
}
void ChainView::slotMenu(int s)
{
    PopupMenu m; const int ty = p.chain().slot[s].type; m.addSectionHeader(nm(ty)); m.addItem(1, p.valueNow(onOf(s)) > 0.5f ? T("Ausschalten") : T("Einschalten")); m.addItem(2, T("Gegen anderen Baustein tauschen …")); m.addItem(3, T("Doppeln"), p.chain().freeSlot() >= 0); m.addItem(4, T("Auf Grundwerte zurücksetzen")); m.addItem(5, T("Fußschalter festlegen …")); if (! picking) m.addItem(7, T("Als Pedalboard sichern …")); m.addSeparator(); m.addItem(6, T("Entfernen")); Component::SafePointer<ChainView> t(this);
    m.showMenuAsync(PopupMenu::Options(), [t, s](int r) { if (! t || t->p.chain().slot[s].type < 0) return; auto& q = t->p; if (r == 1) { auto* a = q.value(onOf(s)); a->beginChangeGesture(); a->setValueNotifyingHost(a->getValue() > 0.5f ? 0.0f : 1.0f); a->endChangeGesture(); } else if (r == 2 && t->onSwap) t->onSwap(s); else if (r == 3) { const int d = q.duplicateBlock(s); t->rebuild(); if (d >= 0) t->select(d); } else if (r == 4) q.resetBlock(s); else if (r == 5) midiMenu(q, *t, 0, s); else if (r == 7) { if (t->openBoards) t->openBoards(s); } else if (r == 6) { q.removeBlock(s); t->selected = -1; if (t->onSelect) t->onSelect(-1); t->rebuild(); } });
}

// ---- Auswahl rechts: Modelle, Boxen oder verwandte Effekte. Ein Klick wechselt sofort.
PickList::PickList(GlutkernProcessor& pr) : p(pr)
{
    addAndMakeVisible(search); addAndMakeVisible(list); addAndMakeVisible(add); addAndMakeVisible(folder); addAndMakeVisible(tones); addChildComponent(sideA); addChildComponent(sideC); tones.setTooltip(T("Amp-Modelle auf TONE3000 suchen und laden")); tones.onClick = [this] { if (openTones) openTones(slot); }; sideA.onClick = [this] { setSide(false); }; sideC.onClick = [this] { setSide(true); }; sideA.menu = sideC.menu = [this] { sideMenu(); }; sideA.setTooltip(T("Modell A wählen")); sideC.setTooltip(T("Zweites Modell wählen und zwischen beiden überblenden")); list.setModel(this); list.setRowHeight(30); search.setFont(text(14)); search.setTextToShowWhenEmpty(T("Suchen"), soft); search.setIndents(8, 6); search.onTextChange = [this] { filter(); }; add.onClick = [this] { importFiles(); }; folder.onClick = [this] { { const auto d = library::folderOf(p.chain().slot[slot].type); d.createDirectory(); d.revealToUser(); }; };
}
void PickList::setSide(bool b) { if (sideB == b && b && p.blockFile2(slot) != File()) { sideMenu(); return; } sideB = b; show(slot); }
void PickList::sideMenu()
{
    if (slot < 0 || p.blockFile2(slot) == File()) return; PopupMenu m; m.addItem(1, T("A und B tauschen")); m.addItem(2, T("Modell B entfernen")); m.showMenuAsync(PopupMenu::Options().withTargetComponent(sideC), [s = SafePointer<PickList>(this), k = slot](int r) { if (! s || r == 0 || s->slot != k) return; if (r == 1) s->p.swapFiles(k); else { s->p.setFile2(k, File()); s->sideB = false; } if (s->changed) s->changed(); });
}
bool PickList::files() const { return slot >= 0 && (p.chain().slot[slot].type == TNam || p.chain().slot[slot].type == TCab || p.chain().slot[slot].type == TMatch); }
void PickList::show(int s)
{
    if (s != slot) sideB = false; slot = s; all.clear(); const int ty = s >= 0 ? p.chain().slot[s].type : -1; const bool two = second(); if (! two) sideB = false; const auto head = [&](const String& t) { Row r; r.name = t; r.head = true; all.push_back(r); }; const auto voices = [&](int t, int from, int to) { const auto l = info(t).k[(size_t) listVoice(t)].shownList(); const auto n = all.size(); for (int i = from; i < jmin(to, l.size()); ++i) all.push_back({ l[i], {}, t, i, false }); if (from > 0) std::sort(all.begin() + (int) n, all.end(), [](const Row& a, const Row& b) { return a.name.compareNatural(b.name) < 0; }); };
    if (ty == TTube || ty == TNam) { if (two) all.push_back({ T("Kein zweites Modell"), {}, TNam }); else { head(T("Röhrenamps nach Vorbild")); voices(TTube, 7, 999); head(T("Eigene Röhrenamps")); voices(TTube, 0, 7); } head(T("NAM-Aufnahmen")); for (auto& f : library::audioFiles(library::models(), "*.nam")) all.push_back({ library::prettyName(f), f, TNam }); }
    else if (ty == TCab) { head(T("Boxen nach Vorbild")); voices(TCab, 6, 999); head(T("Eigene Boxen")); voices(TCab, 0, 6); head(T("Eigene Impulse")); for (auto& f : library::audioFiles(library::cabs(), "*.wav;*.aif;*.aiff;*.flac")) all.push_back({ library::prettyName(f), f, TCab }); }
    else if (ty == TMatch) { head(T("Klangprofile")); all.push_back({ T("Kein Profil"), {}, TMatch }); for (auto& f : library::audioFiles(library::tones(), "*" + String(ToneProfile::extension))) all.push_back({ library::prettyName(f), f, TMatch }); }
    else if (ty >= 0) for (int t = 0; t < NumTypes; ++t) if (info(t).cat == info(ty).cat) { if (listVoice(t) >= 0) { head(nm(t)); voices(t, 0, 999); } else all.push_back({ nm(t), {}, t }); }
    const bool ff = files() || ty == TTube; for (auto* c : std::initializer_list<Component*> { &search, &add, &folder }) c->setVisible(ff); tones.setVisible(ty == TNam || ty == TTube); const bool ab = ty == TNam && p.blockFile(s) != File(); sideA.setVisible(ab); sideC.setVisible(ab); if (ab) { const auto f2 = p.blockFile2(s); sideA.look(! two); sideC.look(two); sideA.setButtonText("A: " + library::prettyName(p.blockFile(s))); sideC.setButtonText(f2 == File() ? String("+ B") : "B: " + library::prettyName(f2)); } if (ff) resized(); else { search.setText({}, false); resized(); } filter();
}
void PickList::filter() { shown.clear(); const auto q = search.getText().trim(); for (auto& r : all) { if (r.head && ! shown.empty() && shown.back().head) shown.pop_back(); if (r.head || q.isEmpty() || r.name.containsIgnoreCase(q)) shown.push_back(r); } if (! shown.empty() && shown.back().head) shown.pop_back(); list.updateContent(); const int c = currentRow(); if (c >= 0) { list.selectRow(c, false, true); list.scrollToEnsureRowIsOnscreen(c); } else list.deselectAllRows(); list.repaint(); }
int PickList::currentRow() const { if (slot < 0) return -1; const int ty = p.chain().slot[slot].type; const auto f = second() ? p.blockFile2(slot) : p.blockFile(slot); const int vk = ty >= 0 ? listVoice(ty) : -1, now = vk >= 0 ? roundToInt(info(ty).k[(size_t) vk].value(p.valueNow(knobOf(slot, vk)))) : -1; for (size_t i = 0; i < shown.size(); ++i) { const auto& r = shown[i]; if (r.head) continue; if (r.voice >= 0) { if (r.type == ty && r.voice == now && f == File()) return (int) i; continue; } if (r.file != File() ? ((ty == TNam || ty == TCab || ty == TMatch) && r.file == f) : r.type == TNam ? ty == TNam && f == File() : r.type >= 0 ? r.type == ty && (ty != TMatch || f == File()) : f == File()) return (int) i; } return -1; }
void PickList::pick(int i)
{
    if (! isPositiveAndBelow(i, (int) shown.size()) || slot < 0) return; const auto r = shown[(size_t) i]; if (r.head) return; if (second()) { if (r.type == TNam && p.blockFile2(slot) != r.file) p.setFile2(slot, r.file); if (changed) changed(); return; } if (r.voice >= 0) { if (r.type != p.chain().slot[slot].type) p.changeType(slot, r.type); if (p.blockFile(slot) != File()) p.setFile(slot, File()); const int k = listVoice(r.type); auto* q = p.value(knobOf(slot, k)); const int old = roundToInt(info(r.type).k[(size_t) k].value(q->getValue())); q->beginChangeGesture(); q->setValueNotifyingHost(info(r.type).k[(size_t) k].norm(float(r.voice))); q->endChangeGesture(); if (r.type == TSynth) p.synthFeel(slot, old, r.voice); if (changed) changed(); return; } if (r.type >= 0 && r.type != p.chain().slot[slot].type) { p.changeType(slot, r.type); if (r.file != File()) p.setFile(slot, r.file); } else if (r.type < 0 || r.type == TMatch || r.file != File()) { if (p.blockFile(slot) != r.file) p.setFile(slot, r.file); } if (changed) changed();
}
void PickList::step(int d) { if (shown.empty()) return; const int n = (int) shown.size(); int c = currentRow(); for (int k = 0; k < n; ++k) { c = c < 0 ? 0 : (c + d + n) % n; if (! shown[(size_t) c].head) break; } pick(c); }
void PickList::paintListBoxItem(int i, Graphics& g, int w, int h, bool) { if (! isPositiveAndBelow(i, (int) shown.size())) return; const auto& row = shown[(size_t) i]; auto r = Rectangle<float>(float(w), float(h)).reduced(2, 1); if (row.head) { put(g, row.name, r.reduced(6, 0).withTrimmedTop(6), 12.5f, 2, glow); return; } const bool c = i == currentRow(); if (c) { g.setColour(ivory); g.fillRoundedRectangle(r, 4); } put(g, row.name, r.reduced(10, 0), 14, c ? 1 : 0, c ? night : paper); }
void PickList::listBoxItemClicked(int i, const MouseEvent&) { pick(i); }
void PickList::importFiles()
{
    if (p.chain().slot[slot].type == TMatch) { chooser = std::make_unique<FileChooser>(T("Klangprofile wählen"), File::getSpecialLocation(File::userHomeDirectory).getChildFile("Downloads"), "*" + String(ToneProfile::extension)); chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, s = slot](const FileChooser& c) { const auto f = c.getResult(); if (f == File() || s < 0 || p.chain().slot[s].type != TMatch) return; p.setFile(s, library::import(f, library::tones())); if (changed) changed(); }); return; }
    const bool cab = p.chain().slot[slot].type == TCab; chooser = std::make_unique<FileChooser>(cab ? T("Box-Impulse wählen") : T("NAM-Modelle wählen"), File::getSpecialLocation(File::userHomeDirectory).getChildFile("Downloads"), cab ? "*.wav;*.aif;*.aiff;*.flac" : "*.nam"); chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems, [this, cab, s = slot, two = second()](const FileChooser& c) { File first; for (auto& f : c.getResults()) { const auto d = library::import(f, cab ? library::cabs() : library::models()); if (first == File()) first = d; } if (first != File() && s >= 0) { if (! cab) p.changeType(s, TNam); if (two) p.setFile2(s, first); else p.setFile(s, first); if (changed) changed(); } });
}
void PickList::resized() { auto r = getLocalBounds().reduced(10); if (search.isVisible()) { auto b = r.removeFromBottom(28); if (tones.isVisible()) { tones.setBounds(b.removeFromRight(88)); b.removeFromRight(4); } add.setBounds(b.removeFromLeft(b.getWidth() / 2 + 14)); b.removeFromLeft(4); folder.setBounds(b); if (sideA.isVisible()) { auto t = r.removeFromTop(28); sideA.setBounds(t.removeFromLeft(t.getWidth() / 2 - 2)); t.removeFromLeft(4); sideC.setBounds(t); r.removeFromTop(5); } r.removeFromBottom(8); search.setBounds(r.removeFromTop(30)); r.removeFromTop(6); } else r.removeFromTop(22); list.setBounds(r); }
void PickList::paint(Graphics& g) { recess(g, getLocalBounds().toFloat().withTrimmedBottom(1), 4); if (slot >= 0 && ! search.isVisible()) put(g, T("Tauschen gegen"), Rectangle<float>(18, 10, 200, 18), 12.5f, 1, soft); }

// ---- Regler des gewaehlten Bausteins
Inspector::~Inspector() = default;
Inspector::Inspector(GlutkernProcessor& pr) : tone(std::make_unique<ToneView>(pr)), p(pr), list(pr)
{
    addChildComponent(*tone); mouthView = std::make_unique<MouthView>(pr); addChildComponent(*mouthView);
    for (int i = 0; i < NumKnobs + 1; ++i) addChildComponent(dials.add(new Dial(p))); for (auto* b : { &power, &foot, &dup, &reset, &del, &prev, &next }) addChildComponent(b); power.lamp = true; foot.onClick = foot.menu = [this] { if (slot >= 0) midiMenu(p, foot, 0, slot); }; addChildComponent(list); prev.quiet = next.quiet = true;
    power.onClick = [this] { if (slot < 0) return; auto* q = p.value(onOf(slot)); q->beginChangeGesture(); q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f); q->endChangeGesture(); }; power.menu = foot.onClick; dup.onClick = [this] { p.duplicateBlock(slot); }; reset.onClick = [this] { p.resetBlock(slot); }; del.onClick = [this] { const int s = slot; show(-1); p.removeBlock(s); }; prev.onClick = [this] { list.step(-1); }; next.onClick = [this] { list.step(1); }; list.changed = [this] { show(slot); }; 
}
void Inspector::show(int s)
{
    if (s != slot) hold(false);
    slot = s; used = 0; const bool mix = s == ChainView::Mixer, blk = s >= 0 && p.chain().slot[s].type >= 0; if (! mix && ! blk) slot = -1; const Colour c = blk ? colourOf(info(p.chain().slot[s].type).cat) : glow;
    const bool tm = blk && p.chain().slot[s].type == TMatch; tone->setVisible(tm); tone->show(tm ? s : -1); mouthView->show(blk && p.chain().slot[s].type == TTalk ? s : -1);
    if (blk) { const int ty = p.chain().slot[s].type; const auto& k = info(ty).k; for (int i = 0; i < (int) k.size() && ! tm; ++i) if (i != listVoice(ty) && ! (ty == TNam && i == NamBlend && p.chain().slot[s].file2.isEmpty())) dials[used++]->set(p.value(knobOf(s, i)), T(k[(size_t) i].name), &k[(size_t) i], p.targetForValue(knobOf(s, i)), c); const auto f = p.blockFile(s); title = listVoice(ty) >= 0 || f != File() ? caption(p, s) : nm(ty); sub = T(ty == TGlitch || ty == TKill ? "Pedalbild gedrückt halten: wirkt nur, solange du drückst." : info(ty).what); if (ty == TNam && f != File()) if (const auto c = t3k::creditOf(list.sideB && p.blockFile2(s) != File() ? p.blockFile2(s) : f); c.valid()) sub = c.title + (c.creator.isEmpty() ? String() : ", " + T("von ") + c.creator) + (c.license.isEmpty() || c.license == "t3k" ? String() : ", " + t3k::licenseName(c.license)) + " (TONE3000)"; }
    else if (mix) { const String n[] { T("Aufteilung"), T("Trennfrequenz"), T("A Pegel"), T("A Panorama"), T("B Pegel"), T("B Panorama"), T("B Phase drehen"), T("B Versatz") }; for (int i = 0; i < 8; ++i) dials[used++]->set(p.value(MixBase + i), n[i], nullptr, midi::MixTarget + i, i >= 4 ? colourOf(CatSpace) : i >= 2 ? colourOf(CatDrive) : ivory); title = T("Mischung"); sub = T("Pegel und Position der beiden Wege"); }
    for (int i = 0; i < dials.size(); ++i) dials[i]->setVisible(i < used); for (auto* b : { &power, &foot, &dup, &reset, &del, &prev, &next }) b->setVisible(blk); list.setVisible(blk); if (blk) list.show(s); paintKey = 0; resized(); if (blk) list.filter(); repaint();
}
void Inspector::resized()
{
    auto r = getLocalBounds().reduced(16); auto left = r.removeFromLeft(236); r.removeFromLeft(14); if (slot >= 0) { list.setBounds(r.removeFromRight(286)); r.removeFromRight(14); }
    auto foot = left.removeFromBottom(30); power.setBounds(foot.removeFromLeft(foot.getWidth() / 3)); foot.removeFromLeft(6); this->foot.setBounds(foot); left.removeFromBottom(6); foot = left.removeFromBottom(26); const int third = (foot.getWidth() - 8) / 3; dup.setBounds(foot.removeFromLeft(third - 8)); foot.removeFromLeft(4); reset.setBounds(foot.removeFromLeft(third + 14)); foot.removeFromLeft(4); del.setBounds(foot); left.removeFromBottom(8); left.removeFromTop(48); prev.setBounds(left.withWidth(30).withSizeKeepingCentre(30, 60)); next.setBounds(left.withLeft(left.getRight() - 30).withSizeKeepingCentre(30, 60)); art = left.reduced(38, 2);
    tone->setBounds(r); if (used == 0) return; const bool free = mouthView->isVisible(); const int cells = used + (free ? 1 : 0), rows = cells > 5 ? 2 : 1, cols = (cells + rows - 1) / rows, h = rows == 1 ? jmin(r.getHeight(), 196) : r.getHeight() / 2, w = jmin(rows == 1 ? 160 : 170, r.getWidth() / cols); auto area = r.withSizeKeepingCentre(w * cols, h * rows); const auto cell = [&](int i) { return Rectangle<int>(area.getX() + (i % cols) * w, area.getY() + (i / cols) * h, w, h).reduced(6, 4); }; for (int i = 0; i < used; ++i) dials[i]->setBounds(cell(i)); if (free) mouthView->setBounds(cell(used));
}
void Inspector::paint(Graphics& g)
{
    auto r = getLocalBounds().toFloat(); if (slot == -1) { put(g, T("Klick einen Baustein in der Kette an, um seine Regler zu sehen."), r, 17, 0, soft, Justification::centred); return; }
    const bool blk = slot >= 0; put(g, title, { 16, 12, 236, 27 }, 21, 2, paper); g.setColour(error.isNotEmpty() ? warn : soft); g.setFont(text(12)); g.drawFittedText(error.isNotEmpty() ? error : sub, 16, 39, 236, 30, Justification::topLeft, 2, 0.9f);
    if (blk) { float v[NumKnobs]; for (int k = 0; k < NumKnobs; ++k) v[k] = p.valueNow(knobOf(slot, k)); if (p.chain().slot[slot].type == TTalk) mouth(v); if (p.chain().slot[slot].type == THarm) notes(v); if (p.chain().slot[slot].type == TSynth) keys(v); if (p.chain().slot[slot].type == TSustain) wave(v); drawGear(g, art.toFloat().withTrimmedTop(12), p.chain().slot[slot].type, p.valueNow(onOf(slot)) > 0.5f, v, lastLevel); }
    else { auto a = Rectangle<float>(40, 90, 190, 130); for (int k = 0; k < 2; ++k) { const float pan = p.valueNow(k ? PanB : PanA) * 0.01f, lvl = jmap(p.valueNow(k ? MixB : MixA), -40.0f, 12.0f, 0.1f, 1.0f); const auto c = Point<float>(a.getCentreX() + pan * a.getWidth() / 2, a.getBottom() - lvl * a.getHeight() * 0.9f); g.setColour((colourOf(k ? CatSpace : CatDrive)).withAlpha(0.25f)); g.drawLine(a.getCentreX(), a.getBottom() + 14, c.x, c.y, 8); g.setColour(colourOf(k ? CatSpace : CatDrive)); g.fillEllipse(Rectangle<float>(30, 30).withCentre(c)); put(g, k ? "B" : "A", Rectangle<float>(30, 30).withCentre(c), 15, 2, night, Justification::centred); } put(g, T("links"), { 30, 240, 60, 18 }, 12, 0, soft); put(g, T("rechts"), { 180, 240, 60, 18 }, 12, 0, soft, Justification::centredRight); }
}
// Glitch und Killswitch: Maus auf dem Pedalbild halten wirkt wie ein gehaltener Fussschalter
void Inspector::hold(bool down)
{
    if (down) { if (slot < 0 || ! (p.chain().slot[slot].type == TGlitch || p.chain().slot[slot].type == TKill) || p.valueNow(onOf(slot)) > 0.5f) return; held = slot; } else if (held < 0) return;
    auto* q = p.value(onOf(held)); q->beginChangeGesture(); q->setValueNotifyingHost(down ? 1.0f : 0.0f); q->endChangeGesture(); if (! down) held = -1;
}
void Inspector::mouseDown(const MouseEvent& e) { if (e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu() && art.contains(e.getPosition())) hold(true); }
void Inspector::mouseUp(const MouseEvent&) { hold(false); }
void Inspector::mouth(float* v) const { float o, w; if (p.mouthShape(slot, o, w)) { for (int k = 0; k < NumKnobs; ++k) v[k] = 0; v[0] = float(roundToInt(o * 10)) / 10; v[3] = float(roundToInt(w * 5)) / 5; } }
void Inspector::wave(float* v) const { float a = 0, b = 0; p.sustainState(slot, a, b); for (int k = 0; k < NumKnobs; ++k) v[k] = 0; v[0] = float(roundToInt(a * 16)) / 16; v[1] = float(roundToInt(b * 16)) / 16; v[7] = 2; }
void Inspector::keys(float* v) const { const int m = p.synthKeys(slot); for (int k = 0; k < NumKnobs; ++k) v[k] = 0; v[0] = float(m & 63) / 64; v[1] = float(m >> 6) / 64; v[7] = 2; }
bool Inspector::notes(float* v) const { int a, b, c; if (! p.harmonyNotes(slot, a, b, c) || a < 0) return false; for (int k = 0; k < NumKnobs; ++k) v[k] = 0; v[0] = float(a) / 127; v[1] = float(jmax(0, b)) / 127; v[2] = float(jmax(0, c)) / 127; v[7] = 2; return true; }
void Inspector::tick()
{
    if (slot == -1) return; tone->tick(); mouthView->tick(); for (int i = 0; i < used; ++i) dials[i]->refresh(); if (slot < 0) for (auto* d : dials) d->awake = true; uint32 k = 17; if (slot >= 0) { if (p.chain().slot[slot].type < 0) { show(-1); return; } { const bool on = p.valueNow(onOf(slot)) > 0.5f; power.look(on); const int tm = mouthView->mode(); for (int i = 0; i < used; ++i) { const bool w = on && (tm < 0 || MouthView::uses(tm, i < listVoice(TTalk) ? i : i + 1)); if (dials[i]->awake != w) { dials[i]->awake = w; dials[i]->repaint(); } } power.setButtonText(on ? T("An") : T("Aus")); const int goal = p.switchTarget(slot); const auto t = p.mapText(goal); foot.look(p.learningTarget() != 0 && p.learningTarget() == goal); foot.setButtonText(foot.lit ? T("Jetzt drücken …") : t.isEmpty() ? T("Fußschalter wählen") : T("Fußschalter: ") + t); const auto now = listVoice(p.chain().slot[slot].type) >= 0 ? caption(p, slot) : title; if (now != title) { title = now; k = 1; repaint(); list.filter(); } } for (int i = 0; i < PerSlot; ++i) k = k * 31 + uint32(p.valueNow(onOf(slot) + i) * 1000); const float l = jmax(p.blockLevel(slot), lastLevel * 0.8f); k = k * 31 + uint32(jmax(0.0f, l) * 60); if (p.chain().slot[slot].type == TTalk) { float m[NumKnobs] {}; mouth(m); k = k * 31 + uint32(m[0] * 100 + m[3] * 1000); } if (p.chain().slot[slot].type == THarm) { float m[NumKnobs] {}; notes(m); k = k * 31 + uint32(m[0] * 127 + m[1] * 16129 + m[2] * 2048383); } if (p.chain().slot[slot].type == TSynth) k = k * 31 + uint32(p.synthKeys(slot)); if (p.chain().slot[slot].type == TSustain) { float m[NumKnobs] {}; wave(m); k = k * 31 + uint32(m[0] * 16 + m[1] * 1600); } lastLevel = l; const auto e = p.busy() ? error : p.blockError(slot); if (e != error) { error = e; k = 0; } dup.setEnabled(p.chain().freeSlot() >= 0); } else for (int i = 0; i < 8; ++i) k = k * 31 + uint32(p.valueNow(MixBase + i) * 100 + 9000);
    if (k != paintKey) { paintKey = k; repaint(0, 0, 268, getHeight()); }
}

// ---- Alle Bausteine auf einen Blick
GearPicker::GearPicker() { addChildComponent(boards); boards.setTooltip(T("Effekte zusammen sichern und in jedes Preset ziehen")); boards.onClick = [this] { setVisible(false); if (openBoards) openBoards(); }; addAndMakeVisible(close); close.quiet = true; close.onClick = [this] { setVisible(false); }; setWantsKeyboardFocus(true); }
bool GearPicker::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { setVisible(false); return true; } return false; }
void GearPicker::resized()
{
    close.setBounds(getWidth() - 52, 14, 36, 36); boards.setBounds(290, 18, 130, 28); cards.clear(); heads.clear(); static const int groups[4][3] { { CatDynamics, CatDrive, -1 }, { CatAmp, CatCab, CatTone }, { CatMod, -1, -1 }, { CatPitch, CatSpace, -1 } }; float y = 58; const float ch = (float(getHeight()) - 58 - 4 * 28 - 8) / 4;
    for (auto& gr : groups) { float x = 28; int all = 0; for (int t = 0; t < NumTypes; ++t) for (int c : gr) all += info(t).cat == c; const float cw = jmin(122.0f, (float(getWidth()) - 28 - 2 * 26 - 18) / float(jmax(1, all))); for (int c : gr) { if (c < 0) continue; int n = 0; for (int t = 0; t < NumTypes; ++t) if (info(t).cat == c) cards.push_back({ t, { x + cw * float(n++), y + 22, cw - 10, ch } }); heads.push_back({ c, { x + 2, y, cw * float(n), 20 } }); x += cw * float(n) + 26; } y += ch + 28; }
}
void GearPicker::paint(Graphics& g)
{
    const String names[] { T("Dynamik"), T("Verzerrer"), T("Amps"), T("Box"), T("Klangfarbe"), T("Modulation"), "", T("Raum & Echo") }; once(g, getLocalBounds().toFloat(), 74, [this](Graphics& q) { plate(q, getLocalBounds().toFloat(), 0); }); put(g, title, { 28, 16, 500, 32 }, 22, 2, paper);
    for (auto& h : heads) put(g, h.first == CatPitch ? T("Tonhöhe") : String(names[h.first]), h.second, 15, 2, paper); if (hover >= 0) put(g, T(info(cards[(size_t) hover].type).what), { 440, 18, float(getWidth()) - 520, 30 }, 15, 0, soft, Justification::centredRight);
    for (size_t i = 0; i < cards.size(); ++i) { auto r = cards[i].r; const bool h = (int) i == hover; if (h) { g.setColour(Colours::black.withAlpha(0.22f)); g.fillRoundedRectangle(r, 4); } const int ct = info(cards[i].type).cat; const bool named = ct == CatAmp || ct == CatCab; auto n = r.removeFromBottom(named ? 26.0f : 0.0f); drawGear(g, r.reduced(10, 9), cards[i].type, true, nullptr, h ? 0.4f : 0.02f); if (named) put(g, nm(cards[i].type), n, 14, 1, paper, Justification::centred); }
}
void GearPicker::mouseMove(const MouseEvent& e) { int h = -1; for (size_t i = 0; i < cards.size(); ++i) if (cards[i].r.contains(e.position)) h = (int) i; if (h != hover) { hover = h; setMouseCursor(h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); repaint(); } }
void GearPicker::mouseUp(const MouseEvent& e) { for (auto& c : cards) if (c.r.contains(e.position)) { const int t = c.type; setVisible(false); if (chosen) chosen(t); return; } }

// ---- Presets
Rectangle<int> PresetGrid::cell(int i) const { const int w = getWidth() / Cols; return { (i % Cols) * w, (i / Cols) * CellH, w, CellH }; }
int PresetGrid::at(Point<int> q) const { for (int i = 0; i < files.size(); ++i) if (cell(i).reduced(3).contains(q)) return i; return -1; }
void PresetGrid::layout(int w) { setSize(w, jmax(10, ((files.size() + Cols - 1) / Cols) * CellH)); repaint(); }
void PresetGrid::paint(Graphics& g)
{
    const auto clip = g.getClipBounds(); for (int i = 0; i < files.size(); ++i) { if (! cell(i).intersects(clip)) continue; auto r = cell(i).reduced(3).toFloat(); const bool c = files[i] == p.presetFile, f = p.isFavourite(files[i]); g.setColour(c ? ivory : i == hover ? raised.brighter(0.15f) : raised.withAlpha(0.72f)); g.fillRoundedRectangle(r, 5); auto h = r.removeFromRight(34); if (f || i == hover) { Path q; const auto k = h.getCentre(); const float s = 6; q.startNewSubPath(k.x, k.y + s * 1.1f); q.cubicTo(k.x - s * 2.1f, k.y - s * 0.3f, k.x - s * 0.8f, k.y - s * 1.7f, k.x, k.y - s * 0.4f); q.cubicTo(k.x + s * 0.8f, k.y - s * 1.7f, k.x + s * 2.1f, k.y - s * 0.3f, k.x, k.y + s * 1.1f); q.closeSubPath(); g.setColour(c ? night : f ? glow : soft); if (f) g.fillPath(q); else g.strokePath(q, PathStrokeType(1.3f)); } r.removeFromLeft(12); if (withBank) { auto t = r.reduced(0, 3); put(g, files[i].getFileNameWithoutExtension(), t.removeFromTop(t.getHeight() * 0.58f), 14, 1, c ? night : paper); put(g, files[i].getParentDirectory() == library::presets() ? T("Eigene") : files[i].getParentDirectory().getFileName(), t, 11, 0, c ? night : soft); } else put(g, files[i].getFileNameWithoutExtension(), r, 15, 1, c ? night : paper); }
}
void PresetGrid::mouseMove(const MouseEvent& e) { const int h = at(e.getPosition()); if (h != hover) { hover = h; repaint(); } }
void PresetGrid::mouseUp(const MouseEvent& e) { const int i = at(e.getPosition()); if (i < 0) return; const auto f = files[i]; if (e.mods.isPopupMenu()) { if (context) context(f); return; } if (e.x > cell(i).getRight() - 38) { p.setFavourite(f, ! p.isFavourite(f)); repaint(); return; } if (e.getNumberOfClicks() == 1 && pick) pick(f); }
void PresetGrid::mouseDoubleClick(const MouseEvent& e) { const int i = at(e.getPosition()); if (i >= 0 && e.x <= cell(i).getRight() - 38 && done) done(); }

PresetBrowser::PresetBrowser(GlutkernProcessor& pr) : Thread("Import"), p(pr), grid(pr)
{
    for (auto* c : std::initializer_list<Component*> { &banks, &view, &search, &close, &load, &bias, &fresh, &here, &setlist, &songs, &history }) addAndMakeVisible(c); here.look(true); setlist.onClick = [this] { if (openSets) openSets(); }; songs.onClick = [this] { if (openSongs) openSongs(); }; history.onClick = [this] { if (openHistory) openHistory(); }; history.setTooltip(T("Frühere Fassungen dieses Presets anhören und zurückholen")); banks.setModel(this); banks.setRowHeight(34); view.setViewedComponent(&grid, false); view.setScrollBarsShown(true, false); search.setFont(text(15)); search.setIndents(10, 11); search.setTextToShowWhenEmpty(T("Alle Bänke durchsuchen"), soft); search.onTextChange = [this] { fill(); }; close.quiet = true; close.onClick = [this] { setVisible(false); }; setWantsKeyboardFocus(true);
    grid.pick = [this](File f) { note = p.loadPreset(f) ? String() : T("Dieses Preset ist nicht lesbar."); if (changed) changed(); grid.repaint(); repaint(); }; grid.done = [this] { setVisible(false); }; grid.context = [this](File f) { context(f); }; load.onClick = [this] { openFile(); }; bias.onClick = [this] { startImport(); }; fresh.onClick = [this] { p.newPreset(); if (changed) changed(); setVisible(false); };
}
PresetBrowser::~PresetBrowser() { stopThread(20000); banks.setModel(nullptr); }
bool PresetBrowser::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { setVisible(false); return true; } if (k == KeyPress::downKey || k == KeyPress::upKey) { p.stepPreset(k == KeyPress::downKey ? 1 : -1); if (changed) changed(); grid.repaint(); return true; } return false; }
void PresetBrowser::open() { refresh(); const int i = bankNames.indexOf(p.bank); if (i > 0 && p.presetFile != File()) row = i; fill(); banks.selectRow(row); setVisible(true); toFront(true); grabKeyboardFocus(); }
void PresetBrowser::refresh() { bankNames = { "*" }; bankNames.addArray(p.banks()); row = jlimit(0, bankNames.size() - 1, row); if (row == 0 && p.favourites().isEmpty() && bankNames.size() > 1) row = 1; banks.updateContent(); bias.setVisible(::bias::present()); fill(); }
void PresetBrowser::fill()
{
    const auto q = search.getText().trim(); grid.files.clear(); grid.withBank = q.isNotEmpty() || row == 0; if (q.isNotEmpty()) { for (auto& b : p.banks()) for (auto& f : p.bankFiles(b)) if (f.getFileNameWithoutExtension().containsIgnoreCase(q) || b.containsIgnoreCase(q)) grid.files.add(f); } else grid.files = row == 0 ? p.favourites() : p.bankFiles(bankNames[row]); grid.hover = -1; grid.layout(jmax(100, view.getWidth() - 14)); banks.repaint(); repaint();
}
void PresetBrowser::resized() { auto r = getLocalBounds().reduced(24, 18); auto top = r.removeFromTop(40); close.setBounds(top.removeFromRight(36)); top.removeFromRight(12); search.setBounds(top.removeFromRight(330)); here.setBounds(top.withTrimmedLeft(236).removeFromLeft(128).reduced(0, 3)); setlist.setBounds(top.withTrimmedLeft(370).removeFromLeft(128).reduced(0, 3)); songs.setBounds(top.withTrimmedLeft(504).removeFromLeft(128).reduced(0, 3)); r.removeFromTop(12); auto foot = r.removeFromBottom(34); r.removeFromBottom(10); fresh.setBounds(foot.removeFromLeft(130)); foot.removeFromLeft(8); history.setBounds(foot.removeFromLeft(110)); foot.removeFromLeft(8); load.setBounds(foot.removeFromLeft(130)); foot.removeFromLeft(8); bias.setBounds(foot.removeFromLeft(210)); banks.setBounds(r.removeFromLeft(220)); r.removeFromLeft(16); view.setBounds(r); fill(); }
void PresetBrowser::paint(Graphics& g)
{
    once(g, getLocalBounds().toFloat(), 74, [this](Graphics& q) { plate(q, getLocalBounds().toFloat(), 0); }); put(g, "Presets", { 26, 18, 300, 40 }, 24, 2, paper); const float pr = progress; auto f = Rectangle<float>(648, float(getHeight()) - 52, float(getWidth()) - 672, 34);
    if (pr >= 0) { auto b = f.withSizeKeepingCentre(f.getWidth(), 8); g.setColour(night); g.fillRoundedRectangle(b, 4); g.setColour(ember); g.fillRoundedRectangle(b.withWidth(b.getWidth() * pr), 4); } else put(g, note.isNotEmpty() ? note : T("Ein Klick lädt, ein Doppelklick lädt und schließt."), f, 13, 0, soft, Justification::centredRight);
    if (grid.files.isEmpty()) put(g, search.getText().isNotEmpty() ? T("Nichts gefunden. Probier einen kürzeren Begriff.") : row == 0 ? T("Noch keine Favoriten. Klick bei einem Preset auf das Herz.") : T("Diese Bank ist leer."), view.getBounds().toFloat(), 16, 0, soft, Justification::centred);
}
void PresetBrowser::paintListBoxItem(int i, Graphics& g, int w, int h, bool) { if (! isPositiveAndBelow(i, bankNames.size())) return; const bool c = i == row && search.isEmpty(); auto r = Rectangle<float>(float(w), float(h)).reduced(0, 1); if (c) { g.setColour(ivory); g.fillRoundedRectangle(r, 4); } const auto n = i == 0 ? T("Favoriten") : bankNames[i].isEmpty() ? T("Eigene") : bankNames[i]; put(g, n, r.reduced(12, 0), 15, c ? 1 : 0, c ? night : paper); put(g, String(i == 0 ? p.favourites().size() : p.bankFiles(bankNames[i]).size()), r.reduced(12, 0), 12, 0, c ? night : soft, Justification::centredRight); }
void PresetBrowser::listBoxItemClicked(int i, const MouseEvent&) { row = i; search.setText({}, false); fill(); view.setViewPosition(0, 0); }
void PresetBrowser::context(const File& f)
{
    PopupMenu m; m.addSectionHeader(f.getFileNameWithoutExtension()); m.addItem(1, p.isFavourite(f) ? T("Aus Favoriten nehmen") : T("Zu Favoriten")); m.addItem(2, T("Umbenennen …")); m.addItem(9, T("Verlauf …")); m.addItem(3, T("Weiter nach vorn"), ! grid.withBank); m.addItem(4, T("Weiter nach hinten"), ! grid.withBank); PopupMenu mv; const auto bs = p.banks(); mv.addItem(99, T("Eigene")); for (int i = 0; i < bs.size(); ++i) if (bs[i].isNotEmpty()) mv.addItem(100 + i, bs[i]); m.addSubMenu(T("In Bank kopieren"), mv); m.addItem(9, T("An die Setlist anfügen")); m.addItem(6, T("Auf MIDI-Schalter legen (lernen)")); m.addItem(7, T("Im Finder zeigen")); m.addSeparator(); m.addItem(8, T("In den Papierkorb")); Component::SafePointer<PresetBrowser> s(this);
    m.showMenuAsync(PopupMenu::Options(), [s, f, bs](int r)
    {
        if (! s || r == 0) return; auto& q = s->p; const auto b = f.getParentDirectory() == library::presets() ? String() : f.getParentDirectory().getFileName();
        if (r == 9) { if (q.presetFile == f || q.loadPreset(f)) { if (s->changed) s->changed(); if (s->openHistory) s->openHistory(); } return; }
        if (r == 1) q.setFavourite(f, ! q.isFavourite(f)); else if (r == 9) { q.sets.refresh(); s->note = q.sets.addPreset(f) ? T("Angefügt an:") + " " + q.sets.name() : T("Dieses Preset ist nicht lesbar."); } else if (r == 3 || r == 4) { auto l = q.bankFiles(b); const int i = l.indexOf(f), j = jlimit(0, l.size() - 1, i + (r == 3 ? -1 : 1)); l.move(i, j); q.saveOrder(b, l); }
        else if (r == 7) f.revealToUser(); else if (r == 6) { auto l = q.maps(); midi::Map x; x.kind = midi::PC; x.target = action::PresetGoto; x.preset = library::inPresets(f); for (x.num = 0; x.num < 127; ++x.num) if (std::none_of(l.begin(), l.end(), [&](auto& y) { return y.kind == midi::PC && y.num == x.num; })) break; l.push_back(x); q.setMaps(l); s->note = T("Liegt jetzt auf Program Change ") + String(x.num) + T(". Auf der MIDI-Seite kannst du es ändern oder lernen."); }
        else if (r == 8) { const bool fav = q.isFavourite(f); if (f.moveToTrash()) { if (fav) q.setFavourite(f, false); s->note = T("Im Papierkorb: ") + f.getFileNameWithoutExtension(); } }
        else if (r >= 99) { const auto dir = r == 99 ? library::presets() : library::presets().getChildFile(bs[r - 100]); const auto d = dir.getChildFile(f.getFileName()); f.copyFileTo(d.existsAsFile() ? d.getNonexistentSibling() : d); }
        else if (r == 2) { s->dialog = std::make_unique<AlertWindow>(T("Umbenennen"), "", MessageBoxIconType::NoIcon); s->dialog->setLookAndFeel(&s->getLookAndFeel()); s->dialog->addTextEditor("n", f.getFileNameWithoutExtension()); s->dialog->addButton(T("Umbenennen"), 1, KeyPress(KeyPress::returnKey)); s->dialog->addButton(T("Abbrechen"), 0, KeyPress(KeyPress::escapeKey)); s->dialog->enterModalState(true, ModalCallbackFunction::create([s, f, b](int ok) { if (! s) return; const auto n = File::createLegalFileName(s->dialog->getTextEditorContents("n").trim()); s->dialog.reset(); if (ok && n.isNotEmpty()) { const auto d = f.getSiblingFile(n + ".glut"); if (d.exists() && d != f) s->note = T("Den Namen gibt es in dieser Bank schon."); else { auto l = s->p.bankFiles(b); const int i = l.indexOf(f); const bool fav = s->p.isFavourite(f); if (f.moveFileTo(d)) { s->p.presetMoved(f, d); if (i >= 0) l.set(i, d); s->p.saveOrder(b, l); if (fav) { s->p.setFavourite(f, false); s->p.setFavourite(d, true); } if (s->p.presetFile == f) { s->p.presetFile = d; s->p.presetName = n; } } } s->refresh(); } })); }
        s->refresh();
    });
}
void PresetBrowser::openFile()
{
    const auto start = ::bias::present() ? ::bias::root().getChildFile("GlobalPresets") : library::presets(); chooser = std::make_unique<FileChooser>(T("Preset öffnen (Glutkern oder BIAS X data.json)"), start, "*.glut;*.json"); chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectDirectories, [this](const FileChooser& c) { const auto f = c.getResult(); if (f == File()) return; if (p.loadPreset(f)) { if (changed) changed(); setVisible(false); } else { note = T("Das ist weder ein Glutkern- noch ein BIAS-X-Preset."); repaint(); } });
}
void PresetBrowser::startImport() { if (isThreadRunning()) return; progress = 0; note.clear(); startThread(); }
void PresetBrowser::run()
{
    Component::SafePointer<PresetBrowser> s(this); const auto upd = [s] { MessageManager::callAsync([s] { if (s) s->repaint(); }); }; const auto r = p.importBias([this, &upd](float f) { progress = f; upd(); return ! threadShouldExit(); }); progress = -1; if (threadShouldExit()) return;
    MessageManager::callAsync([s, r] { if (! s) return; s->note = String(r.written) + T(" neu, ") + String(r.kept) + T(" schon vorhanden") + (r.failed ? ", " + String(r.failed) + T(" nicht lesbar") : String()) + (r.partial ? ", " + String(r.partial) + T(" mit Ersatzeffekten") : String()); s->refresh(); });
}

// ---- MIDI-Seite
MidiPage::Row::Row(MidiPage& pg, midi::Map mm) : page(pg), m(mm)
{
    for (auto* c : std::initializer_list<Component*> { &kind, &num, &chan, &mode, &target, &learn, &del, &lo, &hi }) addAndMakeVisible(c); kind.addItemList({ "CC", "Program Change", "Note" }, 1); for (int i = 0; i < 128; ++i) num.addItem(String(i), i + 1); chan.addItem(T("Alle"), 1); for (int i = 1; i <= 16; ++i) chan.addItem(String(i), i + 1); for (int i = 0; i < midi::NumModes; ++i) mode.addItem(midi::modeName(i), i + 1);
    for (auto* s : { &lo, &hi }) { s->setSliderStyle(Slider::LinearBar); s->setRange(0, 100, 1); s->setTextValueSuffix(" %"); s->setColour(Slider::trackColourId, line.brighter(0.15f)); s->onDragEnd = [this] { m.lo = float(lo.getValue() / 100); m.hi = float(hi.getValue() / 100); page.store(); }; }
    kind.onChange = [this] { m.kind = kind.getSelectedId() - 1; page.store(); }; num.onChange = [this] { m.num = num.getSelectedId() - 1; page.store(); }; chan.onChange = [this] { m.chan = chan.getSelectedId() - 1; page.store(); }; mode.onChange = [this] { m.mode = mode.getSelectedId() - 1; page.store(); sync(); };
    target.onClick = [this] { chooseTarget(); }; learn.onClick = [this] { const int i = page.rows.indexOf(this); page.armed = page.armed == i ? -1 : i; page.p.learn(page.armed >= 0 ? -1 : 0); page.seen = page.p.lastMidi().count; page.tick(); }; del.quiet = true; del.onClick = [this] { auto& g = page; const int i = g.rows.indexOf(this); Component::SafePointer<MidiPage> s(&g); MessageManager::callAsync([s, i] { if (s && isPositiveAndBelow(i, s->rows.size())) { s->rows.remove(i); s->store(); s->resized(); } }); }; sync();
}
void MidiPage::Row::sync()
{
    kind.setSelectedId(m.kind + 1, dontSendNotification); num.setSelectedId(m.num + 1, dontSendNotification); chan.setSelectedId(m.chan + 1, dontSendNotification); mode.setSelectedId(m.mode + 1, dontSendNotification); lo.setValue(m.lo * 100, dontSendNotification); hi.setValue(m.hi * 100, dontSendNotification); const bool knob = ! midi::isAction(m.target) && m.target != 0; lo.setVisible(knob); hi.setVisible(knob);
    target.setButtonText(m.target == action::PresetGoto && m.preset.isNotEmpty() ? String("Preset: ") + m.preset.upToLastOccurrenceOf(".", false, false).replace("/", U8(" › ")) : m.target ? page.p.targetName(m.target) : T("Ziel wählen")); repaint();
}
void MidiPage::Row::chooseTarget()
{
    PopupMenu m1, sc, lp, ub, gl, bl, pr; auto& q = page.p; const auto a = [&](PopupMenu& x, int t) { x.addItem(t, q.targetName(t), true, m.target == t); }; for (int t : { (int) action::PresetPrev, (int) action::PresetNext, (int) action::BankPrev, (int) action::BankNext, (int) action::FavPrev, (int) action::FavNext, (int) action::PresetLast, (int) action::PresetByValue }) a(m1, t); for (int i = 0; i < 4; ++i) a(sc, action::Scene1 + i); for (int i = 0; i < 4; ++i) a(sc, action::Scene5 + i); for (int t : { (int) action::ScenePrev, (int) action::SceneNext, (int) action::SceneByValue }) a(sc, t); sc.addSeparator(); for (int t : { (int) action::MorphGo, (int) action::MorphBack, GMorph + 1, GMorphTime + 1, GMorphAuto + 1, (int) action::MorphToByValue, (int) action::MorphToPrev, (int) action::MorphToNext, GMorphTo + 1 }) a(sc, t); { PopupMenu x; for (int i = 0; i < NumScenes; ++i) a(x, action::MorphTo1 + i); sc.addSubMenu(T("Morph-Ziel"), x); } for (int t : { (int) action::LoopMain, (int) action::LoopStop, (int) action::LoopUndo, (int) action::LoopClear, (int) action::LoopRedo, (int) action::LoopHalf, (int) action::LoopReverse, (int) action::LoopFade, (int) action::LoopEnd, (int) action::LoopArm, (int) action::LoopSave, (int) action::LoopLoad, GLoopSnap + 1, GLoopFadeTime + 1, GLoopThr + 1 }) a(lp, t); a(lp, GLoopLvl + 1); for (int t : { (int) action::MetroToggle, (int) action::TrackToggle, (int) action::TrackRestart, (int) action::DrumToggle, (int) action::DrumFill, (int) action::DrumNext, (int) action::DrumPrev, (int) action::SongPlay, (int) action::NeckToggle, (int) action::NeckNext }) a(ub, t); PopupMenu rw; for (int t : { (int) action::RawRecord, (int) action::RawPlay, (int) action::RawKeep }) a(rw, t); if (q.video) a(rw, action::VideoRecord); PopupMenu sl; for (int t : { (int) action::SetNext, (int) action::SetPrev, (int) action::SetSongNext, (int) action::SetSongPrev, (int) action::SetStart, (int) action::SetByValue }) a(sl, t); for (int t : { (int) action::GuitarNext, (int) action::GuitarVariant, (int) action::GuitarSound }) a(gl, t);
    for (int t : { (int) action::Tap, (int) action::Tuner, (int) action::Mute, (int) action::Undo, GInGain + 1, GOutGain + 1, GTempo + 1, GQuality + 1, GGate + 1, GGateThr + 1, GGateRel + 1, GDenoise + 1, GSleep + 1, (int) action::TransToggle, (int) action::TransDown, (int) action::TransUp, GTranspose + 1, (int) action::TuneToggle, GTunerMute + 1, (int) action::LiveToggle }) a(gl, t); if (q.keyboardPossible()) a(gl, action::MidiOut); { PopupMenu x; for (int t : { (int) action::Boost, GBoostDb + 1, GBoostMid + 1, GBoostBass + 1, GBoostPlace + 1, GBoostHall + 1, GBoostFade + 1 }) a(x, t); gl.addSubMenu(T("Solo-Boost"), x); } for (int i = 0; i < NumVals - MixBase; ++i) a(gl, midi::MixTarget + i);
    for (int t = 0; t < NumTypes; ++t) { PopupMenu x; for (int k = 0; k <= (int) info(t).k.size(); ++k) x.addItem(midi::blockTarget(t, 0, k), k == 0 ? T("An/Aus") : T(info(t).k[size_t(k - 1)].name), true, m.target == midi::blockTarget(t, 0, k)); PopupMenu y; for (int k = 0; k <= (int) info(t).k.size(); ++k) y.addItem(midi::blockTarget(t, 1, k), k == 0 ? T("An/Aus") : T(info(t).k[size_t(k - 1)].name)); x.addSeparator(); x.addSubMenu(T("Zweiter in der Kette"), y); bl.addSubMenu(nm(t), x); }
    const auto bs = q.banks(); auto files = std::make_shared<Array<File>>(); for (auto& b : bs) { PopupMenu x; for (auto& f : q.bankFiles(b)) { files->add(f); x.addItem(100000 + files->size() - 1, f.getFileNameWithoutExtension()); } pr.addSubMenu(b.isEmpty() ? T("Eigene") : b, x); }
    PopupMenu all; all.addSubMenu(T("Preset wechseln"), m1); all.addSubMenu(T("Bestimmtes Preset"), pr); all.addSubMenu("Setlist", sl); all.addSubMenu(T("Szenen und Morph"), sc); all.addSubMenu(T("Regler eines Bausteins"), bl); all.addSubMenu("Looper", lp); all.addSubMenu(T("Üben"), ub); all.addSubMenu(T("Raw-Aufnahme"), rw); all.addSubMenu(T("Allgemein"), gl); Component::SafePointer<Row> s(this);
    all.showMenuAsync(PopupMenu::Options().withTargetComponent(target), [s, files](int r) { if (! s || r == 0) return; if (r >= 100000) { s->m.target = action::PresetGoto; s->m.preset = library::inPresets((*files)[r - 100000]); s->m.mode = midi::Press; } else { const bool wasAct = midi::isAction(s->m.target) || s->m.target == 0; s->m.target = r; s->m.preset.clear(); const bool sw = r >= midi::BlockTarget && (r - midi::BlockTarget) % 20 == 0 || r == GGate + 1 || r == GDenoise + 1 || r == GSleep + 1 || r == GTunerMute + 1 || r == GMorphAuto + 1 || r == GLoopSnap + 1, act = midi::isAction(r); if (r == action::PresetByValue || r == action::SceneByValue || r == action::MorphToByValue || r == action::SetByValue) s->m.mode = midi::Every; else if (r == action::Boost || GlutkernProcessor::momentary(r)) s->m.mode = midi::TapHold; else if (act || sw) { if (s->m.mode == midi::TapHold) s->m.mode = midi::Press; if (s->m.mode == midi::Knob || s->m.mode == midi::Relative) s->m.mode = midi::Press; } else if (wasAct) s->m.mode = midi::Knob; } s->page.store(); s->sync(); });
}
void MidiPage::Row::resized() { auto r = getLocalBounds().reduced(8, 5); del.setBounds(r.removeFromRight(28)); r.removeFromRight(6); learn.setBounds(r.removeFromRight(74)); r.removeFromRight(10); kind.setBounds(r.removeFromLeft(138)); r.removeFromLeft(6); num.setBounds(r.removeFromLeft(64)); r.removeFromLeft(6); chan.setBounds(r.removeFromLeft(70)); r.removeFromLeft(6); mode.setBounds(r.removeFromLeft(150)); r.removeFromLeft(6); hi.setBounds(r.removeFromRight(70)); r.removeFromRight(6); lo.setBounds(r.removeFromRight(70)); r.removeFromRight(8); target.setBounds(r); }
void MidiPage::Row::paint(Graphics& g) { auto r = getLocalBounds().toFloat().reduced(0, 2); g.setColour(Colours::black.withAlpha(0.20f).interpolatedWith(ember, flash * 0.6f)); g.fillRoundedRectangle(r, 3); }
MidiPage::Quick::Quick(MidiPage& pg, int t, int sl, const String& n, const String& su) : page(pg), target(t), slot(sl), name(n), sub(su)
{
    addAndMakeVisible(tag); addAndMakeVisible(learn); tag.onClick = tag.menu = [this] { midiMenu(page.p, tag, target, slot); }; learn.onClick = [this] { auto& p = page.p; const int g = goal(); const auto* m = p.mapOf(g); page.armed = -1; p.learn(p.learningTarget() == g ? 0 : g, m && m->only.isNotEmpty()); }; tick();
}
int MidiPage::Quick::goal() const { return slot >= 0 ? page.p.switchTarget(slot) : target; }
void MidiPage::Quick::resized() { auto r = getLocalBounds().reduced(8, 6); learn.setBounds(r.removeFromRight(84)); r.removeFromRight(6); tag.setBounds(r.removeFromRight(112)); }
void MidiPage::Quick::tick()
{
    auto& p = page.p; const int g = goal(); const auto* m = p.mapOf(g); const bool wait = g != 0 && p.learningTarget() == g; const auto t = m ? p.mapText(g) + (m->only.isNotEmpty() ? T("  (hier)") : "") : T("Nicht belegt"); const auto cl = m ? p.shares(*m) : String(); const bool o = slot < 0 || p.valueNow(onOf(slot)) > 0.5f;
    tag.setButtonText(t); tag.look(m != nullptr); learn.look(wait); learn.setButtonText(wait ? T("Drücken …") : T("Lernen")); if (t != shown || cl != clash || o != on) { shown = t; clash = cl; on = o; repaint(); }
}
void MidiPage::Quick::paint(Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(0, 2); g.setColour(Colours::black.withAlpha(0.20f)); g.fillRoundedRectangle(r, 3); auto t = r.reduced(12, 4).withTrimmedRight(204); if (slot >= 0) { lampDot(g, { t.getX() + 4, r.getCentreY() }, 3.4f, on, Colour(0xffff4a2c)); t.removeFromLeft(18); }
    const auto low = clash.isNotEmpty() ? T("Löst auch aus: ") + clash : sub; if (low.isEmpty()) put(g, name, t, 15, 1, paper); else { put(g, name, t.removeFromTop(t.getHeight() * 0.56f), 15, 1, paper); put(g, low, t, 12, 0, clash.isNotEmpty() ? warn : soft); }
}
void MidiPage::setTab(int t) { tab = t; p.learn(0); armed = -1; view.setViewPosition(0, 0); refresh(); }
MidiPage::MidiPage(GlutkernProcessor& pr) : p(pr)
{
    for (int i = 0; i < 3; ++i) { addAndMakeVisible(tabs[i]); tabs[i].onClick = [this, i] { setTab(i); }; } body.draw = [this](Graphics& g) { for (auto& h : heads) put(g, h.text, { 2, float(h.y), 600, 24 }, 14, 2, glow); };
    for (auto* c : std::initializer_list<Component*> { &view, &close, &add, &bias, &pc }) addAndMakeVisible(c); view.setViewedComponent(&body, false); view.setScrollBarsShown(true, false); close.quiet = true; close.onClick = [this] { p.learn(0); armed = -1; setVisible(false); }; pc.setButtonText(T(pc.getButtonText())); setWantsKeyboardFocus(true); add.tint = ember; add.look(true);
    add.onClick = [this] { midi::Map m; const auto l = p.lastMidi(); if (l.kind >= 0) { m.kind = l.kind; m.num = l.num; } body.addAndMakeVisible(rows.add(new Row(*this, m))); store(); resized(); view.setViewPosition(0, body.getHeight()); }; bias.onClick = [this] { const int n = p.importBiasMidi(); note = n ? String(n) + T(" Zuordnungen übernommen. Dazugehörige Presets findest du in den BIAS-Bänken.") : T("In BIAS X ist nichts belegt."); refresh(); }; pc.onClick = [this] { p.pcDirect = pc.getToggleState(); p.saveMidi(); };
}
bool MidiPage::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { close.onClick(); return true; } return false; }
void MidiPage::open() { note.clear(); refresh(); seen = p.lastMidi().count; setVisible(true); toFront(true); grabKeyboardFocus(); }
void MidiPage::refresh()
{
    rows.clear(); quick.clear(); heads.clear(); structure = p.structure(); for (int i = 0; i < 3; ++i) tabs[i].look(i == tab); add.setVisible(tab == 2); pc.setVisible(tab != 0);
    if (tab == 2) { auto l = p.maps(); for (auto& m : l) body.addAndMakeVisible(rows.add(new Row(*this, m))); }
    else if (tab == 0) for (auto& l : p.chain().lane) for (int s : l) { const auto c = caption(p, s); const int ty = p.chain().slot[s].type; body.addAndMakeVisible(quick.add(new Quick(*this, 0, s, c.isEmpty() ? nm(ty) : c, c.isEmpty() ? String() : nm(ty)))); }
    else for (int t : { (int) action::PresetPrev, (int) action::PresetNext, (int) action::BankPrev, (int) action::BankNext, (int) action::FavPrev, (int) action::FavNext, (int) action::PresetLast, (int) action::Undo, (int) action::CompareSwitch, (int) action::FinderTake, (int) action::Scene1, (int) action::Scene2, (int) action::Scene3, (int) action::Scene4, (int) action::ScenePrev, (int) action::SceneNext, GMorph + 1, (int) action::MorphGo, (int) action::MorphBack, GMorphTime + 1, (int) action::MorphToByValue, GMorphAuto + 1, midi::MixTarget + SceneLvl - MixBase, (int) action::Tap, (int) action::Tuner, (int) action::Mute, GInGain + 1, GOutGain + 1, GGate + 1, GDenoise + 1, GQuality + 1, (int) action::TransToggle, (int) action::TransDown, (int) action::TransUp, GTranspose + 1, (int) action::TuneToggle, (int) action::MidiOut, GTempo + 1, GTunerMute + 1, (int) action::Boost, (int) action::LoopMain, (int) action::LoopStop, (int) action::LoopUndo, (int) action::LoopClear, (int) action::LoopRedo, (int) action::LoopHalf, (int) action::LoopReverse, (int) action::LoopFade, (int) action::LoopEnd, (int) action::LoopArm, GLoopSnap + 1, (int) action::LoopSave, (int) action::LoopLoad, (int) action::MetroToggle, (int) action::TrackToggle, (int) action::TrackRestart, (int) action::DrumToggle, (int) action::DrumFill, (int) action::DrumNext, (int) action::DrumPrev, (int) action::NeckToggle, (int) action::NeckNext, (int) action::RawRecord, (int) action::RawPlay, (int) action::RawKeep, (int) action::VideoRecord, (int) action::SetNext, (int) action::SetPrev, (int) action::SetSongNext, (int) action::SetSongPrev, (int) action::SetStart, (int) action::SongPlay, (int) action::LiveToggle, (int) action::GuitarNext, (int) action::GuitarVariant, (int) action::GuitarSound }) if ((t != action::VideoRecord || p.video) && (t != action::MidiOut || p.keyboardPossible())) body.addAndMakeVisible(quick.add(new Quick(*this, t, -1, p.targetName(t), {})));
    pc.setToggleState(p.pcDirect, dontSendNotification); bias.setVisible(::bias::root().getChildFile("midi.json").existsAsFile()); resized(); repaint(); }
void MidiPage::store() { std::vector<midi::Map> l; for (auto* r : rows) l.push_back(r->m); p.setMaps(l); l = p.maps(); for (int i = 0; i < rows.size(); ++i) rows[i]->m.uid = l[(size_t) i].uid; }
void MidiPage::resized() { auto r = getLocalBounds().reduced(24, 18); auto top = r.removeFromTop(40); close.setBounds(top.removeFromRight(36)); auto foot = r.removeFromBottom(34); r.removeFromBottom(8); add.setBounds(foot.removeFromLeft(170)); foot.removeFromLeft(8); bias.setBounds(foot.removeFromLeft(190)); foot.removeFromLeft(18); pc.setBounds(foot); r.removeFromTop(66); view.setBounds(r); for (int i = 0, x = 24; i < 3; ++i) { const int w = i == 2 ? 170 : 128; tabs[i].setBounds(x + 240, 20, w, 34); x += w + 6; } if (tab != 2) { r.setTop(108); view.setBounds(r); if (tab == 0) pc.setBounds({}); else pc.setBounds(r.getX() + 208, foot.getY(), 600, foot.getHeight()); bias.setBounds(r.getX(), foot.getY(), 190, foot.getHeight()); }
    if (tab == 2) { body.setSize(r.getWidth() - 14, jmax(10, rows.size() * 42)); for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds(0, i * 42, body.getWidth(), 42); repaint(); return; }
    heads.clear(); const int cw = (r.getWidth() - 26) / 2, rh = tab == 0 ? 50 : 42; int y = 0; const auto block = [&](const String& t, int from, int to) { if (from >= to) return; heads.push_back({ t, y }); y += 26; for (int i = from; i < to; ++i) quick[i]->setBounds(((i - from) % 2) * (cw + 12), y + ((i - from) / 2) * rh, cw, rh); y += ((to - from + 1) / 2) * rh + 12; };
    if (tab == 0) block(T("An und aus schalten: die Bausteine dieses Presets"), 0, quick.size()); else { const auto at = [&](int t) { for (int i = 0; i < quick.size(); ++i) if (quick[i]->target == t) return i; return quick.size(); };      // jeder Block beginnt bei seinem ersten Eintrag, also stimmen die Grenzen auch nach neuen Eintraegen
        const std::pair<String, int> parts[] { { "Presets", action::PresetPrev }, { T("Szenen"), action::Scene1 }, { T("Spielen"), midi::MixTarget + SceneLvl - MixBase }, { "Looper", action::LoopMain }, { T("Üben"), action::MetroToggle }, { T("Raw-Aufnahme"), action::RawRecord }, { "Setlist", action::SetNext }, { T("Live-Ansicht"), action::LiveToggle }, { T("Gitarre"), action::GuitarNext } };
        for (size_t i = 0; i < std::size(parts); ++i) block(parts[i].first, at(parts[i].second), i + 1 < std::size(parts) ? at(parts[i + 1].second) : quick.size()); } body.setSize(r.getWidth() - 14, jmax(10, y)); body.repaint(); repaint(); }
void MidiPage::paint(Graphics& g)
{
    once(g, getLocalBounds().toFloat(), 74, [this](Graphics& q) { plate(q, getLocalBounds().toFloat(), 0); }); put(g, T("MIDI-Steuerung"), { 26, 18, 400, 40 }, 24, 2, paper); auto b = Rectangle<float>(24, 62, float(getWidth()) - 48, 32); recess(g, b, 3); const bool has = monitor.isNotEmpty(); lampDot(g, { b.getX() + 15, b.getCentreY() }, 3.2f, has); put(g, note.isNotEmpty() ? note : armed >= 0 || p.learningTarget() > 0 ? T("Jetzt den Schalter oder das Pedal bewegen …") : has ? T("Zuletzt empfangen:  ") + monitor : T("Noch keine MIDI-Nachricht. Schalte dein Gerät in der App unter Options → Audio/MIDI Settings ein."), b.reduced(30, 0), 14, 1, armed >= 0 ? glow : paper);
    if (tab != 2) { if (tab == 0 && quick.isEmpty()) put(g, T("Die Kette ist leer."), view.getBounds().toFloat(), 16, 0, soft, Justification::centred); return; } const float w = float(view.getWidth()) - 14, x = 32; for (auto [t, o] : { std::pair<String, float>{ T("Nachricht"), 0 }, { T("Nummer"), 144 }, { T("Kanal"), 214 }, { T("Auslösen"), 290 }, { T("Ziel"), 446 } }) put(g, T(t), { x + o, 102, 120, 18 }, 12, 1, soft); put(g, T("Von"), { 24 + w - 280, 102, 60, 18 }, 12, 1, soft); put(g, T("Bis"), { 24 + w - 204, 102, 60, 18 }, 12, 1, soft); if (rows.isEmpty()) put(g, T("Noch nichts belegt. „Neue Zuordnung“ legt die erste an."), view.getBounds().toFloat(), 16, 0, soft, Justification::centred);
}
void MidiPage::tick()
{
    if (! isVisible()) return; if (tab == 0 && structure != p.structure()) refresh(); for (auto* q : quick) q->tick(); if (const bool w = p.learningTarget() > 0; w != waiting) { waiting = w; repaint(0, 60, getWidth(), 40); } const auto l = p.lastMidi(); if (l.count != seen) { seen = l.count; note.clear(); static const char* k[] { "CC ", "Program Change ", "Note " }; monitor = String(k[jlimit(0, 2, l.kind)]) + String(l.num) + T(", Kanal ") + String(l.chan) + T(", Wert ") + String(l.val); if (isPositiveAndBelow(armed, rows.size())) { auto* r = rows[armed]; r->m.kind = l.kind; r->m.num = l.num; r->sync(); armed = -1; p.learn(0); store(); } for (auto* r : rows) if (r->m.kind == l.kind && r->m.num == l.num && (r->m.chan == 0 || r->m.chan == l.chan)) r->flash = 1; repaint(0, 60, getWidth(), 40); }
    for (int i = 0; i < rows.size(); ++i) { auto* r = rows[i]; if (r->learn.lit != (i == armed)) { r->learn.look(i == armed); r->learn.setButtonText(i == armed ? T("Warte …") : T("Lernen")); repaint(0, 60, getWidth(), 40); } if (r->flash > 0.01f) { r->flash *= 0.86f; r->repaint(); } else if (r->flash > 0) { r->flash = 0; r->repaint(); } }
}

// ---- Szenen und Looper
SceneBar::SceneBar(GlutkernProcessor& pr) : p(pr), morph(pr), morphTo(pr), time(pr), level(pr), solo(pr)
{
    addAndMakeVisible(solo); addAndMakeVisible(soloMore); solo.menu = [this] { midiMenu(p, solo, action::Boost); }; soloMore.onClick = [this] { if (openBoost) openBoost(); }; solo.setTooltip(T("Solo-Boost. Kurz klicken schaltet um, gedrückt halten gilt nur so lange. Rechtsklick → MIDI lernen.")); soloMore.setTooltip(T("Solo-Boost einstellen"));
    for (auto* c : std::initializer_list<Component*> { &morph, &morphTo, &time, &go, &direct, &level, &autoLevel }) addAndMakeVisible(c); autoLevel.lamp = true; morph.bar = morphTo.bar = level.bar = true; morph.set(p.global(GMorph), "Morph", nullptr, GMorph + 1, glow); morphTo.set(p.global(GMorphTo), T("zu Szene"), nullptr, GMorphTo + 1, glow); level.set(p.value(SceneLvl), T("Szenen-Pegel"), nullptr, midi::MixTarget + SceneLvl - MixBase, ember); autoLevel.onClick = [this] { auto* q = p.global(GAutoLvl); q->beginChangeGesture(); q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f); q->endChangeGesture(); }; morph.setTooltip(T("Blendet stufenlos zur Zielszene. Ideal für ein Expression-Pedal: Rechtsklick → MIDI lernen.")); autoLevel.setTooltip(T("Gleicht Presets und Szenen in der Lautheit an"));
    time.bar = go.lamp = direct.lamp = true; time.set(p.global(GMorphTime), T("Zeit"), nullptr, GMorphTime + 1, glow); time.setTooltip(T("So lange dauert die Fahrt zur Zielszene, wenn du den Morph startest."));
    go.onClick = [this] { p.morph(); }; go.menu = [this] { midiMenu(p, go, action::MorphGo); }; go.setTooltip(T("Fährt in der eingestellten Zeit zur Zielszene. Rechtsklick → MIDI lernen."));
    direct.onClick = [this] { auto* q = p.global(GMorphAuto); q->beginChangeGesture(); q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f); q->endChangeGesture(); }; direct.menu = [this] { midiMenu(p, direct, GMorphAuto + 1); }; direct.setTooltip(T("An: Schon die Wahl der Zielszene startet den Morph. Aus: Er startet erst auf Befehl."));
}
Rectangle<float> SceneBar::pad(int i) const { const float w = (float(getWidth()) - 32 - 620 - Solo) / float(NumScenes); return { 16 + w * float(i), 14, w - 6, float(getHeight()) - 28 }; }
int SceneBar::at(Point<float> q) const { for (int i = 0; i < NumScenes; ++i) if (pad(i).contains(q)) return i; return -1; }
void SceneBar::resized() { auto r = getLocalBounds().reduced(16, 13).removeFromRight(610 + Solo); { auto s = r.removeFromLeft(Solo).withTrimmedRight(14).withTrimmedLeft(4); soloMore.setBounds(s.removeFromRight(26)); s.removeFromRight(4); solo.setBounds(s); } morph.setBounds(r.removeFromLeft(128)); r.removeFromLeft(10); morphTo.setBounds(r.removeFromLeft(58)); r.removeFromLeft(10); time.setBounds(r.removeFromLeft(92)); r.removeFromLeft(10); { auto b = r.removeFromLeft(112); go.setBounds(b.removeFromTop(22)); direct.setBounds(b.removeFromBottom(22)); } r.removeFromLeft(12); level.setBounds(r.removeFromLeft(96)); r.removeFromLeft(10); autoLevel.setBounds(r.withSizeKeepingCentre(r.getWidth(), 40)); }
void SceneBar::paint(Graphics& g)
{
    rule(g, 0, float(getWidth()), 0); auto bed = pad(0).getUnion(pad(NumScenes - 1)).expanded(4, 4); recess(g, bed, 4);
    for (int i = 0; i < NumScenes; ++i)
    {
        auto r = pad(i); const bool a = i == p.scene(), u = p.sceneUsed(i) || a, learn = p.learningTarget() == (i < 4 ? action::Scene1 + i : action::Scene5 + i - 4); const auto f = u ? (a ? Colour(0xfffaf4e0) : Colour(0xffc5bea6)) : Colour(0xff2c3733); if (a) r = r.translated(0, 2).withTrimmedBottom(2); else { g.setColour(f.darker(0.55f)); g.fillRoundedRectangle(r, 4); r = r.withTrimmedBottom(4); }
        g.setGradientFill(ColourGradient(f.brighter(0.1f), 0, r.getY(), f.darker(0.10f), 0, r.getBottom(), false)); g.fillRoundedRectangle(r, 4); if (a) { g.setGradientFill(ColourGradient(ember.withAlpha(0.75f), r.getCentreX(), r.getBottom(), ember.withAlpha(0.0f), r.getCentreX(), r.getBottom() - r.getHeight() * 0.8f, true)); g.fillRoundedRectangle(r, 4); }
        const auto n = p.sceneName(i); put(g, learn ? T("MIDI …") : n, r.reduced(4, 0), n.length() < 3 ? 20.0f : 14.0f, 2, u ? night : soft.withAlpha(0.85f), Justification::centred);
        if (i == p.morphingTo()) { auto b = pad(i).reduced(4, 0).removeFromBottom(9).withHeight(4); g.setColour(night.withAlpha(0.5f)); g.fillRoundedRectangle(b, 2); g.setColour(ember); g.fillRoundedRectangle(b.withWidth(b.getWidth() * p.morphPos()), 2); }   // Fortschritt der Fahrt
    }
}
void SceneBar::mouseUp(const MouseEvent& e)
{
    const int i = at(e.position); if (i < 0) return; if (! e.mods.isPopupMenu()) { p.setScene(i); repaint(); return; } const int t = i < 4 ? action::Scene1 + i : action::Scene5 + i - 4; const auto have = p.mapText(t); PopupMenu m; m.addSectionHeader(T("Szene ") + String(i + 1) + (have.isEmpty() ? String() : " (" + have + ")")); m.addItem(1, T("Umbenennen …")); m.addItem(2, T("Aktuelle Szene hierher kopieren"), i != p.scene()); m.addItem(3, T("Leeren"), i != p.scene() && p.sceneUsed(i)); m.addSeparator(); m.addItem(4, T("MIDI lernen")); m.addItem(5, T("MIDI-Zuordnung entfernen"), have.isNotEmpty()); Component::SafePointer<SceneBar> s(this);
    m.showMenuAsync(PopupMenu::Options(), [s, i, t](int r) { if (! s) return; if (r == 1) s->rename(i); else if (r == 2) s->p.copyScene(s->p.scene(), i); else if (r == 3) s->p.clearScene(i); else if (r == 4) s->p.learn(t); else if (r == 5) s->p.clearTarget(t); s->repaint(); });
}
void SceneBar::mouseDoubleClick(const MouseEvent& e) { if (const int i = at(e.position); i >= 0) rename(i); }
void SceneBar::rename(int i) { dialog = std::make_unique<AlertWindow>(T("Szene benennen"), "", MessageBoxIconType::NoIcon); dialog->setLookAndFeel(&getLookAndFeel()); dialog->addTextEditor("n", p.sceneName(i)); dialog->addButton(T("Übernehmen"), 1, KeyPress(KeyPress::returnKey)); dialog->addButton(T("Abbrechen"), 0, KeyPress(KeyPress::escapeKey)); Component::SafePointer<SceneBar> s(this); dialog->enterModalState(true, ModalCallbackFunction::create([s, i](int ok) { if (! s) return; const auto n = s->dialog->getTextEditorContents("n"); s->dialog.reset(); if (ok) s->p.renameScene(i, n); s->repaint(); })); }
void SceneBar::tick() { solo.look(p.boostOn()); solo.setButtonText(p.learningTarget() == action::Boost ? T("MIDI …") : String("Solo")); morph.refresh(); morphTo.refresh(); time.refresh(); go.look(p.morphingTo() >= 0); direct.look(p.globalNow(GMorphAuto) > 0.5f); level.refresh(); autoLevel.look(p.globalNow(GAutoLvl) > 0.5f); uint32 k = uint32(p.scene()) + 77u * uint32(p.learningTarget()) + (p.morphingTo() < 0 ? 0u : 7919u * uint32(1 + p.morphingTo()) + 104729u * uint32(p.morphPos() * 100)); for (int i = 0; i < NumScenes; ++i) k = k * 31 + uint32(p.sceneUsed(i)) + uint32(p.sceneName(i).hashCode()); if (k != key) { key = k; repaint(); } }

LoopBar::~LoopBar() = default;
LoopBar::LoopBar(GlutkernProcessor& pr) : second(std::make_unique<LoopMore>(pr)), p(pr), level(pr)
{
    noted = p.loops.notes; open = settings::get("looper") == "mehr"; addChildComponent(*second); second->setVisible(open); addAndMakeVisible(more); more.lamp = true; more.look(open); more.setTooltip(T("Weitere Looper-Funktionen")); more.onClick = [this] { open = ! open; settings::set("looper", open ? "mehr" : ""); second->setVisible(open); more.look(open); if (changed) changed(); };
    level.bar = true; level.set(p.global(GLoopLvl), T("Loop-Pegel"), nullptr, GLoopLvl + 1, ember); addAndMakeVisible(level); const std::pair<Btn*, int> b[] { { &main, action::LoopMain }, { &stop, action::LoopStop }, { &undo, action::LoopUndo }, { &clear, action::LoopClear } }; for (auto [x, a] : b) { addAndMakeVisible(x); x->onClick = [this, a = a] { p.perform(a); }; x->menu = [this, x = x, a = a] { midiMenu(p, *x, a); }; }
}
void LoopBar::resized() { auto all = getLocalBounds(); if (open) second->setBounds(all.removeFromBottom(Extra).withTrimmedBottom(4)); auto r = all.withTrimmedTop(4).reduced(16, 8); level.setBounds(r.removeFromRight(130)); r.removeFromRight(16); more.setBounds(r.removeFromRight(92).reduced(0, 3)); r.removeFromRight(12); auto s = r.removeFromLeft(414); main.setBounds(s.removeFromLeft(120).reduced(0, 3)); for (auto* b : { &stop, &undo, &clear }) { s.removeFromLeft(6); b->setBounds(s.removeFromLeft(92).reduced(0, 3)); } r.removeFromLeft(12); track = r.reduced(0, 6); }
void LoopBar::paint(Graphics& g)
{
    rule(g, 0, float(getWidth()), 0); auto t = track.toFloat(); recess(g, t, 3); const auto& L = p.engine.looper; const int s = L.state, len = L.lenA; const double sr = jmax(1.0, L.sr); if (Time::getMillisecondCounter() < noteUntil) { const int n = p.loops.note; put(g, n == LoopFiles::Saved ? T("Gesichert: ") + p.loops.lastName() : n == LoopFiles::SaveFailed ? T("Der Loop ließ sich nicht sichern") : n == LoopFiles::TooLong ? T("Die Datei ist länger als 90 Sekunden") : T("Die Datei ließ sich nicht laden"), t.reduced(12, 0), 13, 1, n == LoopFiles::Saved ? glow : warn); return; }
    if (L.cued) { put(g, T("Wartet auf die Eins"), t.reduced(12, 0), 13, 1, glow); return; } if (s == Looper::Empty && L.armed) { put(g, T("Wartet auf den ersten Ton"), t.reduced(12, 0), 13, 1, glow); return; } if (s == Looper::Empty) { put(g, T("Looper bereit, bis 90 Sekunden"), t.reduced(12, 0), 13, 0, soft); return; }
    const float f = s == Looper::Recording ? float(len / sr / 90) : len > 0 ? float(L.posA) / float(len) : 0; const auto c = s == Looper::Recording || s == Looper::Overdub ? ember : s == Looper::Stopped ? soft : glow; g.setColour(c.withAlpha(0.35f)); g.fillRoundedRectangle(t.withWidth(jmax(4.0f, t.getWidth() * f)), 3); g.setColour(c); g.fillRect(t.getX() + t.getWidth() * f - 1, t.getY() + 3, 2.0f, t.getHeight() - 6); put(g, String(s == Looper::Recording ? T("Aufnahme") : s == Looper::Overdub ? "Overdub" : s == Looper::Stopped ? T("Gestoppt") : T("Spielt")) + "  " + String(len / sr, 1) + " s" + (L.closing ? ",  " + T("läuft bis zum Taktende") : L.ending == Looper::FadeOut ? ",  " + T("blendet aus") : L.ending == Looper::AtEnd ? ",  " + T("stoppt am Ende") : String()) + (L.half ? ",  " + T("halbes Tempo") : String()) + (L.reverse ? ",  " + T("rückwärts") : String()), t.reduced(12, 0), 13, 1, paper);
}
void LoopBar::tick() { const auto& L = p.engine.looper; const int s = L.state; level.refresh(); if (open) second->tick(); if (const int n = p.loops.notes; n != noted) { noted = n; noteUntil = Time::getMillisecondCounter() + 4000; } const uint32 k = uint32(int(L.armed) | int(L.half) << 1 | int(L.reverse) << 2 | L.ending << 3 | int(Time::getMillisecondCounter() < noteUntil) << 5 | int(L.cued) << 6); if (k != key) { key = k; repaint(); } if (s != last) { last = s; main.setButtonText(s == Looper::Empty ? T("Aufnahme") : s == Looper::Recording ? T("Loop schließen") : s == Looper::Overdub ? T("Overdub aus") : s == Looper::Stopped ? T("Abspielen") : "Overdub"); main.look(s == Looper::Recording || s == Looper::Overdub); stop.setEnabled(s != Looper::Empty && s != Looper::Stopped); clear.setEnabled(s != Looper::Empty); repaint(); } undo.setEnabled(L.canUndo); if (s != Looper::Empty && s != Looper::Stopped) repaint(track); }

// ---- Kopfzeile
Header::Header(GlutkernProcessor& pr) : p(pr), in(pr), out(pr)
{
    for (auto* b : { &prev, &next, &fav, &store, &undo, &redo, &tuner, &tap, &mute, &midi, &looper, &practice, &raw, &live, &more }) addAndMakeVisible(b); live.onClick = [this] { p.perform(action::LiveToggle); }; live.menu = [this] { midiMenu(p, live, action::LiveToggle); }; live.setTooltip(T("Live-Ansicht: Preset, Szene und Tuner groß für die Bühne")); raw.lamp = true; raw.onClick = [this] { p.studio.show = ! p.studio.show; }; raw.menu = [this] { midiMenu(p, raw, action::RawRecord); }; raw.setTooltip(T("Raw-Aufnahme: trocken aufnehmen, später den Sound ändern")); for (auto* d : { &in, &out }) { d->bar = true; addAndMakeVisible(d); } prev.quiet = next.quiet = fav.quiet = undo.quiet = redo.quiet = true; tuner.lamp = mute.lamp = looper.lamp = practice.lamp = true; in.set(p.global(GInGain), T("Eingang"), nullptr, GInGain + 1, glow); out.set(p.global(GOutGain), T("Ausgang"), nullptr, GOutGain + 1, glow);
    prev.onClick = [this] { p.stepPreset(-1); }; next.onClick = [this] { p.stepPreset(1); }; prev.menu = [this] { midiMenu(p, prev, action::PresetPrev); }; next.menu = [this] { midiMenu(p, next, action::PresetNext); }; fav.onClick = [this] { if (p.presetFile != File()) p.setFavourite(p.presetFile, ! p.isFavourite(p.presetFile)); }; store.onClick = [this] { save(); }; store.menu = [this] { saveAs(); }; store.setTooltip(T("Rechtsklick: unter neuem Namen sichern")); undo.onClick = [this] { p.undo(); }; redo.onClick = [this] { p.redo(); };
    const std::pair<Btn*, int> b[] { { &tuner, action::Tuner }, { &tap, action::Tap }, { &mute, action::Mute } }; for (auto [x, a] : b) { x->onClick = [this, a = a] { p.perform(a); }; x->menu = [this, x = x, a = a] { midiMenu(p, *x, a); }; } midi.onClick = [this] { if (openMidi) openMidi(); }; looper.onClick = [this] { p.showLooper = ! p.showLooper; }; practice.onClick = [this] { p.showPractice = ! p.showPractice; }; practice.setTooltip(T("Metronom, Drums und Backing-Track")); more.onClick = more.menu = [this] { moreMenu(); }; tap.setTooltip(T("Im Takt klicken stellt das Tempo ein")); more.setTooltip(T("Gitarre, Sprache, Buchse, Eco und Ruhemodus")); for (auto* q : { &prev, &next, &undo, &redo, &fav }) q->setTooltip(T(q->getButtonText()));
}
void Header::resized()
{
    auto r = getLocalBounds().reduced(0, 9); r.removeFromLeft(184); undo.setBounds(r.removeFromLeft(32)); redo.setBounds(r.removeFromLeft(32)); r.removeFromLeft(8); prev.setBounds(r.removeFromLeft(34)); name = r.removeFromLeft(206); next.setBounds(r.removeFromLeft(34)); fav.setBounds(r.removeFromLeft(36)); r.removeFromLeft(4); store.setBounds(r.removeFromLeft(76).reduced(0, 5)); r.removeFromLeft(14);
    auto right = r.removeFromRight(190); in.setBounds(right.removeFromLeft(90)); right.removeFromLeft(10); out.setBounds(right); r.removeFromRight(14); Btn* const bs[] { &tuner, &tap, &mute, &looper, &practice, &raw, &live, &midi, &more };
    // Breite nach der Laenge der Aufschrift in der gewaehlten Sprache, der Rest gleichmaessig verteilt
    float need[9], sum = 0; for (int i = 0; i < 9; ++i) sum += need[i] = 14 + GlyphArrangement::getStringWidth(ui::text(14.5f, 1), bs[i] == &raw ? String("00:00") : T(bs[i]->getButtonText())); const float gap = 9, room = float(r.getWidth()) - 2 * gap, free = room - sum; float x = float(r.getX());   // drei Gruppen: Spielen, Leisten, Seiten
    for (int i = 0; i < 9; ++i) { const float w = free > 0 ? need[i] + free / 9 : need[i] * room / sum; bs[i]->setBounds(Rectangle<int>(roundToInt(x), r.getY(), roundToInt(x + w) - roundToInt(x), r.getHeight()).reduced(1, 5)); x += w + (i == 2 || i == 5 ? gap : 0); }
}
PopupMenu Header::moreItems()
{
    // Oben alles, was eine eigene Seite hat, damit man es findet; darunter Einstellungen
    PopupMenu m;
    m.addSectionHeader(T("Sound")); m.addItem(85, T("Sound-Finder …"), true, p.finder.active()); m.addItem(60, T("Virtuelles Tuning …"), true, p.tune().mode > 0); if (p.keyboardPossible()) m.addItem(91, T("Gitarre als MIDI-Keyboard …"), true, p.keyboard.isOn()); m.addItem(75, T("Pedalboards …")); m.addItem(56, T("Bewegte Regler …"), true, p.moveCount() > 0); m.addItem(499, T("Gitarren-Profile …")); m.addItem(4, T("Verlauf …"), p.presetFile != File()); m.addSeparator();
    m.addSectionHeader(T("Üben")); m.addItem(52, T("Drums …"), true, p.practice.drumsOn()); m.addItem(55, T("Songs …"), true, p.songs.playing()); m.addItem(58, T("Griffbrett …"), true, p.showNeck); m.addItem(59, T("Übungs-Coach …")); m.addSeparator();
    m.addSectionHeader(T("Aufnehmen und sichern")); m.addItem(53, T("Riff-Rückblick …")); if (p.video) m.addItem(72, T("Video-Aufnahme …"), true, p.video->recording()); m.addItem(65, T("Automatische Sicherung …"), true, p.backups.running()); m.addSeparator();
    m.addSectionHeader(T("Auf der Bühne")); m.addItem(51, T("Setlists …"), true, p.sets.running()); m.addItem(57, T("Auftritts-Check …")); m.addItem(50, T("Handy-Fernbedienung …"), true, Handy::enabled()); if (p.ampPossible()) m.addItem(54, T("Zweiter Ausgang …"), true, p.ampOut() != GlutkernProcessor::AmpOff);
    // Zweite Spalte: Einstellungen. Alles in einer waere hoeher als ein kleiner Bildschirm
    m.addColumnBreak(); m.addSectionHeader(T("Gitarre steckt in")); if (auto* c = dynamic_cast<AudioParameterChoice*>(p.global(GInCh))) for (int i = 0; i < c->choices.size(); ++i) m.addItem(10 + i, T(lang::key(c->choices[i])), true, c->getIndex() == i);
    { const auto gs = p.guitars.ordered(); if (! gs.empty()) { m.addSeparator(); m.addSectionHeader(T("Gitarre")); } if (! gs.empty()) m.addItem(500, T("Ohne Profil"), true, p.guitars.active() == nullptr); for (int i = 0; i < jmin(99, (int) gs.size()); ++i) m.addItem(501 + i, p.guitars.fullName(*gs[(size_t) i]), true, gs[(size_t) i]->id == p.guitars.activeId); }
    m.addSeparator(); m.addSectionHeader(T("Rechenleistung")); m.addItem(1, T("Eco: sparsame NAM-Modelle"), true, p.globalNow(GQuality) > 0.5f); m.addItem(2, T("Ruhemodus: bei Stille schlafen"), true, p.globalNow(GSleep) > 0.5f); m.addItem(3, T("Tempo aus DAW übernehmen"), true, p.globalNow(GHostSync) > 0.5f); m.addSeparator(); PopupMenu la; for (int i = 0; i < lang::Num; ++i) la.addItem(100 + i, U8(lang::names[i]), true, lang::current == i); m.addSubMenu(T("Sprache"), la); m.addSeparator(); m.addItem(9999, "Glutkern, " + File::getSpecialLocation(File::currentExecutableFile).getLastModificationTime().formatted("%d.%m.%Y %H:%M"), false); return m;
}
void Header::moreMenu()
{
    auto m = moreItems(); Component::SafePointer<Header> s(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(more), [s](int r) { if (! s || r == 0) return; if (r == 4) { if (s->openHistory) s->openHistory(); return; } if (r == 50) { if (s->openHandy) s->openHandy(); return; } if (r == 51) { if (s->openSets) s->openSets(); return; } if (r == 55) { if (s->openSongs) s->openSongs(); return; } if (r == 52) { if (s->openDrums) s->openDrums(); return; } if (r == 53) { if (s->openPast) s->openPast(); return; } if (r == 54) { if (s->openOut) s->openOut(); return; } if (r == 85) { if (s->openFinder) s->openFinder(); return; } if (r == 56) { if (s->openMoves) s->openMoves(); return; } if (r == 57) { if (s->openCheck) s->openCheck(); return; } if (r == 58) { if (s->openNeck) s->openNeck(); return; } if (r == 65) { if (s->openBackup) s->openBackup(); return; } if (r == 75) { if (s->openBoards) s->openBoards(); return; } if (r == 59) { if (s->openCoach) s->openCoach(); return; } if (r == 72) { if (s->openVideo) s->openVideo(); return; } if (r == 60) { if (s->openTune) s->openTune(); return; } if (r == 91) { if (s->openKeys) s->openKeys(); return; } if (r == 499) { if (s->openGuitars) s->openGuitars(); } else if (r >= 500) { const auto gs = s->p.guitars.ordered(); s->p.guitars.use(r == 500 || r - 501 >= (int) gs.size() ? String() : String(gs[size_t(r - 501)]->id)); } else if (r >= 100) { lang::set(r - 100); settings::set("sprache", lang::ids[r - 100]); s->p.updateHostDisplay(); } else if (r >= 10) { auto* c = dynamic_cast<AudioParameterChoice*>(s->p.global(GInCh)); if (c) c->setValueNotifyingHost(c->convertTo0to1(float(r - 10))); } else { auto* q = s->p.global(r == 1 ? GQuality : r == 2 ? GSleep : GHostSync); q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f); } });
}
void Header::paint(Graphics& g)
{
    once(g, { 4, 5, 54, 56 }, 73, [](Graphics& q) { drawMark(q, { 6, 7, 50, 50 }); }); put(g, "Glutkern", { 66, 10, 116, 28 }, 24, 2, paper); put(g, cpu, { 67, 37, 116, 16 }, 12, 0, soft); auto n = name.toFloat().reduced(2, 0).withTrimmedBottom(1); glass(g, n, 5); const auto ink = Colour(0xff2a1a0c); if (isMouseOver()) { g.setColour(Colours::white.withAlpha(0.18f)); g.fillRoundedRectangle(n.reduced(2), 5); } auto t = n.reduced(14, 5); Path a; a.startNewSubPath(t.getRight() - 12, t.getCentreY() - 3); a.lineTo(t.getRight() - 6, t.getCentreY() + 3); a.lineTo(t.getRight(), t.getCentreY() - 3); g.setColour(ink); g.strokePath(a, PathStrokeType(1.8f)); t.removeFromRight(22);
    const auto set = p.sets.now(); const bool inSet = set.index >= 0 && p.sets.steps()[(size_t) set.index].preset == p.ownKey();
    put(g, (inSet ? String(set.index + 1) + "/" + String(set.count) + "  " + set.title : p.presetFile != File() ? (p.bank.isEmpty() ? T("Eigene") : p.bank) : p.presetName.isEmpty() ? T("Nicht gesichert") : p.presetName == p.studio.restoredName ? T("Aus Raw-Take, nicht gesichert") : T("Aus BIAS X, nicht gesichert")) + (p.dirty && p.presetFile != File() ? T(", geändert") : String()), t.removeFromTop(14), 12, 0, ink.withAlpha(0.85f)); put(g, p.presetName.isEmpty() ? T("Neuer Sound") : p.presetName, t, 20, 2, ink);
    for (int i = 0; i < 2; ++i) { auto b = (i ? out : in).getBounds().toFloat().removeFromBottom(3).translated(0, 2); const float l = jlimit(0.0f, 1.0f, (Decibels::gainToDecibels((i ? outL : inL) + 1e-6f) + 60) / 60); g.setColour(night); g.fillRoundedRectangle(b, 1.5f); g.setColour(l > 0.97f ? Colour(0xffff3b2a) : l > 0.8f ? glow : Colour(0xff7fc79a)); g.fillRoundedRectangle(b.withWidth(b.getWidth() * l), 1.5f); }
}
void Header::mouseUp(const MouseEvent& e) { if (! name.contains(e.getPosition())) return; if (e.mods.isPopupMenu()) { if (openHistory) openHistory(); } else if (openPresets) openPresets(); }
void Header::mouseMove(const MouseEvent& e) { setMouseCursor(name.contains(e.getPosition()) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }
void Header::save() { if (! p.finding() && p.presetFile != File() && p.presetFile.isAChildOf(library::presets())) { p.savePreset(p.presetFile); repaint(); } else saveAs(); }
void Header::saveAs()
{
    dialog = std::make_unique<AlertWindow>(T("Preset sichern"), "", MessageBoxIconType::NoIcon); dialog->setLookAndFeel(&getLookAndFeel()); dialog->addTextEditor("n", p.finding() ? (p.presetName + " " + T("Wunschklang")).trim() : p.presetName.isEmpty() ? T("Neuer Sound") : p.presetName, T("Name"));      // ein Fund ueberschreibt nie ungefragt das Preset, von dem er ausging
    StringArray bs { T("Eigene") }; for (auto& b : p.banks()) if (b.isNotEmpty()) bs.add(b); dialog->addComboBox("b", bs, T("Bank")); dialog->getComboBoxComponent("b")->setEditableText(true); dialog->getComboBoxComponent("b")->setText(p.bank.isEmpty() || p.presetFile == File() ? T("Eigene") : p.bank); dialog->addButton(T("Sichern"), 1, KeyPress(KeyPress::returnKey)); dialog->addButton(T("Abbrechen"), 0, KeyPress(KeyPress::escapeKey)); Component::SafePointer<Header> s(this);
    dialog->enterModalState(true, ModalCallbackFunction::create([s](int ok) { if (! s) return; const auto n = File::createLegalFileName(s->dialog->getTextEditorContents("n").trim()), b = File::createLegalFileName(s->dialog->getComboBoxComponent("b")->getText().trim()); s->dialog.reset(); if (! ok || n.isEmpty()) return; const auto f = (b.isEmpty() || b == T("Eigene") ? library::presets() : library::presets().getChildFile(b)).getChildFile(n + ".glut"); const auto go = [s, f] { if (s) { s->p.savePreset(f); s->repaint(); } }; if (f.existsAsFile() && (f != s->p.presetFile || s->p.finding())) AlertWindow::showAsync(MessageBoxOptions().withTitle(T("Schon vorhanden")).withMessage(T("Diesen Namen gibt es in der Bank schon. Ersetzen?")).withButton(T("Ersetzen")).withButton(T("Abbrechen")), [go](int r) { if (r == 1) go(); }); else go(); }));
}
void Header::tick()
{
    const float i = jmax(p.engine.inPeak.exchange(0), inL * 0.86f), o = jmax(p.engine.outPeak.exchange(0), outL * 0.86f); if (std::abs(i - inL) + std::abs(o - outL) > 0.0005f) { inL = i; outL = o; repaint(in.getBounds().getUnion(out.getBounds()).expanded(0, 4)); } for (auto* d : { &in, &out }) d->refresh();
    tuner.look(p.engine.tuning); mute.look(p.engine.muted); looper.look(p.showLooper || p.engine.looper.state != Looper::Empty); practice.look(p.showPractice || p.practice.metronomeOn() || p.practice.drumsOn() || p.practice.playing()); { const bool rc = p.studio.rec.recording(); raw.look(rc || p.studio.show || p.studio.player.playing()); raw.setButtonText(rc ? clockText(p.studio.rec.seconds()) : String("Raw")); } undo.setEnabled(p.canUndo()); redo.setEnabled(p.canRedo()); fav.look(p.presetFile != File() && p.isFavourite(p.presetFile)); fav.setEnabled(p.presetFile != File()); const auto k = p.presetName + p.bank + p.presetFile.getFullPathName() + String(int(p.dirty)) + String(p.sets.revision); if (k != key) { key = k; repaint(); }
}
TunerView::TunerView(GlutkernProcessor& pr) : p(pr)
{
    big = settings::get("tuner") == "gross"; p.stringChoice = settings::get("stimmung"); for (auto* b : { &tune, &mute, &size, &close }) addAndMakeVisible(b); tune.setTooltip(T("Stimmung, wenn du alle Saiten auf einmal anschlägst")); tune.onClick = [this] { tuningMenu(); }; mute.lamp = true; mute.setTooltip(T("Stummschalten beim Stimmen")); mute.onClick = [this] { auto* q = p.global(GTunerMute); q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f); }; mute.menu = [this] { midiMenu(p, mute, GTunerMute + 1); };
    size.onClick = [this] { big = ! big; settings::set("tuner", big ? "gross" : "kompakt"); if (changed) changed(); }; close.onClick = [this] { p.engine.tuning = false; }; tick();
}
void TunerView::resized() { auto r = getLocalBounds().reduced(8, 8); if (big) r = r.removeFromTop(32); close.setBounds(r.removeFromRight(30)); r.removeFromRight(6); size.setBounds(r.removeFromRight(86)); r.removeFromRight(6); mute.setBounds(r.removeFromRight(104)); r.removeFromRight(6); tune.setBounds(r.removeFromRight(132)); }
void TunerView::tick() { mute.look(p.globalNow(GTunerMute) > 0.5f); size.setButtonText(big ? "Kompakt" : U8("Groß")); const auto n = p.stringTuning(); String k(lang::current.load()); for (int m : n) k << " " << m; if (k != tuningKey) { tuningKey = k; tune.setButtonText(gitarre::tuningName(n)); } }
void TunerView::tuningMenu()
{
    PopupMenu m; const auto* g = p.guitars.active(); m.addItem(1, T("Wie im Gitarren-Profil") + (g ? ": " + p.guitars.fullName(*g) : String()), true, p.stringChoice.isEmpty()); auto keys = std::make_shared<StringArray>(); size_t strings = 0;
    for (auto& t : gitarre::tunings()) { if (t.notes.size() != strings) { strings = t.notes.size(); m.addSectionHeader(T("Saiten") + ": " + String((int) strings)); } String k, names; for (int n : t.notes) { k << (k.isEmpty() ? "" : " ") << n; names << " " << gitarre::noteName(n); } keys->add(k); m.addItem(1 + keys->size(), T(t.name) + "  (" + names.trim() + ")", true, p.stringChoice == k); }
    Component::SafePointer<TunerView> s(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(tune), [s, keys](int r) { if (s && r > 0) { s->p.chooseStrings(r == 1 ? String() : (*keys)[r - 2]); s->tick(); s->repaint(); } });
}
// Ein Feld je Saite, tiefste links: Notenname, Skala und Abweichung. Nicht gehoerte Saiten bleiben blass.
void TunerView::paintStrings(Graphics& g, Rectangle<float> r)
{
    const auto ink = Colour(0xff2a1a0c), red = Colour(0xffa8281a), green = Colour(0xff2c6a3c); const auto& s = p.strings; const int n = (int) s.shown.size(); if (n == 0) return; const float w = r.getWidth() / float(n);
    for (int i = 0; i < n; ++i)
    {
        const auto& q = s.shown[(size_t) i]; const bool ok = q.heard && std::abs(q.cents) < StringTuner::Fine; auto c = r.withX(r.getX() + w * float(i)).withWidth(w).reduced(big ? 14.0f : 7.0f, 0); const auto tone = ok ? green : ink.withAlpha(q.heard ? 1.0f : 0.35f); const auto name = gitarre::noteName(s.tuning[(size_t) i]); const float at = jlimit(-50.0f, 50.0f, q.cents) / 50; const auto cents = q.heard ? (roundToInt(q.cents) > 0 ? "+" : "") + String(roundToInt(q.cents)) : U8("–");
        if (i > 0) { g.setColour(ink.withAlpha(0.18f)); g.fillRect(r.getX() + w * float(i) - 0.5f, r.getY() + 6, 1.0f, r.getHeight() - 12); }
        if (! big)
        {
            put(g, name, c.removeFromLeft(34), 25, 2, tone, Justification::centredLeft); auto t = c.removeFromTop(c.getHeight() * 0.5f); put(g, cents, t.withTrimmedTop(4), 14, 1, tone, Justification::centred); const auto b = c.withTrimmedBottom(9).withTrimmedTop(2); g.setColour(ink); g.fillRect(b.getX(), b.getBottom() - 1.2f, b.getWidth(), 1.2f); g.setColour(green.withAlpha(ok ? 0.8f : 0.35f)); g.fillRect(b.withSizeKeepingCentre(jmax(5.0f, b.getWidth() * 0.06f), b.getHeight()));
            if (q.heard) { g.setColour(ok ? green : red); g.fillRoundedRectangle(b.getCentreX() + at * (b.getWidth() * 0.5f - 2) - 2, b.getY() - 2, 4, b.getHeight() + 3, 2); } continue;
        }
        // Gross: Skala senkrecht, oben zu hoch, unten zu tief
        auto foot = c.removeFromBottom(74); put(g, name, foot.removeFromTop(48), 46, 2, tone, Justification::centred); put(g, q.heard ? cents + " ct" : cents, foot, 17, 1, tone, Justification::centred); const auto b = c.withTrimmedTop(8).withTrimmedBottom(8).withSizeKeepingCentre(jmin(64.0f, c.getWidth()), c.getHeight() - 16); const auto Y = [&](float k) { return b.getCentreY() - k * b.getHeight() * 0.5f; };
        g.setColour(green.withAlpha(ok ? 0.8f : 0.3f)); g.fillRect(b.getX(), Y(0.06f), b.getWidth(), Y(-0.06f) - Y(0.06f)); g.setColour(ink.withAlpha(q.heard ? 1.0f : 0.35f)); for (int k = -5; k <= 5; ++k) { const float l = k == 0 ? b.getWidth() : k % 5 == 0 ? 26.0f : 14.0f; g.fillRect(b.getCentreX() - l / 2, Y(float(k) / 5) - 0.7f, l, 1.4f); }
        if (q.heard) { g.setColour(ok ? green : red); g.fillRoundedRectangle(b.getX() - 6, Y(at) - 3, b.getWidth() + 12, 6, 3); }
    }
}
void TunerView::paint(Graphics& g)
{
    auto r = getLocalBounds().toFloat().withTrimmedBottom(1); glass(g, r, big ? 5 : 4); const auto ink = Colour(0xff2a1a0c), red = Colour(0xffa8281a), green = Colour(0xff2c6a3c); static const char* N[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "H" }; const bool has = note.note >= 0, ok = has && std::abs(needle) < 3; const auto name = has ? T(N[note.note % 12]) : U8("–");
    if (p.strings.strummed) { paintStrings(g, big ? r.withTrimmedTop(44).withTrimmedBottom(10).reduced(24, 0) : r.withTrimmedLeft(10).withTrimmedRight(396)); return; }
    if (! big)
    {
        // Schmales Band ueber der Kette: Note, Skala, Abweichung
        put(g, name, { 16, r.getY(), 62, r.getHeight() }, 34, 2, ok ? green : ink, Justification::centredLeft); const Rectangle<float> s(92, r.getY() + 8, r.getWidth() - 92 - 538, r.getHeight() - 16); const auto X = [&](float c) { return s.getCentreX() + c / 50 * s.getWidth() * 0.5f; };
        g.setColour(green.withAlpha(ok ? 0.75f : 0.35f)); g.fillRect(Rectangle<float>(X(-3), s.getY(), X(3) - X(-3), s.getHeight())); g.setColour(ink); g.fillRect(s.getX(), s.getBottom() - 1.5f, s.getWidth(), 1.5f); for (int i = -50; i <= 50; i += 5) { const float h = i == 0 ? s.getHeight() : i % 10 == 0 ? 11.0f : 6.0f; g.fillRect(X(float(i)) - 0.6f, s.getBottom() - h, 1.2f, h); }
        if (has) { const float x = X(jlimit(-50.0f, 50.0f, needle)); g.setColour(red); g.fillRoundedRectangle(x - 2, s.getY() - 3, 4, s.getHeight() + 5, 2); } else put(g, T("Eine Saite anschlagen oder alle durchschlagen"), s.withTrimmedBottom(9), 14, 1, ink, Justification::centred);
        if (has) { auto t = Rectangle<float>(s.getRight() + 14, r.getY() + 6, 124, r.getHeight() - 12); put(g, (needle >= 0 ? "+" : "") + String(needle, 1) + " ct", t.removeFromTop(t.getHeight() * 0.55f), 17, 1, ok ? green : ink, Justification::centredRight); put(g, String(note.hz, 1) + " Hz", t, 12.5f, 0, ink, Justification::centredRight); }
        return;
    }
    const Point<float> c(r.getCentreX(), r.getBottom() + 190); const float R = 420; const auto ang = [](float cent) { return cent / 50 * 0.62f; }; Path arc; arc.addCentredArc(c.x, c.y, R, R, 0, ang(-50), ang(50), true); g.setColour(ink); g.strokePath(arc, PathStrokeType(1.6f)); Path mid; mid.addCentredArc(c.x, c.y, R + 5, R + 5, 0, ang(-3), ang(3), true); g.setColour(green); g.strokePath(mid, PathStrokeType(8));
    for (int i = -50; i <= 50; i += 5) { const bool strong = i % 10 == 0; g.setColour(ink); g.drawLine({ c.getPointOnCircumference(R, ang(float(i))), c.getPointOnCircumference(R + (strong ? 16.0f : 9.0f), ang(float(i))) }, strong ? 2.0f : 1.2f); if (strong) put(g, (i > 0 ? "+" : "") + String(i), Rectangle<float>(50, 18).withCentre(c.getPointOnCircumference(R + 29, ang(float(i)))), 14, 1, ink, Justification::centred); }
    put(g, name, { r.getX() + 40, r.getCentreY() - 40, 170, 130 }, 120, 2, ok ? green : ink, Justification::centred); put(g, has ? String(note.hz, 1) + " Hz" : String(), { r.getRight() - 230, r.getCentreY() - 10, 180, 34 }, 26, 1, ink, Justification::centredRight); put(g, has ? (needle >= 0 ? "+" : "") + String(needle, 1) + " ct" : String(), { r.getRight() - 230, r.getCentreY() + 24, 180, 26 }, 18, 1, ink, Justification::centredRight);
    { Graphics::ScopedSaveState ss(g); g.reduceClipRegion(r.reduced(3).toNearestInt()); if (has) { const float a = ang(jlimit(-52.0f, 52.0f, needle)); g.setColour(Colours::black.withAlpha(0.18f)); g.drawLine({ c.translated(4, 3), c.getPointOnCircumference(R + 8, a).translated(4, 3) }, 3); g.setColour(red); g.drawLine({ c, c.getPointOnCircumference(R + 8, a) }, 2.4f); } }
    if (! has) put(g, T("Eine Saite anschlagen oder alle durchschlagen"), r.removeFromBottom(60), 16, 0, ink, Justification::centred);
}

// ---- Alles zusammen
Panel::Panel(GlutkernProcessor& pr) : p(pr), header(pr), chain(pr), inspector(pr), scenes(pr), loop(pr), tuner(pr), presets(pr), midi(pr), practice(std::make_unique<PracticeView>(pr))
{
    addChildComponent(*practice);
    for (auto* c : std::initializer_list<Component*> { &header, &chain, &inspector, &scenes, &loop }) addAndMakeVisible(c); for (auto* c : std::initializer_list<Component*> { &tuner, &picker, &presets, &midi }) addChildComponent(c);
    chain.onSelect = [this](int s) { if (s != -1) p.showPractice = false; inspector.show(s); }; chain.onAdd = [this](int l, int i) { if (p.chain().freeSlot() < 0) { AlertWindow::showAsync(MessageBoxOptions().withTitle(T("Kette voll")).withMessage(T("Es passen 16 Bausteine in einen Sound. Entferne zuerst einen.")).withButton("OK"), nullptr); return; } showPicker(T("Baustein einsetzen"), [this, l, i](int t) { const int s = p.addBlock(t, l, i); chain.rebuild(); if (s >= 0) { chain.selected = -1; chain.select(s); } }); picker.boards.setVisible(true); picker.openBoards = [this, l, i] { openBoards(); chain.aimLane = l; chain.aimIndex = i; chain.repaint(); }; }; chain.onSwap = [this](int s) { showPicker(T("Tauschen gegen"), [this, s](int t) { p.changeType(s, t); chain.rebuild(); inspector.show(s); }); };
    header.openPresets = [this] { if (presets.isVisible()) presets.setVisible(false); else { picker.setVisible(false); midi.setVisible(false); presets.open(); } }; header.openMidi = [this] { if (midi.isVisible()) midi.close.onClick(); else { picker.setVisible(false); presets.setVisible(false); midi.open(); } }; tuner.changed = [this] { resized(); tuner.repaint(); }; p.onMaps = [this] { if (midi.isVisible()) midi.refresh(); }; loop.changed = [this] { resized(); }; lastStructure = p.structure(); 
    raw = std::make_unique<RawBar>(p); rawPage = std::make_unique<RawPage>(p); addChildComponent(*raw); addChildComponent(*rawPage); raw->openList = [this] { if (rawPage->isVisible()) rawPage->setVisible(false); else { for (auto* c : std::initializer_list<Component*> { &picker, &presets, &midi, t3k.get() }) c->setVisible(false); rawPage->open(); } }; t3k = std::make_unique<T3kView>(p); addChildComponent(*t3k); inspector.list.openTones = [this](int s) { for (auto* c : pages()) if (c != t3k.get()) c->setVisible(false); t3k->open(s); }; for (auto* f : { &header.openPresets, &header.openMidi }) *f = [this, old = *f] { rawPage->setVisible(false); t3k->setVisible(false); old(); };
    sets = std::make_unique<SetPage>(p); addChildComponent(*sets); presets.openSets = [this] { for (auto* c : std::initializer_list<Component*> { &picker, &presets, &midi, rawPage.get() }) c->setVisible(false); if (history) history->setVisible(false); if (handy) handy->shut(); if (guitarPage) guitarPage->setVisible(false); sets->open(); }; sets->openPresets = [this] { sets->setVisible(false); presets.open(); };      // laeuft eine Setlist, oeffnet der Presetname sie statt der Baenke
    header.openPresets = [this, old = header.openPresets] { if (sets->isVisible()) sets->setVisible(false); else if (p.sets.running() && ! presets.isVisible()) presets.openSets(); else old(); }; for (auto* f : { &header.openMidi, &raw->openList }) *f = [this, old = *f] { sets->setVisible(false); old(); };
    history = std::make_unique<HistoryPage>(p); addChildComponent(*history); for (auto* f : { &header.openPresets, &header.openMidi, &raw->openList }) *f = [this, old = *f] { history->setVisible(false); old(); }; header.openHistory = presets.openHistory = [this] { if (history->isVisible()) { history->setVisible(false); return; } for (auto* c : std::initializer_list<Component*> { &picker, &presets, &midi, rawPage.get() }) c->setVisible(false); if (sets) sets->setVisible(false); if (handy) handy->shut(); if (guitarPage) guitarPage->setVisible(false); history->open(); };
    header.openSets = [this] { presets.openSets(); }; header.openDrums = [this] { for (auto* c : pages()) if (c) c->setVisible(false); p.showPractice = true; practice->setTab(true); };
    handy = std::make_unique<HandyView>(p); addChildComponent(*handy); header.openHandy = [this] { for (auto* c : std::initializer_list<Component*> { &picker, &presets, &midi, rawPage.get() }) c->setVisible(false); if (sets) sets->setVisible(false); if (history) history->setVisible(false); if (guitarPage) guitarPage->setVisible(false); handy->open(); }; for (auto* f : { &header.openPresets, &header.openMidi, &raw->openList }) *f = [this, old = *f] { handy->shut(); old(); };
    guitarPage = std::make_unique<GuitarPage>(p); addChildComponent(*guitarPage); header.openGuitars = [this] { for (auto* c : std::initializer_list<Component*> { &picker, &presets, &midi, rawPage.get() }) c->setVisible(false); if (sets) sets->setVisible(false); if (history) history->setVisible(false); if (handy) handy->shut(); guitarPage->open(); }; for (auto* f : { &header.openPresets, &header.openMidi, &raw->openList }) *f = [this, old = *f] { guitarPage->setVisible(false); old(); };
    tune = std::make_unique<TuneView>(p); addChildComponent(*tune); chain.openTune = header.openTune = [this] { tune->tick(); tune->setVisible(! tune->isVisible()); tune->toFront(false); };
    keys = std::make_unique<KeysView>(p); addChildComponent(*keys); header.openKeys = [this] { keys->tick(); keys->setVisible(! keys->isVisible()); keys->toFront(false); };
    boost = std::make_unique<BoostView>(p); addChildComponent(*boost); scenes.openBoost = [this] { boost->tick(); boost->setVisible(! boost->isVisible()); boost->toFront(false); };
    pastPage = std::make_unique<PastPage>(p); addChildComponent(*pastPage); const auto alone = [this] { for (auto* c : pages()) if (c != pastPage.get()) c->setVisible(false); }; header.openPast = raw->openPast = [this, alone] { if (pastPage->isVisible()) pastPage->setVisible(false); else { alone(); pastPage->open(); } }; rawPage->openCut = [this, alone](const File& f) { if (! pastPage->open(f)) return false; alone(); return true; };
    outPage = std::make_unique<OutView>(p); addChildComponent(*outPage); header.openOut = [this] { for (auto* c : pages()) if (c != outPage.get()) c->setVisible(false); if (handy) handy->shut(); outPage->open(); };
    songs = std::make_unique<SongPage>(p); addChildComponent(*songs); header.openSongs = presets.openSongs = sets->openSongs = [this] { for (auto* c : pages()) if (c != songs.get() && c != handy.get()) c->setVisible(false); handy->shut(); songs->open(); };
    practice->openSongs = header.openSongs; songs->openPresets = [this] { songs->setVisible(false); presets.open(); }; songs->openSets = [this] { presets.openSets(); }; songs->openPractice = [this](bool drums) { header.openDrums(); practice->setTab(drums); };
    for (auto* f : { &header.openPresets, &header.openMidi, &raw->openList, &header.openHistory, &presets.openHistory, &presets.openSets, &header.openHandy, &header.openGuitars, &header.openDrums }) *f = [this, old = *f] { songs->setVisible(false); old(); };
    moves = std::make_unique<MovePage>(p); addChildComponent(*moves); header.openMoves = [this] { if (moves->isVisible()) moves->setVisible(false); else { for (auto* c : pages()) if (c != moves.get() && c != handy.get()) c->setVisible(false); handy->shut(); moves->open(-1); } };
    check = std::make_unique<CheckPage>(p); addChildComponent(*check); header.openCheck = sets->openCheck = [this] { for (auto* c : pages()) if (c != check.get() && c != handy.get()) c->setVisible(false); handy->shut(); check->open(); }; check->openMidi = [this] { check->setVisible(false); header.openMidi(); }; check->openSets = [this] { check->setVisible(false); header.openSets(); };
    neck = std::make_unique<NeckView>(p); addChildComponent(*neck); neck->toBack(); header.openNeck = [this] { p.showNeck = ! p.showNeck; if (p.showNeck) p.showPractice = true; };      // keine ganze Seite: ersetzt nur die Kette, Ueben bleibt darunter sichtbar
    backup = std::make_unique<BackupPage>(p); addChildComponent(*backup); header.openBackup = [this] { if (backup->isVisible()) backup->setVisible(false); else { for (auto* c : pages()) if (c != backup.get() && c != handy.get()) c->setVisible(false); handy->shut(); backup->open(); } };
    boards = std::make_unique<BoardView>(p, chain); addChildComponent(*boards); boards->onClose = [this] { closeBoards(); }; chain.openBoards = [this](int s) { if (boards->isVisible()) closeBoards(); else openBoards(s); }; header.openBoards = [this] { for (auto* c : pages()) if (c && c != handy.get()) c->setVisible(false); handy->shut(); openBoards(); };
    coach = std::make_unique<CoachPage>(p); addChildComponent(*coach); header.openCoach = practice->timing.open = [this] { if (coach->isVisible()) coach->setVisible(false); else { for (auto* c : pages()) if (c != coach.get() && c != handy.get()) c->setVisible(false); handy->shut(); coach->open(); } };
    finder = std::make_unique<FinderPage>(p); addChildComponent(*finder); finder->saveAs = [this] { header.saveAs(); }; header.openFinder = [this] { if (finder->isVisible()) finder->setVisible(false); else { for (auto* c : pages()) if (c != finder.get() && c != handy.get()) c->setVisible(false); handy->shut(); finder->open(); } };
    videoPage = std::make_unique<VideoPage>(p); addChildComponent(*videoPage); header.openVideo = [this] { if (! p.video) return; for (auto* c : pages()) if (c != videoPage.get() && c != handy.get()) c->setVisible(false); handy->shut(); videoPage->open(); };
    setSize(GlutkernEditor::W, GlutkernEditor::H); selectDefault();
}
void Panel::openBoards(int s) { p.showPractice = false; p.showNeck = false; practice->setVisible(false); inspector.setVisible(false); boards->open(s); }
void Panel::closeBoards(bool back) { if (! boards->isVisible()) return; boards->shut(); if (! back) return; inspector.setVisible(true); if (inspector.slot >= 0 && p.chain().slot[inspector.slot].type >= 0) chain.select(inspector.slot); else selectDefault(); }
Panel::~Panel() = default;
void Panel::showPicker(const String& t, std::function<void(int)> f) { picker.title = t; picker.chosen = std::move(f); picker.hover = -1; picker.openBoards = nullptr; picker.boards.setVisible(false); picker.setVisible(true); picker.toFront(true); }
void Panel::selectDefault() { int s = -1; for (int cat : { (int) CatAmp, -1 }) if (s < 0) for (auto& l : p.chain().lane) for (int x : l) if (s < 0 && (cat < 0 || info(p.chain().slot[x].type).cat == cat)) s = x; chain.selected = s; chain.rebuild(); inspector.show(s); }
std::vector<Component*> Panel::pages() { return { &picker, &presets, &midi, rawPage.get(), sets.get(), songs.get(), history.get(), handy.get(), guitarPage.get(), t3k.get(), outPage.get(), pastPage.get(), moves.get(), check.get(), backup.get(), coach.get(), finder.get(), videoPage.get() }; }
void Panel::resized()
{
    auto r = getLocalBounds().reduced(18, 0); header.setBounds(r.removeFromTop(66)); r.removeFromBottom(12); const bool lp = p.showLooper || p.engine.looper.state != Looper::Empty; loop.setVisible(lp); if (lp) { loop.setBounds(r.removeFromBottom(loop.height())); r.removeFromBottom(8); } const bool rw = raw->active(); raw->setVisible(rw); if (rw) { raw->setBounds(r.removeFromBottom(54)); r.removeFromBottom(8); } scenes.setBounds(r.removeFromBottom(70)); boost->setBounds(jmin(scenes.getX() + scenes.solo.getRight() - BoostView::Wide / 2, scenes.getRight() - BoostView::Wide), scenes.getY() - BoostView::High - 4, BoostView::Wide, BoostView::High); r.removeFromBottom(8); const auto main = r; const bool band = p.engine.tuning && ! tuner.big; auto top = r.removeFromTop(lp && rw ? 292 : lp || rw ? (loop.open ? 296 : 318) : 352); if (band) { tuner.setBounds(top.removeFromTop(48)); top.removeFromTop(6); } else tuner.setBounds(top); chain.setBounds(top); neck->setBounds(top); keys->setBounds(header.getRight() - KeysView::Wide, header.getBottom() + 4, KeysView::Wide, KeysView::High); tune->setBounds(jmin(chain.getX() + 560, chain.getRight() - TuneView::Wide), chain.getY() + 46, TuneView::Wide, TuneView::High); r.removeFromTop(8); inspector.setBounds(r); practice->setBounds(r); boards->setBounds(r); tuner.resized(); for (auto* c : pages()) c->setBounds(main);
}
void Panel::paint(Graphics& g)
{
    once(g, getLocalBounds().toFloat(), 72, [this](Graphics& g) {
    plate(g, getLocalBounds().toFloat(), 0); });
}
void Panel::tick()
{
    if (p.showPractice) closeBoards(false); boards->tick();      // beide liegen an derselben Stelle
    if (practice->isVisible() != p.showPractice)      // liegt an der Stelle der Bausteinregler; solange ist kein Baustein gewaehlt
    {
        practice->setVisible(p.showPractice); inspector.setVisible(! p.showPractice); if (p.showPractice) p.practice.recall(); else if (chain.selected == -1) { if (inspector.slot == -1) selectDefault(); else { chain.selected = inspector.slot; chain.repaint(); } }
    }
    practice->tick(); if (neck->isVisible() != p.showNeck) { neck->setVisible(p.showNeck); chain.setVisible(! p.showNeck); if (p.showNeck) { closeBoards(! p.showPractice); for (auto* c : pages()) if (c != handy.get() && c != outPage.get()) c->setVisible(false); handy->shut(); outPage->shut(); neck->refresh(); } } neck->tick();
    if (outPage->isVisible()) { for (auto* c : pages()) if (c != outPage.get() && c->isVisible()) outPage->shut(); outPage->tick(); }      // eine andere Seite wurde geoeffnet
    handy->tick(); ++count; if (raw->isVisible() != raw->active()) resized(); raw->tick(); if (rawPage->isVisible()) rawPage->tick(); sets->tick(); songs->tick(); if (history->isVisible()) history->tick(); if (guitarPage->isVisible()) guitarPage->tick(); if (t3k->isVisible()) for (auto* c : pages()) if (c != t3k.get() && c->isVisible()) t3k->setVisible(false);      // eine andere Seite wurde geoeffnet
    if (check->isVisible()) { for (auto* c : pages()) if (c != check.get() && c->isVisible()) check->setVisible(false); check->tick(); }
    if (std::exchange(p.videoWish, false) && ! p.showLive) header.openVideo(); if (videoPage->isVisible()) { for (auto* c : pages()) if (c != videoPage.get() && c->isVisible()) videoPage->setVisible(false); if (p.showLive && ! p.video->recording()) videoPage->setVisible(false); } videoPage->tick();      // in der Live-Ansicht laeuft nur eine begonnene Aufnahme weiter
    if (tune->isVisible()) { tune->tick(); for (auto* c : pages()) if (c->isVisible()) tune->setVisible(false); }
    if (keys->isVisible()) { keys->tick(); for (auto* c : pages()) if (c->isVisible()) keys->setVisible(false); }
    if (boost->isVisible()) { boost->tick(); for (auto* c : pages()) if (c->isVisible()) boost->setVisible(false); }
    if (pastPage->isVisible()) { for (auto* c : pages()) if (c != pastPage.get() && c->isVisible()) pastPage->setVisible(false); pastPage->tick(); }
    if (const int w = std::exchange(p.moveWish, -1); w >= 0) { moves->setVisible(false); header.openMoves(); moves->show(w); } if (moves->isVisible()) for (auto* c : pages()) if (c != moves.get() && c->isVisible()) moves->setVisible(false); moves->tick();
    if (backup->isVisible()) { for (auto* c : pages()) if (c != backup.get() && c->isVisible()) backup->setVisible(false); backup->tick(); }
    if (coach->isVisible()) { for (auto* c : pages()) if (c != coach.get() && c->isVisible()) coach->setVisible(false); coach->tick(); }
    if (finder->isVisible()) for (auto* c : pages()) if (c != finder.get() && c->isVisible()) finder->setVisible(false); finder->tick();      // eine andere Seite wurde geoeffnet: der eigene Sound kommt zurueck
    t3k->tick(); if (loop.isVisible() != (p.showLooper || p.engine.looper.state != Looper::Empty)) resized(); const bool other = p.presetFile != lastPreset || p.presetName != lastName; if (other) { lastPreset = p.presetFile; lastName = p.presetName; lastStructure = p.structure(); selectDefault(); if (boards->isVisible()) chain.pick(true); if (presets.isVisible()) presets.grid.repaint(); } else if (p.structure() != lastStructure) { lastStructure = p.structure(); chain.rebuild(); const int s = chain.selected; if (s >= 0 || s == ChainView::Mixer) inspector.show(s); else if (inspector.slot != -1) inspector.show(-1); }
    if (p.showPractice && chain.selected != -1) { chain.selected = -1; chain.repaint(); }
    header.tick(); chain.tick(); inspector.tick(); scenes.tick(); loop.tick(); midi.tick(); if (count % 15 == 0) { const auto c = (p.engine.asleep ? T("Ruhe  ") : "DSP " + String(p.load * 100, 1) + " %") + (p.getSampleRate() > 0 && p.getLatencySamples() > 0 ? ", " + String(p.getLatencySamples() / p.getSampleRate() * 1000, 1) + " ms" : String()); if (c != header.cpu) { header.cpu = c; header.repaint(0, 0, 184, 66); } }
    if (tuner.isVisible() != p.engine.tuning) { tuner.setVisible(p.engine.tuning); resized(); if (tuner.big) { tuner.toFront(false); for (auto* c : std::initializer_list<Component*> { &picker, &presets, &midi, sets.get() }) if (c->isVisible()) c->toFront(false); } } tuner.tick(); p.tickStrings(); if (p.engine.tuning && count % 2 == 0) { const auto n = p.engine.tuner.analyse(); if (n.note >= 0) { tuner.needle = n.note == tuner.note.note ? tuner.needle + (n.cents - tuner.needle) * 0.35f : n.cents; tuner.note = n; } else if (count % 40 == 0) tuner.note = n; tuner.repaint(); }
}
} // namespace ui

// Unter Windows sind viele Bildschirme durch die Vergroesserung auf 125 oder 150 % kleiner als das Fenster. Es faengt dann passend an, mit Platz fuer Titelleiste und Rand.
static double fitting()
{
   #if JUCE_WINDOWS
    if (const auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) return jlimit(0.6, 1.0, jmin((d->userArea.getWidth() - 20) / double(GlutkernEditor::W), (d->userArea.getHeight() - 50) / double(GlutkernEditor::H)));
   #endif
    return 1;
}
GlutkernEditor::GlutkernEditor(GlutkernProcessor& pr) : AudioProcessorEditor(pr), p(pr) { LookAndFeel::setDefaultLookAndFeel(&look); setLookAndFeel(&look); fresh(); setResizable(true, true); setResizeLimits(W * 6 / 10, H * 6 / 10, W * 2, H * 2); getConstrainer()->setFixedAspectRatio(double(W) / H); const double f = fitting(); setSize(roundToInt(W * f), roundToInt(H * f)); startTimerHz(30); }
GlutkernEditor::~GlutkernEditor() { stopTimer(); liveWindow.reset(); live.reset(); p.showLive = false; p.onMaps = nullptr; p.learn(0); setLookAndFeel(nullptr); if (&LookAndFeel::getDefaultLookAndFeel() == &look) LookAndFeel::setDefaultLookAndFeel(nullptr); }
void GlutkernEditor::fresh() { language = lang::current; panel = std::make_unique<ui::Panel>(p); addAndMakeVisible(*panel); panel->toBack(); if (getWidth() > 0) resized(); }   // auch nach einem Sprachwechsel
void GlutkernEditor::resized() { if (! panel) return; panel->setTransform(AffineTransform::scale(float(getWidth()) / W)); panel->setBounds(0, 0, W, H); if (live && ! liveWindow) live->setBounds(getLocalBounds()); }
void GlutkernEditor::timerCallback() { if (language != lang::current) fresh(); panel->tick(); syncLive(); }
// Live-Ansicht oeffnen, schliessen oder zwischen Fenster und Vollbild umziehen. Nur hier, nie aus ihren eigenen Rueckrufen.
void GlutkernEditor::syncLive()
{
    if (! p.showLive) { if (live) { liveWindow.reset(); live.reset(); } return; }
    if (! live)
    {
        liveFull = settings::get("live", p.wrapperType == AudioProcessor::wrapperType_Standalone ? "voll" : "fenster") == "voll"; live = std::make_unique<ui::LiveView>(p); live->screen = [this] { liveFull = ! liveFull; settings::set("live", liveFull ? "voll" : "fenster"); }; live->song = [this](ui::LiveSong& s) { const auto& so = p.songs; if (! p.sets.running()) { if (so.name().isEmpty() || p.presetFile != library::presets().getChildFile(so.song().preset)) return false; s = live->bankSong(); s.title = so.name(); s.notes = so.song().notes; return true; } if (so.name().isNotEmpty() && p.sets.songOf(p.sets.index()) == so.name()) s.notes = so.song().notes; const auto n = p.sets.now(); s.title = n.title; s.part = n.part; s.next = n.next; s.at = n.index; s.count = n.count; return true; }; live->step = [this](int d) { if (! p.sets.running()) return false; p.sets.next(d); return true; }; live->look(liveFull); if (! liveFull) { addAndMakeVisible(*live); live->setBounds(getLocalBounds()); live->grabKeyboardFocus(); }
    }
    if (liveFull != (liveWindow != nullptr)) { live->look(liveFull); if (liveFull) { removeChildComponent(live.get()); liveWindow = std::make_unique<ui::LiveWindow>(*live, getScreenBounds()); } else { liveWindow.reset(); addAndMakeVisible(*live); live->setBounds(getLocalBounds()); live->grabKeyboardFocus(); } }
    live->tick();
}
bool GlutkernEditor::isInterestedInFileDrag(const StringArray& f) { for (auto& x : f) if (File(x).hasFileExtension("nam;wav;aif;aiff;flac;glut;json") || File(x).getChildFile("data.json").existsAsFile()) return true; return false; }
void GlutkernEditor::filesDropped(const StringArray& fs, int, int)
{
    for (auto& x : fs)
    {
        const File f(x); if (f.isDirectory() || f.hasFileExtension("glut;json")) { p.loadPreset(f); continue; } const bool cab = ! f.hasFileExtension("nam"); const auto d = library::import(f, cab ? library::cabs() : library::models()); const int want = cab ? TCab : TNam; int s = panel->chain.selected; const bool amp = s >= 0 && ! cab && info(p.chain().slot[s].type).cat == CatAmp; if (s < 0 || (! amp && p.chain().slot[s].type != want)) { s = -1; for (auto& l : p.chain().lane) for (int y : l) if (s < 0 && (p.chain().slot[y].type == want || (! cab && p.chain().slot[y].type == TTube))) s = y; }
        if (s >= 0) { p.changeType(s, want); p.setFile(s, d); } else s = p.addBlock(want, Pre, 99, d); panel->chain.selected = s; panel->chain.rebuild(); panel->inspector.show(s);
    }
}
