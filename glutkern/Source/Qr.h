// QR-Code fuer kurze Adressen: Version 4 (33 x 33), Fehlerkorrektur L, bis 78 Zeichen. Mehr braucht die Handy-Kopplung nicht.
#pragma once
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

struct Qr
{
    static constexpr int N = 33, Data = 80, Check = 20, MaxText = 78;
    bool ok = false; bool at(int x, int y) const { return px[y][x]; }

    explicit Qr(const std::string& s)
    {
        if (s.empty() || s.size() > MaxText) return; ok = true;
        std::vector<uint8_t> d; int fill = 0; const auto bits = [&](int v, int n) { while (n-- > 0) { if (fill % 8 == 0) d.push_back(0); d.back() |= uint8_t((v >> n & 1) << (7 - fill % 8)); ++fill; } };
        bits(4, 4); bits((int) s.size(), 8); for (char c : s) bits(uint8_t(c), 8); bits(0, 4); for (int k = 0; (int) d.size() < Data; ++k) d.push_back(k & 1 ? 0x11 : 0xec);
        const auto e = check(d); d.insert(d.end(), e.begin(), e.end());
        frame(); place(d); int best = 0, least = 1 << 30; for (int m = 0; m < 8; ++m) { mask(m); format(m); const int q = penalty(); if (q < least) { least = q; best = m; } mask(m); } mask(best); format(best);
    }

private:
    std::array<std::array<bool, N>, N> px {}, fixed {};
    static uint8_t mul(uint8_t a, uint8_t b) { int r = 0; for (int i = 7; i >= 0; --i) { r = r << 1 ^ (r >> 7) * 0x11d; r ^= (b >> i & 1) * a; } return uint8_t(r); }
    static std::vector<uint8_t> check(const std::vector<uint8_t>& d)
    {
        std::vector<uint8_t> g(Check, 0), r(Check, 0); g.back() = 1; uint8_t root = 1;
        for (int i = 0; i < Check; ++i) { for (int j = 0; j < Check; ++j) { g[(size_t) j] = mul(g[(size_t) j], root); if (j + 1 < Check) g[(size_t) j] ^= g[(size_t) j + 1]; } root = mul(root, 2); }
        for (uint8_t b : d) { const uint8_t f = b ^ r.front(); r.erase(r.begin()); r.push_back(0); for (int i = 0; i < Check; ++i) r[(size_t) i] ^= mul(g[(size_t) i], f); } return r;
    }
    void set(int x, int y, bool v) { if (x < 0 || y < 0 || x >= N || y >= N) return; px[y][x] = v; fixed[y][x] = true; }
    void frame()
    {
        for (int i = 0; i < N; ++i) { set(6, i, i % 2 == 0); set(i, 6, i % 2 == 0); }
        for (auto [cx, cy] : { std::pair { 3, 3 }, { N - 4, 3 }, { 3, N - 4 } }) for (int y = -4; y <= 4; ++y) for (int x = -4; x <= 4; ++x) { const int r = std::max(std::abs(x), std::abs(y)); set(cx + x, cy + y, r != 2 && r != 4); }
        for (int y = -2; y <= 2; ++y) for (int x = -2; x <= 2; ++x) set(26 + x, 26 + y, std::max(std::abs(x), std::abs(y)) != 1);
        format(0);
    }
    void format(int m)
    {
        const int d = 1 << 3 | m; int r = d; for (int i = 0; i < 10; ++i) r = r << 1 ^ (r >> 9) * 0x537; const int b = (d << 10 | r) ^ 0x5412; const auto bit = [b](int i) { return (b >> i & 1) != 0; };      // 1: Stufe L
        for (int i = 0; i < 6; ++i) set(8, i, bit(i)); set(8, 7, bit(6)); set(8, 8, bit(7)); set(7, 8, bit(8)); for (int i = 9; i < 15; ++i) set(14 - i, 8, bit(i));
        for (int i = 0; i < 8; ++i) set(N - 1 - i, 8, bit(i)); for (int i = 8; i < 15; ++i) set(8, N - 15 + i, bit(i)); set(8, N - 8, true);
    }
    void place(const std::vector<uint8_t>& d)
    {
        size_t i = 0; for (int right = N - 1; right >= 1; right -= 2) { if (right == 6) right = 5; for (int v = 0; v < N; ++v) for (int j = 0; j < 2; ++j) { const int x = right - j, y = ((right + 1) & 2) == 0 ? N - 1 - v : v; if (! fixed[y][x] && i < d.size() * 8) { px[y][x] = (d[i >> 3] >> (7 - (i & 7)) & 1) != 0; ++i; } } }
    }
    void mask(int m)
    {
        for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x)
        {
            bool f = false; switch (m) { case 0: f = (x + y) % 2 == 0; break; case 1: f = y % 2 == 0; break; case 2: f = x % 3 == 0; break; case 3: f = (x + y) % 3 == 0; break; case 4: f = (x / 3 + y / 2) % 2 == 0; break; case 5: f = x * y % 2 + x * y % 3 == 0; break; case 6: f = (x * y % 2 + x * y % 3) % 2 == 0; break; default: f = ((x + y) % 2 + x * y % 3) % 2 == 0; break; }
            if (f && ! fixed[y][x]) px[y][x] = ! px[y][x];
        }
    }
    int penalty() const
    {
        int q = 0, dark = 0; for (int k = 0; k < 2; ++k) for (int a = 0; a < N; ++a) { int run = 0; bool last = false; for (int b = 0; b < N; ++b) { const bool v = k ? px[b][a] : px[a][b]; if (b > 0 && v == last) { if (++run == 5) q += 3; else if (run > 5) ++q; } else { run = 1; last = v; } } }
        for (int y = 0; y + 1 < N; ++y) for (int x = 0; x + 1 < N; ++x) if (px[y][x] == px[y][x + 1] && px[y][x] == px[y + 1][x] && px[y][x] == px[y + 1][x + 1]) q += 3;
        for (auto& r : px) for (bool v : r) dark += v; return q + std::abs(dark * 20 - N * N * 10) / (N * N) * 10;
    }
};
