// Suche nach dem Wunschklang aus lauter Vergleichen "welcher ist besser". Reine Rechnung ohne Audio und ohne KI.
// Annahme: irgendwo liegt ein Wunschpunkt, und der naehere von zwei Klaengen gefaellt meistens besser. Jede Antwort macht einen Teil des Raums
// unwahrscheinlich; "cloud" sind Stichproben von dem, was uebrig ist. Das naechste Paar teilt den Rest dort, wo noch am meisten offen ist.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <vector>

namespace suche
{
constexpr int Most = 6; using Point = std::array<float, Most>;
enum Answer { First, Second, Same };
constexpr float Sharp = 2.5f, Slip = 0.05f;      // wie deutlich man eine Einheit Unterschied hoert, wie oft man daneben greift
inline float gap(const Point& a, const Point& b) { float s = 0; for (int i = 0; i < Most; ++i) s += (a[(size_t) i] - b[(size_t) i]) * (a[(size_t) i] - b[(size_t) i]); return s; }
inline float lead(const Point& a, const Point& b, const Point& want) { return 0.5f * Sharp * (gap(b, want) - gap(a, want)); }      // ueber 0: a gefaellt besser

struct Guess
{
    struct Vote { Point a {}, b {}; int answer = Same; };
    int dims = 0; Point lo {}, hi {}, mean {}, axis {}; float open = 1; std::vector<Vote> votes; std::vector<Point> cloud;      // axis: Richtung, in der am meisten offen ist. open: wie weit

    void begin(int n, const Point& l, const Point& h) { dims = n; lo = l; hi = h; votes.clear(); think(); }
    void add(const Point& a, const Point& b, int answer) { votes.push_back({ a, b, answer }); think(); }
    float fit(const Point& t) const
    {
        float s = 0; for (int i = 0; i < dims; ++i) { if (t[(size_t) i] < lo[(size_t) i] || t[(size_t) i] > hi[(size_t) i]) return -1e9f; s -= 0.5f * t[(size_t) i] * t[(size_t) i]; }
        for (auto& v : votes) { const float d = lead(v.a, v.b, t); if (v.answer == Same) s -= 0.5f * d * d / (1 + 0.1f * d * d); else s += std::log(Slip + (1 - 2 * Slip) / (1 + std::exp(v.answer == First ? -d : d))); } return s;
    }
    void think()      // Stichproben ziehen (Metropolis), Mitte und groesste Streuung bestimmen. Gleiche Antworten ergeben immer dasselbe.
    {
        std::mt19937 r(uint32_t(77 + votes.size())); std::normal_distribution<float> n; std::uniform_real_distribution<float> u; Point at {}; for (int i = 0; i < dims; ++i) at[(size_t) i] = std::clamp(cloud.empty() ? 0.0f : mean[(size_t) i], lo[(size_t) i], hi[(size_t) i]);
        cloud.clear(); float now = fit(at), step = 0.8f; int took = 0; constexpr int Warm = 1500, Keep = 1000, Thin = 8;
        for (int k = 0; k < Warm + Keep * Thin; ++k)
        {
            auto next = at; const int one = int(r() % (unsigned) std::max(1, dims)); if (k % 2) next[(size_t) one] += n(r) * step * 1.6f; else for (int i = 0; i < dims; ++i) next[(size_t) i] += n(r) * step * 0.6f;
            if (const float f = fit(next); std::log(u(r) + 1e-12f) < f - now) { at = next; now = f; ++took; } if (k < Warm && k % 100 == 99) { step = std::clamp(step * (took > 35 ? 1.25f : took < 20 ? 0.8f : 1.0f), 0.05f, 2.0f); took = 0; } if (k >= Warm && k % Thin == 0) cloud.push_back(at);
        }
        mean = {}; for (auto& c : cloud) for (int i = 0; i < dims; ++i) mean[(size_t) i] += c[(size_t) i] / float(cloud.size());
        float m[Most][Most] {}; for (auto& c : cloud) for (int i = 0; i < dims; ++i) for (int j = 0; j < dims; ++j) m[i][j] += (c[(size_t) i] - mean[(size_t) i]) * (c[(size_t) j] - mean[(size_t) j]) / float(cloud.size());
        axis = {}; for (int i = 0; i < dims; ++i) axis[(size_t) i] = 1 + 0.1f * float(i); float len = 0; for (int k = 0; k < 60; ++k) { Point y {}; len = 0; for (int i = 0; i < dims; ++i) { for (int j = 0; j < dims; ++j) y[(size_t) i] += m[i][j] * axis[(size_t) j]; len += y[(size_t) i] * y[(size_t) i]; } len = std::sqrt(len); if (len < 1e-9f) break; for (int i = 0; i < dims; ++i) axis[(size_t) i] = y[(size_t) i] / len; } open = std::sqrt(len);
    }
    void pair(Point& a, Point& b) const      // zwei Klaenge links und rechts der Mitte; die Seite wechselt, damit A nicht immer "mehr" ist
    {
        const float h = std::clamp(1.1f * open, 0.4f, 1.2f), s = votes.size() % 2 ? -1.0f : 1.0f; a = b = {};
        for (int i = 0; i < dims; ++i) { const size_t k = (size_t) i; a[k] = std::clamp(mean[k] + s * h * axis[k], lo[k], hi[k]); b[k] = std::clamp(mean[k] - s * h * axis[k], lo[k], hi[k]); }
    }
    // Feste Auswahl (Amps, Boxen) auf einer Karte: wer den jetzigen Favoriten voraussichtlich am meisten uebertrifft. -1: keiner mehr aussichtsreich
    int rival(const std::vector<Point>& spots, int best, const std::vector<int>& tried, float least) const
    {
        int pick = -1; for (int i = 0; i < (int) spots.size(); ++i) if (i != best && std::find(tried.begin(), tried.end(), i) == tried.end()) { float s = 0; for (auto& t : cloud) s += std::max(0.0f, lead(spots[(size_t) i], spots[(size_t) best], t)) / float(cloud.size()); if (s > least) { least = s; pick = i; } } return pick;
    }
};
} // namespace suche
