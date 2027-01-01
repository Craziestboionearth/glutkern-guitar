// Passt die nichtlinearen Werte der Amp-Klaenge an Messungen mit echter Gitarre an. Der Nachfilter bleibt dabei frei: gewertet wird nur, was ein fester Filter nicht ausgleichen kann.
#pragma once
#include "../Source/Voices.h"
namespace einmess
{
using namespace gk; using Vec = std::vector<double>;
constexpr int NB = 26;
inline double fc(int b) { return 50 * std::pow(2.0, b / 3.0); }                    // 50 Hz bis 16 kHz
struct Feat { std::array<std::array<double, NB>, 4> sp; std::array<double, 4> lv; Vec env; std::array<std::array<double, 3>, 4> zack; };
inline Feat feats(const std::vector<float>& y)
{
    static const int cut[] { 0, 120000, 206400, 288000, 383872 }; static thread_local juce::dsp::FFT fft(12); static const std::vector<float> win = [] { std::vector<float> w(4096); for (int i = 0; i < 4096; ++i) w[(size_t) i] = 0.5f - 0.5f * std::cos(6.2831853f * i / 4096); return w; }();
    Feat f; std::vector<float> z(8192);
    for (int s = 0; s < 4; ++s)
    {
        Vec P(2049); std::array<double, 3> za {}; int cnt = 0; double all = 0; std::vector<Vec> frames;
        for (int i = cut[s] + 480; i + 4096 <= std::min((int) y.size(), cut[s + 1]); i += 3072) { for (int k = 0; k < 4096; ++k) z[(size_t) k] = y[size_t(i + k)] * win[(size_t) k]; std::fill(z.begin() + 4096, z.end(), 0.0f); fft.performFrequencyOnlyForwardTransform(z.data()); Vec Q(2049); double e = 0; for (int k = 0; k <= 2048; ++k) { Q[(size_t) k] = double(z[(size_t) k]) * z[(size_t) k] + 1e-10; if (k > 5) e += Q[(size_t) k]; } for (int k = 0; k <= 2048; ++k) P[(size_t) k] += Q[(size_t) k]; all += e; frames.push_back(Q); f.env.push_back(10 * std::log10(e + 1e-6)); }
        const double lim = all / double(frames.size()) * 0.05; static const double zl[] { 250, 800, 2500, 6000 };
        for (auto& Q : frames) { double e = 0; for (int k = 6; k <= 2048; ++k) e += Q[(size_t) k]; if (e < lim) continue; ++cnt; for (int b = 0; b < 3; ++b) { double a = 0, l = 0; int n = 0; for (int k = int(zl[b] / 11.72); k < int(zl[b + 1] / 11.72); ++k) { a += Q[(size_t) k]; l += std::log(Q[(size_t) k]); ++n; } za[(size_t) b] += 10 * std::log10(a / n) - 4.3429448 * l / n; } }
        for (int b = 0; b < 3; ++b) f.zack[(size_t) s][(size_t) b] = za[(size_t) b] / std::max(1, cnt);
        for (int b = 0; b < NB; ++b) { double e = 0; for (int k = std::max(1, (int) std::floor(fc(b) / 1.1225 / 11.72)); k <= std::min(2048, std::max((int) std::ceil(fc(b) / 1.1225 / 11.72), (int) std::floor(fc(b) * 1.1225 / 11.72))); ++k) e += P[(size_t) k]; f.sp[(size_t) s][(size_t) b] = 10 * std::log10(e / double(frames.size()) + 1e-7); }
        f.lv[(size_t) s] = 10 * std::log10(all / double(frames.size()) + 1e-7);
    }
    return f;
}
struct Case { std::array<float, 6> k; Feat ref; };
inline double w(int b) { const double f = fc(b); return f < 65 ? 0.2 : f < 90 ? 0.6 : f < 5500 ? 1.0 : f < 7500 ? 0.7 : f < 11000 ? 0.35 : 0.1; }
constexpr int D = 22;
inline Voice apply(const Voice& v0, const double* x)
{
    Voice v = v0; const auto mul = [](float& a, double e, float lo, float hi) { a = juce::jlimit(lo, hi, float(a * std::exp(e))); }; const auto add = [](float& a, double e, float lo, float hi) { a = juce::jlimit(lo, hi, float(a + e)); };
    mul(v.pre[0], 0.4 * x[0], 15, 900); add(v.pre[1], 3 * x[1], -8, 20); mul(v.pre[2], 0.3 * x[2], 400, 5000); add(v.pre[3], 2.5 * x[3], -10, 12); mul(v.pre[4], 0.25 * x[4], 250, 2500);
    add(v.p[0], 5 * x[5], -30, 70); add(v.p[1], 0.12 * x[6], -0.5f, 0.5f); mul(v.p[2], 0.4 * x[7], 0.05f, 14); add(v.p[3], 0.12 * x[8], -0.5f, 0.5f); mul(v.p[4], 0.4 * x[9], 0.05f, 14); add(v.p[5], 0.08 * x[10], -0.3f, 0.3f); mul(v.p[6], 0.35 * x[11], 5, 350); mul(v.p[7], 0.25 * x[12], 2500, 20000); mul(v.p[8], 0.4 * x[13], 0.02f, 14); add(v.p[9], 0.08 * x[14], 0, 0.5f); mul(v.p[10], 0.6 * x[15], 0.0005f, 1); add(v.p[11], 0.12 * x[16], 0, 0.95f); mul(v.p[12], 0.4 * x[17], 0.001f, 1);
    const double lo = std::exp(0.3 * x[18]), hi = std::exp(0.3 * x[19]); v.gain[0] = float(v.gain[0] * lo); v.gain[1] = float(v.gain[1] * lo); v.gain[3] = float(v.gain[3] * hi); v.gain[4] = float(v.gain[4] * hi); for (int i = 0; i < 5; ++i) v.bright[i] = juce::jlimit(-15.0f, 15.0f, float(v.bright[i] * std::exp(0.4 * x[20]))); mul(v.masterLaw, 0.25 * x[21], 0.05f, 3); return v;
}
struct Res { double cost = 0, spec = 0, lev = 0, dyn = 0, zk = 0, post = 0; std::array<double, NB> E {}; };
inline Res eval(const Voice& v, const std::vector<Case>& cs, const std::vector<float>& x, double reg)
{
    VoiceEngine ve; ve.prepare(48000, 128); std::vector<float> y; std::vector<Feat> F; Res r; for (auto& c : cs) { ve.reset(); y = x; for (size_t i = 0; i + 128 <= y.size(); i += 128) ve.process(y.data() + i, 128, v, c.k.data(), 0); F.push_back(feats(y)); }
    const size_t C = cs.size(); std::vector<std::array<std::array<double, NB>, 4>> d(C); std::vector<std::array<double, 4>> o(C);
    for (size_t c = 0; c < C; ++c) for (size_t s = 0; s < 4; ++s) { double a = 0, n = 0; for (int b = 0; b < NB; ++b) { d[c][s][(size_t) b] = juce::jlimit(-30.0, 30.0, F[c].sp[s][(size_t) b] - cs[c].ref.sp[s][(size_t) b]); a += w(b) * d[c][s][(size_t) b]; n += w(b); } o[c][s] = a / n; }
    double n = 0, top = 0, mean = 0; for (int b = 0; b < NB; ++b) { double e = 0; for (size_t c = 0; c < C; ++c) for (size_t s = 0; s < 4; ++s) e += d[c][s][(size_t) b] - o[c][s]; r.E[(size_t) b] = e / double(4 * C); }
    for (size_t c = 0; c < C; ++c) for (size_t s = 0; s < 4; ++s) { mean += o[c][s] / double(4 * C); for (int b = 0; b < NB; ++b) { r.spec += w(b) * std::abs(d[c][s][(size_t) b] - o[c][s] - r.E[(size_t) b]); n += w(b); } } r.spec /= n;
    for (size_t c = 0; c < C; ++c) { for (size_t s = 0; s < 4; ++s) { r.lev += std::abs(o[c][s] - mean) / double(4 * C); for (int b = 0; b < 3; ++b) r.zk += std::abs(F[c].zack[s][(size_t) b] - cs[c].ref.zack[s][(size_t) b]) / double(12 * C); } const size_t m = std::min(F[c].env.size(), cs[c].ref.env.size()); double a = 0, e = 0; for (size_t i = 0; i < m; ++i) a += F[c].env[i] - cs[c].ref.env[i]; a /= double(m); for (size_t i = 0; i < m; ++i) e += std::min(12.0, std::abs(F[c].env[i] - cs[c].ref.env[i] - a)); r.dyn += e / double(m * C); }
    for (int b = 3; b < 23; ++b) top += std::abs(r.E[(size_t) b]) / 20; r.post = mean; r.cost = r.spec + 0.35 * r.lev + 0.8 * r.dyn + 0.6 * r.zk + 0.03 * top + reg; return r;
}
inline int run(const juce::File& dir, int evals, const juce::String& only)
{
    using namespace juce; MemoryBlock in; dir.getChildFile("in.f32").loadFileAsData(in); std::vector<float> x((const float*) in.getData(), (const float*) in.getData() + in.getSize() / 4); const auto idx = JSON::parse(dir.getChildFile("teile.json")); std::map<int, std::vector<Case>> G;
    for (int i = 0; i < idx.size(); ++i)
    {
        const String nm = idx[i][0].toString(); if (only.isNotEmpty() && ! only.contains("," + nm.upToFirstOccurrenceOf("_", false, false) + ",")) continue; auto* o = new DynamicObject(); o->setProperty("name", nm); o->setProperty("bpm", 120); Array<var> sp; sp.add(idx[i][1]); o->setProperty("sigPath", sp); const auto none = [](const String&) { return String(); }; const auto p = Patch::fromBias(var(o), none, none, none); if (p.chain.slot[0].type != TTube) continue;
        MemoryBlock bm; if (! dir.getChildFile(nm + ".bias").loadFileAsData(bm)) continue; const float* y = (const float*) bm.getData(); std::vector<float> l(std::min(x.size(), bm.getSize() / 8)); double e = 0; for (size_t k = 0; k < l.size(); ++k) { l[k] = y[2 * k]; e += l[k] * l[k]; } if (e / double(l.size()) < 1e-10) continue; Case c; for (int k = 0; k < 6; ++k) c.k[(size_t) k] = info(TTube).k[(size_t) k].value(p.v[0][knobOf(0, k)]) * 0.1f; c.ref = feats(l); G[int(info(TTube).k[6].value(p.v[0][knobOf(0, 6)])) - 7].push_back(c);
    }
    std::vector<int> ids; for (auto& g : G) ids.push_back(g.first); std::sort(ids.begin(), ids.end(), [&](int a, int b) { return G[a].size() > G[b].size(); }); std::atomic<size_t> next { 0 }; std::vector<std::thread> ts; std::mutex mx; double s0 = 0, s1 = 0; const File out = dir.getChildFile("einmess.txt"); if (only.isEmpty()) out.deleteFile();
    for (int t = 0; t < 8; ++t) ts.emplace_back([&] { for (size_t q; (q = next++) < ids.size();)
    {
        const int id = ids[q]; const auto& cs = G[id]; const Voice& v0 = ampVoices[id]; double zero[D] {}; const Res a = eval(v0, cs, x, 0); Vec m(D), sg(D, 1.0), best(D); double bc = a.cost, sigma = 0.45; const int L = 10, mu = 5; static const double wt[] { 0.456, 0.271, 0.162, 0.085, 0.026 }; Vec ps(D), pc(D); std::mt19937 g((unsigned) id + 5); std::normal_distribution<double> nd;
        const double me = 3.2, cs2 = (me + 2) / (D + me + 5), ds = 1 + cs2, cc = 4.0 / (D + 4), c1 = 2.0 / ((D + 1.3) * (D + 1.3) + me) * (D + 2) / 3, cm = std::min(1 - c1, 2 * (me - 2 + 1 / me) / ((D + 2.0) * (D + 2) + me) * (D + 2) / 3), chi = std::sqrt((double) D) * (1 - 1.0 / (4 * D));
        for (int used = 0; used < evals; used += L)
        {
            std::vector<std::pair<double, Vec>> P; for (int i = 0; i < L; ++i) { Vec z(D), y(D); for (size_t k = 0; k < D; ++k) { z[k] = nd(g); y[k] = m[k] + sigma * std::sqrt(sg[k]) * z[k]; } double r2 = 0; for (double u : y) r2 += u * u; const double c = eval(apply(v0, y.data()), cs, x, 0.004 * r2).cost; if (c < bc) { bc = c; best = y; } P.push_back({ c, y }); }
            std::sort(P.begin(), P.end(), [](auto& p, auto& r) { return p.first < r.first; }); Vec nw(D); for (int i = 0; i < mu; ++i) for (size_t k = 0; k < D; ++k) nw[k] += wt[i] * P[(size_t) i].second[k]; double pn = 0; for (size_t k = 0; k < D; ++k) { const double st = (nw[k] - m[k]) / sigma; ps[k] = (1 - cs2) * ps[k] + std::sqrt(cs2 * (2 - cs2) * me) * st / std::sqrt(sg[k]); pc[k] = (1 - cc) * pc[k] + std::sqrt(cc * (2 - cc) * me) * st; pn += ps[k] * ps[k]; double r = 0; for (int i = 0; i < mu; ++i) { const double u = (P[(size_t) i].second[k] - m[k]) / sigma; r += wt[i] * u * u; } sg[k] = juce::jlimit(1e-4, 1e3, (1 - c1 - cm) * sg[k] + c1 * pc[k] * pc[k] + cm * r); } m = nw; sigma = juce::jlimit(0.01, 1.5, sigma * std::exp(cs2 / ds * (std::sqrt(pn) / chi - 1)));
        }
        const Voice v = apply(v0, best.data()); const Res b = eval(v, cs, x, 0); String o; o << id << "|"; const auto put = [&](const float* f, int n) { for (int i = 0; i < n; ++i) o << String(f[i], 7) << (i < n - 1 ? "," : "|"); }; put(v.pre, 5); put(v.p, 13); put(v.gain, 5); put(v.bright, 5); o << v.masterLaw << "|"; for (int i = 0; i < NB; ++i) o << String(b.E[(size_t) i], 3) << ","; o << "|" << b.post << "\n";
        const std::lock_guard<std::mutex> l(mx); out.appendText(o); s0 += a.cost; s1 += b.cost; const auto sh = [](const Res& r) { return String(r.spec, 2) + "/" + String(r.lev, 2) + "/" + String(r.dyn, 2) + "/" + String(r.zk, 2); }; std::cout << String(v0.name).paddedRight(' ', 18) << (int) cs.size() << "  Klang/Pegel/Dynamik/Obertoene " << sh(a) << " -> " << sh(b) << "   " << String(a.cost, 2) << " -> " << String(b.cost, 2) << std::endl;
    } }); for (auto& t : ts) t.join(); std::cout << "Mittel " << s0 / double(ids.size()) << " -> " << s1 / double(ids.size()) << "\n"; return 0;
}
} // namespace einmess
