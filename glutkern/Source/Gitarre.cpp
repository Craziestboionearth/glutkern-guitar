#include "Gitarre.h"
#include "PluginProcessor.h"
using namespace juce;

namespace gitarre
{
const char* pickupName(int i) { static const char* n[] { "Keiner", "Single-Coil", "P-90", "Mini-Humbucker", "Humbucker", "Aktiver Humbucker" }; return n[jlimit(0, NumPickups - 1, i)]; }
const char* variantName(int i) { static const char* n[] { "Normal", "Split", "Parallel", "Phase gedreht", "Boost", "Piezo" }; return n[jlimit(0, NumVariants - 1, i)]; }
static bool humbucker(int t) { return t == MiniHum || t == Humbucker || t == ActiveHum; }
double bandHz(int b) { return 62.5 * std::pow(2.0, b / 3.0); }
String noteName(int m) { static const char* N[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "H" }; return T(N[((m % 12) + 12) % 12]); }

const std::vector<Tuning>& tunings()
{
    static const std::vector<Tuning> t {
        { "Standard", { 40, 45, 50, 55, 59, 64 } }, { "Halbton tiefer", { 39, 44, 49, 54, 58, 63 } }, { "Ganzton tiefer", { 38, 43, 48, 53, 57, 62 } }, { "Drop D", { 38, 45, 50, 55, 59, 64 } }, { "Drop C#", { 37, 44, 49, 54, 58, 63 } }, { "Drop C", { 36, 43, 48, 53, 57, 62 } }, { "Drop B", { 35, 42, 47, 52, 56, 61 } }, { "DADGAD", { 38, 45, 50, 55, 57, 62 } }, { "Open G", { 38, 43, 50, 55, 59, 62 } }, { "Open D", { 38, 45, 50, 54, 57, 62 } }, { "Open E", { 40, 47, 52, 56, 59, 64 } },
        { "Standard", { 35, 40, 45, 50, 55, 59, 64 } }, { "Halbton tiefer", { 34, 39, 44, 49, 54, 58, 63 } }, { "Drop A", { 33, 40, 45, 50, 55, 59, 64 } }, { "Drop G#", { 32, 39, 44, 49, 54, 58, 63 } },
        { "Standard", { 30, 35, 40, 45, 50, 55, 59, 64 } }, { "Drop E", { 28, 35, 40, 45, 50, 55, 59, 64 } } };
    return t;
}
String tuningName(const std::vector<int>& n) { for (auto& t : tunings()) if (t.notes == n) return T(t.name); return T("Eigene Stimmung"); }

// ---- Ausstattung
Guitar Guitar::fresh(const String& n) { Guitar g; g.id = Uuid().toString(); g.name = n; g.sync(); return g; }
void Guitar::defaultPositions()
{
    const bool n = pickup[Neck] != None, m = pickup[Middle] != None, b = pickup[Bridge] != None;
    if (n && m && b) positions = { 4, 6, 2, 3, 1 }; else if (n + m + b == 2) { const int lo = n ? 1 : 2, hi = b ? 4 : 2; positions = { hi, lo | hi, lo }; } else if (n || m || b) positions = { n ? 1 : m ? 2 : 4 }; else positions.clear();
}
void Guitar::sync()
{
    std::vector<Sound> was; was.swap(sounds); for (auto& s : parked) was.push_back(std::move(s)); parked.clear(); std::vector<int> seen;
    const auto add = [&](int mk, int v) { for (auto& s : was) if (s.mask == mk && s.variant == v) { sounds.push_back(std::move(s)); s.mask = -1; return; } Sound s; s.mask = mk; s.variant = v; sounds.push_back(s); };
    for (int mk : positions)
    {
        if (mk == 0 || std::find(seen.begin(), seen.end(), mk) != seen.end()) continue; seen.push_back(mk); bool hum = false; int cnt = 0; for (int i = 0; i < 3; ++i) if (mk >> i & 1) { ++cnt; hum = hum || humbucker(pickup[i]); }
        add(mk, Normal); if (split && hum) add(mk, Split); if (parallel && hum) add(mk, Parallel); if (phase && cnt > 1) add(mk, Phase); if (boost && seen.size() == 1) add(mk, Boost);
    }
    if (piezo) add(0, Piezo); for (auto& s : was) if (s.mask >= 0 && s.measured()) parked.push_back(std::move(s));      // kommt die Stellung zurueck, ist auch ihre Messung wieder da
}
String Guitar::variantText() const
{
    if (label.isNotEmpty()) return label; String t; for (auto& q : tunings()) if (q.notes == tuning) t = T(q.name); if (t.isEmpty()) for (int n : tuning) t << (t.isEmpty() ? "" : " ") << noteName(n); return t;
}
bool Guitar::sameBuild(const Guitar& o) const { return std::equal(pickup, pickup + 3, o.pickup) && positions == o.positions && split == o.split && parallel == o.parallel && phase == o.phase && boost == o.boost && piezo == o.piezo && tuning.size() == o.tuning.size(); }
void Guitar::takeBuild(const Guitar& o) { std::copy(o.pickup, o.pickup + 3, pickup); positions = o.positions; frets = o.frets; volumes = o.volumes; tones = o.tones; split = o.split; parallel = o.parallel; phase = o.phase; boost = o.boost; piezo = o.piezo; name = o.name; sync(); }
String Guitar::build(const Sound& s) const { String r; for (int i = 0; i < 3; ++i) if (s.mask >> i & 1) r << pickup[i]; r << "/"; for (int n : tuning) r << n << ","; return r; }
String Guitar::placeText(int m) const { static const char* n[] { "Hals", "Mitte", "Steg" }; StringArray a; for (int i = 2; i >= 0; --i) if (m >> i & 1) a.add(T(n[i])); return a.isEmpty() ? T("Piezo") : a.joinIntoString(" + "); }
String Guitar::soundText(const Sound& s) const { return s.variant == Piezo ? T("Piezo") : placeText(s.mask) + (s.variant == Normal ? String() : ", " + T(variantName(s.variant))); }
String Guitar::controlsText() const { return volumes > 0 && tones > 0 ? T("Volume und Tone ganz auf") : volumes > 0 ? T("Volume ganz auf") : tones > 0 ? T("Tone ganz auf") : String(); }
float Guitar::noiseFloor() const { float n = -200; for (auto& s : sounds) if (usable(s) && s.t[Silence].ok) n = jmax(n, s.noise); return n; }

template <typename C> static String joined(const C& c, int dec) { String s; for (auto v : c) s << (s.isEmpty() ? "" : " ") << (dec > 0 ? String(double(v), dec) : String(int(v))); return s; }
template <typename N> static std::vector<N> parted(const String& s) { std::vector<N> r; for (auto& x : StringArray::fromTokens(s, " ", "")) if (x.isNotEmpty()) { const double v = x.getDoubleValue(); r.push_back(N(std::isfinite(v) ? v : 0)); } return r; }
std::unique_ptr<XmlElement> Guitar::toXml() const
{
    auto x = std::make_unique<XmlElement>("Gitarre"); x->setAttribute("format", 1); x->setAttribute("id", id); x->setAttribute("name", name); x->setAttribute("notiz", note); if (group.isNotEmpty()) x->setAttribute("instrument", group); if (label.isNotEmpty()) x->setAttribute("variante", label); x->setAttribute("stimmung", joined(tuning, 0)); x->setAttribute("buende", frets); x->setAttribute("tonabnehmer", joined(pickup, 0)); x->setAttribute("schalter", joined(positions, 0));
    x->setAttribute("split", split); x->setAttribute("parallel", parallel); x->setAttribute("phase", phase); x->setAttribute("boost", boost); x->setAttribute("piezo", piezo); x->setAttribute("volume", volumes); x->setAttribute("tone", tones); x->setAttribute("klanganteil", eq); x->setAttribute("gleichlaut", even);
    for (auto* l : { &sounds, &parked }) for (auto& s : *l)
    {
        auto* e = x->createNewChildElement("Klang"); e->setAttribute("tonabnehmer", s.mask); e->setAttribute("art", s.variant); e->setAttribute("messen", s.want); if (! s.measured() && ! s.t[Silence].ok) continue;
        e->setAttribute("stand", s.made); e->setAttribute("saiten", joined(s.strings, 2)); e->setAttribute("rauschen", s.noise); e->setAttribute("brummen", s.hum); e->setAttribute("uebersteuert", s.clipped);
        for (int k = 0; k < NumKinds; ++k) if (s.t[k].ok) { auto* m = e->createNewChildElement("Messung"); m->setAttribute("was", k); m->setAttribute("pegel", s.t[k].level); m->setAttribute("spitze", s.t[k].peak); m->setAttribute("terzen", joined(s.t[k].sp, 2)); }
    }
    return x;
}
bool Guitar::fromXml(const XmlElement& x, Guitar& g)
{
    if (! x.hasTagName("Gitarre") || x.getStringAttribute("id").isEmpty()) return false; g = {}; g.id = x.getStringAttribute("id"); g.name = x.getStringAttribute("name"); g.note = x.getStringAttribute("notiz"); g.group = x.getStringAttribute("instrument"); g.label = x.getStringAttribute("variante"); const auto dB = [](double v, double d = -200) { return float(std::isfinite(v) ? jlimit(-250.0, 60.0, v) : d); };
    if (auto t = parted<int>(x.getStringAttribute("stimmung")); t.size() >= 6 && t.size() <= (size_t) MaxStrings) { for (auto& n : t) n = jlimit(20, 80, n); g.tuning = t; } g.frets = jlimit(12, 36, x.getIntAttribute("buende", 22)); if (const auto q = parted<int>(x.getStringAttribute("tonabnehmer")); q.size() == 3) for (int i = 0; i < 3; ++i) g.pickup[i] = jlimit(0, NumPickups - 1, q[(size_t) i]);
    g.positions.clear(); for (int m : parted<int>(x.getStringAttribute("schalter"))) if (g.positions.size() < (size_t) MaxPositions) g.positions.push_back(m & 7);
    g.split = x.getBoolAttribute("split"); g.parallel = x.getBoolAttribute("parallel"); g.phase = x.getBoolAttribute("phase"); g.boost = x.getBoolAttribute("boost"); g.piezo = x.getBoolAttribute("piezo"); g.volumes = jlimit(0, 4, x.getIntAttribute("volume", 1)); g.tones = jlimit(0, 4, x.getIntAttribute("tone", 1)); g.eq = float(jlimit(0.0, 1.0, x.getDoubleAttribute("klanganteil", 1))); g.even = x.getBoolAttribute("gleichlaut");
    for (auto* e : x.getChildWithTagNameIterator("Klang"))
    {
        Sound s; s.mask = e->getIntAttribute("tonabnehmer") & 7; s.variant = jlimit(0, NumVariants - 1, e->getIntAttribute("art")); s.want = e->getBoolAttribute("messen", true); s.made = e->getStringAttribute("stand"); s.strings = parted<float>(e->getStringAttribute("saiten")); if (s.strings.size() > (size_t) MaxStrings) s.strings.resize((size_t) MaxStrings); s.noise = dB(e->getDoubleAttribute("rauschen", -100)); s.hum = float(e->getDoubleAttribute("brummen")); s.clipped = e->getBoolAttribute("uebersteuert");
        for (auto* m : e->getChildWithTagNameIterator("Messung")) { const int k = m->getIntAttribute("was", -1); const auto b = parted<float>(m->getStringAttribute("terzen")); if (! isPositiveAndBelow(k, (int) NumKinds) || b.size() != (size_t) Bands) continue; auto& t = s.t[k]; t.ok = true; t.level = dB(m->getDoubleAttribute("pegel")); t.peak = dB(m->getDoubleAttribute("spitze")); for (int i = 0; i < Bands; ++i) t.sp[(size_t) i] = dB(b[(size_t) i]); }
        g.sounds.push_back(std::move(s));
    }
    g.sync(); return true;
}

// ---- Auswertung
static float dbOf(double p) { return float(10 * std::log10(p + 1e-20)); }
static constexpr float Unknown = -200;      // Band liegt im Grundrauschen
Take analyse(const std::vector<float>& x, double sr, const Take* quiet)
{
    Take t; const int f50 = jmax(1, int(sr * 0.05)), n = (int) x.size(); if (n < f50 * 4) return t; std::vector<double> e; double pk = 0;
    for (int i = 0; i + f50 <= n; i += f50) { double s = 0; for (int k = i; k < i + f50; ++k) { s += double(x[(size_t) k]) * x[(size_t) k]; pk = jmax(pk, (double) std::abs(x[(size_t) k])); } e.push_back(s / f50); }
    auto o = e; std::sort(o.begin(), o.end()); const double ref = o[size_t(double(o.size() - 1) * (quiet ? 0.9 : 0.5))]; t.level = dbOf(ref); t.peak = dbOf(pk * pk);
    const int order = jlimit(9, 15, roundToInt(std::log2(sr / 11.7))), N = 1 << order; if (n < N) return t; juce::dsp::FFT fft(order); std::vector<float> w((size_t) N), z((size_t) N * 2); double ws = 0; for (int i = 0; i < N; ++i) { w[(size_t) i] = 0.5f - 0.5f * std::cos(MathConstants<float>::twoPi * float(i) / float(N)); ws += double(w[(size_t) i]) * w[(size_t) i]; }
    std::vector<double> P((size_t) N / 2 + 1); int cnt = 0;
    for (int i = 0; i + N <= n; i += N / 2)
    {
        double s = 0; for (int k = 0; k < N; ++k) { const float v = x[size_t(i + k)]; s += double(v) * v; z[(size_t) k] = v * w[(size_t) k]; } if (quiet && s / N < ref * 0.003) continue;      // Pausen zaehlen nicht mit
        std::fill(z.begin() + N, z.end(), 0.0f); fft.performFrequencyOnlyForwardTransform(z.data(), true); for (int k = 0; k <= N / 2; ++k) P[(size_t) k] += double(z[(size_t) k]) * z[(size_t) k]; ++cnt;
    }
    if (cnt == 0) return t; const double unit = 2.0 / (double(N) * ws * cnt), bin = sr / N, half = std::pow(2.0, 1.0 / 6);
    for (int b = 0; b < Bands; ++b)
    {
        const double f = bandHz(b); const int lo = jmax(1, int(std::ceil(f / half / bin))), hi = jmin(N / 2, jmax(lo, int(std::ceil(f * half / bin)) - 1)); double s = 0; for (int k = lo; k <= hi; ++k) s += P[(size_t) k]; s *= unit;
        if (quiet) { const double q = quiet->ok ? std::pow(10.0, quiet->sp[(size_t) b] * 0.1) : 0; t.sp[(size_t) b] = s > q * 2 + 1e-14 ? dbOf(s - q) : Unknown; } else t.sp[(size_t) b] = dbOf(s);
    }
    t.ok = true; return t;
}
float humOf(const std::vector<float>& x, double sr)
{
    const size_t n = x.size(); if (n < size_t(sr)) return 0; double all = 0; for (float v : x) all += double(v) * v; all /= double(n); if (all < 1e-10) return 0;
    const auto comb = [&](double f0) { double s = 0; for (int h = 1; h <= 9; ++h) { double a = 0, b = 0; const double w = MathConstants<double>::twoPi * f0 * h / sr; for (size_t i = 0; i < n; ++i) { const double u = 0.5 - 0.5 * std::cos(MathConstants<double>::twoPi * double(i) / double(n)); a += x[i] * u * std::cos(w * double(i)); b += x[i] * u * std::sin(w * double(i)); } s += 8 * (a * a + b * b) / (double(n) * double(n)); } return s; };
    const double a = comb(50), b = comb(60); return jmax(a, b) < all * 0.3 ? 0.0f : a > b ? 50.0f : 60.0f;
}

struct FilterSpec { gk::Biquad::Type type; double f, q; };
static const FilterSpec specs[Filters] { { gk::Biquad::LowShelf, 130, 0.7 }, { gk::Biquad::Peak, 350, 0.8 }, { gk::Biquad::Peak, 900, 0.8 }, { gk::Biquad::Peak, 2300, 0.8 }, { gk::Biquad::HighShelf, 4200, 0.7 } };
void design(gk::Biquad& q, int i, double sr, float dB) { q.set(specs[i].type, sr, specs[i].f, specs[i].q, dB); }
static double filterDb(int i, double hz, double g)
{
    if (g == 0) return 0; const double sr = 192000; gk::Biquad q; design(q, i, sr, float(g)); const std::complex<double> z = std::polar(1.0, -MathConstants<double>::twoPi * hz / sr); return 20 * std::log10(std::abs((q.b0 + z * (q.b1 + z * q.b2)) / (1.0 + z * (q.a1 + z * q.a2))));
}
double response(const Fix& f, double hz) { double s = 0; for (int i = 0; i < Filters; ++i) s += filterDb(i, hz, f.eq[(size_t) i]); return s; }

static const Sound* partner(const Guitar& ref, const Sound& s, bool& exact)
{
    const Sound* best = nullptr; int top = -1; const auto bits = [](int m) { return (m & 1) + (m >> 1 & 1) + (m >> 2 & 1); };
    for (auto& r : ref.sounds) if (ref.usable(r)) { const int k = (r.mask == s.mask ? 100 : 0) + bits(r.mask & s.mask) * 10 - bits(r.mask ^ s.mask) * 3 + (r.variant == s.variant ? 8 : r.variant == Normal ? 4 : 0) + 30; if (k > top) { top = k; best = &r; } } exact = best != nullptr && best->mask == s.mask && best->variant == s.variant; return best;
}
static bool levelGap(const Sound& now, const Sound& ref, double& gap) { double s = 0; int n = 0; for (int k = Hard; k < NumKinds; ++k) if (now.t[k].ok && ref.t[k].ok) { s += ref.t[k].level - now.t[k].level; ++n; } if (n) gap = s / n; return n > 0; }
Fix correct(const Guitar& now, const Guitar& ref, int only)
{
    Fix f; struct Pair { const Sound* a; const Sound* b; bool exact; }; std::vector<Pair> ps; const bool single = isPositiveAndBelow(only, (int) now.sounds.size());
    for (int i = 0; i < (int) now.sounds.size(); ++i) { const auto& s = now.sounds[(size_t) i]; if ((single && i != only) || ! now.usable(s)) continue; bool ex; if (auto* r = partner(ref, s, ex)) ps.push_back({ &s, r, ex }); }
    if (! single) { bool any = false; for (auto& q : ps) any = any || q.exact; if (any) std::erase_if(ps, [](auto& q) { return ! q.exact; }); } if (ps.empty()) return f; f.pairs = (int) ps.size();
    // Klang: kleinste Quadrate ueber die Terzen, der Gesamtpegel bleibt dabei frei. Eine kleine Strafe haelt die Filter ruhig, wo Messwerte fehlen.
    const bool same = now.id == ref.id, tuned = now.tuning == ref.tuning; double level = 0; int nl = 0; std::array<double, Bands> D {}, W {};
    for (auto& q : ps) { double g; if (levelGap(*q.a, *q.b, g)) { level += g; ++nl; } for (int k = Hard; k < NumKinds; ++k) if (q.a->t[k].ok && q.b->t[k].ok) for (int b = 0; b < Bands; ++b) { const float x = q.a->t[k].sp[(size_t) b], y = q.b->t[k].sp[(size_t) b]; if (x > -150 && y > -150) { D[(size_t) b] += y - x; W[(size_t) b] += 1; } } }
    if (nl == 0) { f.pairs = 0; return f; } level /= nl; double most = 0; for (double w : W) most = jmax(most, w);
    if (! same && most > 0 && now.eq > 0)
    {
        constexpr int M = Filters + 1; double A[M][M + 1] {};
        for (int b = 0; b < Bands; ++b)
        {
            if (W[(size_t) b] <= 0) continue; const double hz = bandHz(b), d = D[(size_t) b] / W[(size_t) b], w = W[(size_t) b] / most * (hz < 75 ? 0.3 : hz < 200 && ! tuned ? 0.4 : 1.0); double r[M]; for (int i = 0; i < Filters; ++i) r[i] = filterDb(i, hz, 4) / 4; r[Filters] = 1;
            for (int i = 0; i < M; ++i) { for (int j = 0; j < M; ++j) A[i][j] += w * r[i] * r[j]; A[i][M] += w * r[i] * d; }
        }
        for (int i = 0; i < Filters; ++i) A[i][i] += 0.35; A[Filters][Filters] += 1e-6;
        for (int i = 0; i < M; ++i) { int p = i; for (int r = i + 1; r < M; ++r) if (std::abs(A[r][i]) > std::abs(A[p][i])) p = r; for (int c = 0; c <= M; ++c) std::swap(A[i][c], A[p][c]); for (int r = 0; r < M; ++r) if (r != i) { const double k = A[r][i] / A[i][i]; for (int c = i; c <= M; ++c) A[r][c] -= k * A[i][c]; } }
        for (int i = 0; i < Filters; ++i) { const double g = A[i][M] / A[i][i]; f.limited = f.limited || std::abs(g) > 6; f.eq[(size_t) i] = float(jlimit(-6.0, 6.0, g) * now.eq); if (std::abs(f.eq[(size_t) i]) < 0.15f) f.eq[(size_t) i] = 0; }
    }
    if (single && now.even)      // alle Stellungen so laut wie die lauteste normale der Bezugsgitarre
    {
        const Sound* top = nullptr; double g = 0, best = -1e9; for (auto& s : ref.sounds) if (ref.usable(s) && s.variant == Normal) { double q; if (levelGap(*ps[0].a, s, q) && q > best) { best = q; top = &s; g = q; } } if (top != nullptr) level = g;
    }
    // Der Klangausgleich aendert selbst den Pegel: das wird abgezogen.
    double shift = 0; int ns = 0; for (auto& q : ps) for (int k = Hard; k < NumKinds; ++k) if (q.a->t[k].ok && q.b->t[k].ok) { double a = 0, b = 0; for (int i = 0; i < Bands; ++i) if (q.a->t[k].sp[(size_t) i] > -150) { const double p = std::pow(10.0, q.a->t[k].sp[(size_t) i] * 0.1); a += p; b += p * std::pow(10.0, response(f, bandHz(i)) * 0.1); } if (a > 0) { shift += 10 * std::log10(b / a); ++ns; } }
    const double g = level - (ns ? shift / ns : 0); f.limited = f.limited || std::abs(g) > 15; f.gain = float(jlimit(-15.0, 15.0, g)); if (std::abs(f.gain) < 0.1f) f.gain = 0; return f;
}

void Equaliser::process(float* x, int n)
{
    bool idle = true; for (int i = 0; i <= Filters; ++i) idle = idle && now[i] == 0 && want[i].load(std::memory_order_relaxed) == 0; if (idle) return;
    for (int at = 0; at < n; at += 32)
    {
        const int m = jmin(32, n - at); const float c = 1 - std::exp(-float(m) / float(sr * 0.02)), l0 = lin;
        for (int i = 0; i <= Filters; ++i) { const float w = want[i].load(std::memory_order_relaxed); if (now[i] == w) continue; now[i] += (w - now[i]) * c; if (std::abs(now[i] - w) < 0.005f) now[i] = w; if (i < Filters) { design(q[i], i, sr, now[i]); if (now[i] == 0) q[i].reset(); } else lin = gk::db(now[i]); }
        for (int i = 0; i < Filters; ++i) if (now[i] != 0) q[i].run(x + at, m); const float d = (lin - l0) / float(m); for (int k = 0; k < m; ++k) x[at + k] *= l0 + d * float(k + 1);
    }
}

// ---- Was gespielt wird
std::vector<Column> columns(const Guitar& g, int kind, bool full)
{
    const auto& t = g.tuning; const int n = (int) t.size(); std::vector<Column> c; const auto none = [&] { Column k; k.fret.assign((size_t) n, -1); return k; };
    const auto one = [&](int s, int f) { auto k = none(); k.fret[(size_t) s] = f; k.note = t[(size_t) s] + f; c.push_back(k); };
    if (kind == Open) { for (int s = 0; s < n; ++s) one(s, 0); if (full) for (int s = n - 2; s >= 0; --s) one(s, 0); }
    else if (kind == High) for (int s = 0; s < n; ++s) one(s, 12);
    else if (kind == Chug) for (int i = 0; i < 8; ++i) { auto k = none(); k.fret[0] = 0; k.mute = true; c.push_back(k); }
    else if (kind == Power) for (int root : { 0, 3, 5, 0 }) { auto k = none(); k.fret[0] = root; if (const int f = t[0] + root + 7 - t[1]; f >= 0) k.fret[1] = f; if (const int f = t[0] + root + 12 - t[2]; f >= 0) k.fret[2] = f; c.push_back(k); }
    else if (kind == Hard || kind == Soft)
    {
        auto k = none(); const int o = n - 6; const auto gap = [&](int i) { return t[size_t(o + i + 1)] - t[size_t(o + i)]; }; const bool top = gap(1) == 5 && gap(2) == 5 && gap(3) == 4 && gap(4) == 5; static const int e[] { 0, 2, 2, 1, 0, 0 }, d[] { 0, 0, 0, 2, 3, 2 };
        for (int i = 0; i < 6; ++i) k.fret[size_t(o + i)] = top && gap(0) == 5 ? e[i] : top && gap(0) == 7 ? d[i] : 0; for (int i = 0; i < 4; ++i) c.push_back(k);
    }
    return c;
}
std::vector<Step> plan(const Guitar& g, const std::vector<int>& which)
{
    std::vector<Step> r; bool first = true; for (int s : which) { if (! isPositiveAndBelow(s, (int) g.sounds.size())) continue; r.push_back({ s, Silence, true, {} }); r.push_back({ s, Silence, false, {} }); if (first) for (int k : { (int) Hard, (int) Open, (int) High, (int) Chug, (int) Power, (int) Soft }) r.push_back({ s, k, false, columns(g, k, true) }); else for (int k : { (int) Open, (int) Power }) r.push_back({ s, k, false, columns(g, k, false) }); first = false; } return r;
}

// ---- Gefuehrte Messung
Session::Session(Guitar g, const std::vector<int>& w, double s) : guitar(std::move(g)), steps(plan(guitar, w)), sr(s) { tuner.sr = s; if (steps.empty()) finished = true; else enter(0); }
void Session::enter(int i)
{
    if (i > 0 && (i >= (int) steps.size() || steps[(size_t) i].sound != steps[(size_t) at].sound)) { auto& s = guitar.sounds[(size_t) steps[(size_t) at].sound]; if (s.measured()) { s.made = guitar.build(s); ++saved; } }
    if (i >= (int) steps.size()) { finished = true; return; } if (i != at) retries = 0; at = jmax(0, i); col = 0; audio.clear(); best.assign(step().cols.size(), -200.0f); match = miss = off = 0; offNote = -1; tail = -1; silence = 0; low = 1; since = 1000; heard = -1;
    if (step().change) { floorDb = -75; } else if (step().kind == Silence) guitar.sounds[(size_t) step().sound].clear();
}
void Session::next() { if (finished) return; say({}, false); enter(at + 1); }
void Session::back() { if (finished || at == 0) return; say({}, false); enter(at - 1); }
void Session::repeat() { if (finished) return; say({}, false); enter(at); }
float Session::progress() const { return finished || steps.empty() ? 1.0f : (float(at) + (step().cols.empty() ? silence : float(col) / float(step().cols.size()))) / float(steps.size()); }
int Session::minutesLeft() const { double s = 0; for (size_t i = (size_t) at; i < steps.size(); ++i) s += steps[i].change ? 6 : steps[i].kind == Silence ? 4 : 3 + double(steps[i].cols.size()) * (steps[i].kind == Chug ? 0.5 : 1.4); return finished ? 0 : jmax(1, int(std::ceil(s / 60))); }
void Session::feed(const float* x, int n)
{
    const int f10 = jmax(1, int(sr * 0.01)), f50 = f10 * 5;
    for (int at0 = 0; at0 < n && ! finished;)
    {
        const int m = jmin(n - at0, f10 - n10); tuner.push(x + at0, m); if (! step().change && audio.size() < size_t(sr * 90)) audio.insert(audio.end(), x + at0, x + at0 + m); for (int i = at0; i < at0 + m; ++i) { const double v = std::isfinite(x[i]) ? x[i] : 0; e10 += v * v; const double d = v - lastX; lastX = float(v); d10 += d * d; pk = jmax(pk, (float) std::abs(v)); } at0 += m; n10 += m; if (n10 < f10) return;
        e50 += e10; e10 /= n10; d10 /= n10; n10 = 0; n50 += f10; tick10(); e10 = d10 = 0; if (n50 >= f50 && ! finished) { fr.push_back(float(e50 / n50)); if (fr.size() > 40) fr.erase(fr.begin()); level = jmax(dbOf(double(pk) * pk), level - 1.5f); pk = 0; e50 = 0; n50 = 0; tick50(); }
    }
}
void Session::tick10()
{
    env.push_back(float(std::sqrt(e10))); bite.push_back(float(std::sqrt(d10))); if (env.size() > 24) { env.erase(env.begin()); bite.erase(bite.begin()); } ++since; if (tail > 0 && --tail == 0) { finish(); return; } const int k = step().kind; if (step().change || k == Silence || k == Open || k == High || tail > 0 || env.size() < 12) return;
    // Anschlag: deutlicher Sprung gegenueber den letzten Millisekunden. Der Akkord davor darf noch klingen, dann verraet ihn das Plektrum in den Hoehen.
    double before = 0, edge = 0; for (size_t i = env.size() - 11; i < env.size() - 3; ++i) { before += env[i] / 8; edge += bite[i] / 8; } const float now = env.back(), thr = gk::db(jmax(floorDb + 14, -52.0f));
    if (now > thr && (now > before * 1.6 || (now > before * 0.9 && bite.back() > edge * 2.2)) && since >= (k == Chug ? 9 : 25)) { since = 0; if (col == 0 && audio.size() > size_t(sr)) audio.erase(audio.begin(), audio.end() - long(sr * 0.2)); ++col; if (hint.isNotEmpty()) say({}, false); if (col >= (int) step().cols.size()) tail = k == Chug ? 40 : 110; }
}
void Session::tick50()
{
    const float rms = std::sqrt(fr.back());
    if (step().change)
    {
        const auto r = tuner.analyse(); const float n = float(r.note) + r.cents / 100; if (r.note >= 0 && gk::db(-48) < rms && (match == 0 || std::abs(n - heard) < 0.6f)) { heard = n; if (++match >= 7) { say({}, false); enter(at + 1); } } else match = 0; return;
    }
    if (step().kind == Silence)
    {
        const auto r = tuner.analyse(); const bool tone = r.note >= 40 && rms > gk::db(-60) && std::abs(r.hz - 100) > 2 && std::abs(r.hz - 120) > 2 && std::abs(r.hz - 150) > 2; if (rms < low) low = rms; const auto s05 = size_t(sr * 0.5);
        if (tone || (rms > low * 4 && rms > gk::db(-72))) { audio.clear(); low = rms; if (++miss > 30) say(T("Noch nicht ruhig: Leg die Hand flach auf alle Saiten."), false); }
        else if (audio.size() >= s05 * 4) { const auto part = [&](size_t a) { double s = 0; for (size_t i = a; i < a + s05; ++i) s += double(audio[i]) * audio[i]; return s; }; if (part(0) > 2 * part(audio.size() - s05) + 1e-9) audio.erase(audio.begin(), audio.begin() + long(s05)); else { finish(); return; } }
        silence = jlimit(0.0f, 1.0f, float(double(audio.size()) / (sr * 2))); return;
    }
    if (step().kind == Open || step().kind == High) notes();
}
void Session::notes()
{
    if (tail > 0) { if (col > 0) best.back() = jmax(best.back(), dbOf(fr.back())); return; } const auto r = tuner.analyse(); const float rms = std::sqrt(fr.back()); const bool loud = rms > gk::db(jmax(floorDb + 10, -60.0f)); const auto& cs = step().cols; const int want = cs[(size_t) col].note;
    if (r.note < 0 || ! loud) { if (++miss > 2) { match = off = 0; } if (miss > 6) heard = -1; return; } miss = 0; heard = float(r.note) + r.cents / 100;
    const auto away = [&](int note) { float d = std::fmod(heard - float(note), 12.0f); if (d > 6) d -= 12; if (d < -6) d += 12; return std::abs(d); };      // Oktavfehler der Erkennung sind egal
    if (away(want) < 0.7f)
    {
        off = 0; if (match++ == 0) { best[(size_t) col] = -200; for (size_t i = fr.size() - jmin((size_t) 3, fr.size()); i < fr.size(); ++i) best[(size_t) col] = jmax(best[(size_t) col], dbOf(fr[i])); if (col == 0 && audio.size() > size_t(sr)) audio.erase(audio.begin(), audio.end() - long(sr * 0.4)); } best[(size_t) col] = jmax(best[(size_t) col], dbOf(fr.back()));
        if (match >= 7) { match = 0; heard = -1; ++col; if (hint.isNotEmpty()) say({}, false); if (col >= (int) cs.size()) tail = 70; } return;
    }
    match = 0; if (col > 0 && away(cs[size_t(col - 1)].note) < 0.7f) { heard = -1; best[size_t(col - 1)] = jmax(best[size_t(col - 1)], dbOf(fr.back())); off = 0; return; }      // die vorige Saite klingt noch
    if (offNote != r.note) { offNote = r.note; off = 0; } if (++off >= 9) say(T("Gehört:") + " " + noteName(r.note) + ". " + T("Erwartet:") + " " + noteName(want) + ". " + T("Richtige Saite? Sonst Stimmung prüfen."), true);
}
void Session::finish()
{
    auto& s = guitar.sounds[(size_t) step().sound]; const int k = step().kind; const auto t = analyse(audio, sr, k == Silence ? nullptr : &s.t[Silence]); if (! t.ok) { enter(at); return; }
    if (k == Silence) { s.t[k] = t; s.noise = floorDb = t.level; s.hum = humOf(audio, sr); say({}, false); enter(at + 1); return; }
    if (t.peak > -0.3f && retries < 3) { ++retries; say(T("Übersteuert. Dreh den Regler am Interface etwas zurück und spiel das noch einmal."), true); s.clipped = true; enter(at); return; }
    if (k == Hard && t.peak < -34 && retries < 1) { ++retries; say(T("Sehr leise. Dreh den Regler am Interface etwas auf und spiel das noch einmal."), true); enter(at); return; }
    if (k == Soft && s.t[Hard].ok && t.level > s.t[Hard].level - 3 && retries < 1) { ++retries; say(T("Das war fast so laut wie vorhin. Bitte deutlich leiser."), true); enter(at); return; }
    s.clipped = t.peak > -0.3f; s.t[k] = t;
    if (k == Open) { const size_t n = guitar.tuning.size(); s.strings.assign(n, 0); std::vector<int> c(n); for (size_t i = 0; i < step().cols.size(); ++i) for (size_t q = 0; q < n; ++q) if (step().cols[i].fret[q] >= 0) { s.strings[q] += best[i]; ++c[q]; } for (size_t q = 0; q < n; ++q) s.strings[q] /= float(jmax(1, c[q])); }
    say({}, false); enter(at + 1);
}

// ---- Verwaltung
File Rack::folder() { return library::root().getChildFile("Gitarren"); }
void Rack::load()
{
    all.clear(); for (auto& f : folder().findChildFiles(File::findFiles, false, "*.xml")) if (auto x = parseXML(f)) { Guitar g; if (Guitar::fromXml(*x, g) && f.getFileNameWithoutExtension() == g.id) all.push_back(std::move(g)); }
    std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.name.compareNatural(b.name) < 0; }); ++changes;
}
bool Rack::write(Guitar& g) { folder().createDirectory(); return g.toXml()->writeTo(folder().getChildFile(g.id + ".xml")); }
bool Rack::save(Guitar& g) { const bool ok = write(g); ++changes; apply(); return ok; }
// ---- Varianten: mehrere Profile desselben Instruments
std::vector<Guitar*> Rack::family(const String& id) { std::vector<Guitar*> r; if (auto* g = find(id)) for (auto& x : all) if (x.family() == g->family()) r.push_back(&x); return r; }
std::vector<Guitar*> Rack::ordered() { std::vector<Guitar*> r; for (auto& g : all) if (std::find(r.begin(), r.end(), &g) == r.end()) for (auto* x : family(g.id)) r.push_back(x); return r; }
String Rack::fullName(const Guitar& g) { return family(g.id).size() < 2 ? g.name : g.label.startsWithIgnoreCase(g.name) ? g.label : g.name + ", " + g.variantText(); }
void Rack::share(const Guitar& g) { for (auto* x : family(g.id)) if (x->id != g.id) { x->takeBuild(g); write(*x); } ++changes; apply(); }
String Rack::addVariant(const String& from, const std::vector<int>& t, const String& text)
{
    auto* g = find(from); if (g == nullptr) return {}; Guitar v = *g; v.id = Uuid().toString(); v.group = g->family(); v.label = text; v.note = {}; v.parked.clear(); if (! t.empty()) v.tuning = t; for (auto& s : v.sounds) s.clear(); const auto base = v.variantText(); String name = base; const auto taken = [&] { for (auto* x : family(from)) if (x->variantText() == name) return true; return false; }; for (int n = 2; taken(); ++n) name = base + " " + String(n); if (name != base) v.label = name; const auto id = v.id; all.push_back(std::move(v)); save(all.back()); return id;
}
bool Rack::join(const String& id, const String& to)
{
    auto* g = find(id); auto* t = find(to); if (g == nullptr || t == nullptr || g->family() == t->family() || family(id).size() > 1 || ! g->sameBuild(*t)) return false; if (g->label.isEmpty()) g->label = g->name; g->group = t->family(); g->takeBuild(*t); return save(*g);
}
void Rack::detach(const String& id)
{
    auto* g = find(id); auto f = family(id); if (g == nullptr || f.size() < 2) return; const auto name = fullName(*g); std::erase(f, g); if (g->group.isEmpty()) { const auto key = f[0]->id; for (auto* x : f) { x->group = x->id == key ? String() : key; write(*x); } } g->group = {}; g->label = {}; g->name = name; save(*g);
}
void Rack::rename(const String& id, const String& n) { for (auto* x : family(id)) { x->name = n; write(*x); } ++changes; apply(); }
bool Rack::remove(const String& id) { const auto f = folder().getChildFile(id + ".xml"); if (f.existsAsFile() && ! f.moveToTrash()) return false; if (session && session->guitar.id == id) stop(); std::erase_if(all, [&](auto& g) { return g.id == id; }); if (activeId == id) use({}); ++changes; apply(); return true; }
Guitar* Rack::find(const String& id) { for (auto& g : all) if (g.id == id && id.isNotEmpty()) return &g; return nullptr; }
Guitar* Rack::reference() { if (auto* g = find(settings::get("gitarre_bezug")); g != nullptr && g->measured()) return g; return nullptr; }
void Rack::setReference(const String& id) { settings::set("gitarre_bezug", id); ++changes; apply(); }
void Rack::use(const String& id, bool remember) { activeId = id; mask = 0; variant = -1; if (auto* g = find(id)) last[g->family()] = id; if (remember) settings::set("gitarre", id); ++changes; apply(); }
void Rack::useSound(int m, int v) { mask = m; variant = v; ++changes; apply(); }
int Rack::soundIndex() { if (auto* g = active(); g != nullptr && variant >= 0) for (size_t i = 0; i < g->sounds.size(); ++i) if (g->sounds[i].mask == mask && g->sounds[i].variant == variant) return (int) i; return -1; }
void Rack::step(int d)      // von Instrument zu Instrument, dort die zuletzt gespielte Variante
{
    std::vector<String> f; for (auto& g : all) if (std::find(f.begin(), f.end(), g.family()) == f.end()) f.push_back(g.family()); if (f.empty()) return; auto* a = active(); int i = -1; for (size_t k = 0; a != nullptr && k < f.size(); ++k) if (f[k] == a->family()) i = (int) k; const int n = (int) f.size(); const auto want = f[size_t(i < 0 ? 0 : (i + d + n) % n)]; Guitar* t = nullptr; for (auto& g : all) if (g.family() == want && (t == nullptr || last[want] == g.id)) t = &g; use(String(t->id));
}
void Rack::stepVariant(int d) { const auto f = family(activeId); const int n = (int) f.size(); if (n > 1) for (int i = 0; i < n; ++i) if (f[(size_t) i]->id == activeId) { use(String(f[size_t((i + d + n) % n)]->id)); return; } }
void Rack::stepSound(int d) { auto* g = active(); if (g == nullptr) return; const int n = (int) g->sounds.size(), i = soundIndex(); for (int k = 1; k <= n; ++k) { const auto& s = g->sounds[size_t(((i < 0 && d < 0 ? 0 : i) + d * k + n * 2) % n)]; if (g->usable(s)) { useSound(s.mask, s.variant); return; } } }
void Rack::apply() { auto* g = active(); auto* r = reference(); fix = g != nullptr && r != nullptr ? correct(*g, *r, soundIndex()) : Fix(); p.engine.guitar.set(fix); }
void Rack::capture(const float* x, int n) noexcept { if (! listen.load(std::memory_order_acquire)) return; int a, na, b, nb; fifo.prepareToWrite(n, a, na, b, nb); if (na > 0) FloatVectorOperations::copy(ring.data() + a, x, na); if (nb > 0) FloatVectorOperations::copy(ring.data() + b, x + na, nb); fifo.finishedWrite(na + nb); }
bool Rack::start(const String& id)
{
    auto* g = find(id); if (g == nullptr) return false; std::vector<int> w; for (size_t i = 0; i < g->sounds.size(); ++i) if (g->sounds[i].want) w.push_back((int) i); if (w.empty()) return false;
    stop(); if (ring.empty()) ring.assign((size_t) fifo.getTotalSize(), 0); session = std::make_unique<Session>(*g, w, rate); seen = 0; listen.store(true, std::memory_order_release); ++changes; return true;
}
void Rack::stop() { listen = false; session.reset(); int a, na, b, nb; fifo.prepareToRead(fifo.getNumReady(), a, na, b, nb); fifo.finishedRead(na + nb); ++changes; }
void Rack::hold(bool h) { if (! session) return; if (! h && ! listen) { fifo.reset(); if (! session->finished) session->repeat(); } listen = ! h && ! session->finished; }
void Rack::poll()
{
    if (session && std::abs(session->rate() - rate) > 1) { stop(); return; }
    if (! session) return; int a, na, b, nb; fifo.prepareToRead(fifo.getNumReady(), a, na, b, nb); if (na > 0) session->feed(ring.data() + a, na); if (nb > 0) session->feed(ring.data() + b, nb); fifo.finishedRead(na + nb);
    if (session->saved != seen) { seen = session->saved; if (auto* g = find(session->guitar.id)) { for (auto& s : session->guitar.sounds) for (auto& t : g->sounds) if (t.mask == s.mask && t.variant == s.variant && session->guitar.usable(s)) t = s; if (reference() == nullptr) settings::set("gitarre_bezug", g->id); if (activeId != g->id) use(g->id); save(*g); } }   // die erste gemessene Gitarre ist der Bezug
    if (session->finished) listen = false;
}
float Rack::gateThreshold(Guitar& g) { const float n = g.noiseFloor(); return n < -150 ? 0.0f : jlimit(-85.0f, -30.0f, n + 14 + p.globalNow(GInGain) + (g.id == activeId ? fix.gain : 0.0f)); }
}
