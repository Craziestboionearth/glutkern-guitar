// Fuzz mit zwei hart uebersteuerten Stufen und schraegem Arbeitspunkt. "Fuzz" verschiebt den Arbeitspunkt der ersten Stufe: weit zugedreht oeffnet sie erst bei kraeftigem Anschlag, leise Toene reissen ab.
#pragma once
namespace gk
{
struct Factory
{
    // (n0 + n1 s + n2 s^2) / (d0 + d1 s + d2 s^2) mit s = jf / f0, bilinear uebertragen
    struct Sec
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void set(double sr, double f0, double n0, double n1, double n2, double d0, double d1, double d2) { const double k = 1 / std::tan(juce::MathConstants<double>::pi * std::min(f0, sr * 0.45) / sr), q = d0 + d1 * k + d2 * k * k; b0 = float((n0 + n1 * k + n2 * k * k) / q); b1 = float(2 * (n0 - n2 * k * k) / q); b2 = float((n0 - n1 * k + n2 * k * k) / q); a1 = float(2 * (d0 - d2 * k * k) / q); a2 = float((d0 - d1 * k + d2 * k * k) / q); }
        float tick(float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };
    static float at(float x, std::initializer_list<float> v) { const int n = (int) v.size() - 1; const float u = juce::jlimit(0.0f, 1.0f, x) * float(n); const int i = std::min(n - 1, int(u)); return v.begin()[i] + (u - float(i)) * (v.begin()[i + 1] - v.begin()[i]); }
    static float sig(float x) { return 1 / (1 + std::exp(-juce::jlimit(-40.0f, 40.0f, x))); }
    float in = 0, lp = 0, dc = 0, hp = 0, st = 0, dc2 = 0, h2 = 0, w = 0, b1 = 0, gain = 0; bool fresh = true; Sec res, shelf; void reset() { in = lp = hp = st = dc2 = h2 = w = 0; fresh = true; res.z1 = res.z2 = shelf.z1 = shelf.z2 = 0; }
    // fuzz, tone, bass: 0..1, level: linear
    template <typename O> void process(float* d, int n, double sr, O& over, float fuzz, float tone, float bass, float level)
    {
        const float up = float(sr) * O::X; const auto c = [](double f, double s) { return float(1 - std::exp(-juce::MathConstants<double>::twoPi * f / s)); };
        const float bias = at(fuzz, { 5.12f, 5.05f, 4.89f, 4.03f, 3.59f, 2.55f, 1.7f, 1.34f, 1.02f }), g = level * at(fuzz, { 0.46f, 0.45f, 0.40f, 0.49f, 0.57f, 0.76f, 0.89f, 0.94f, 1.0f });
        if (fresh) { fresh = false; b1 = bias; gain = g; dc = sig(b1); dc2 = sig(1.64f); }
        const float aIn = c(130, up), aLp = c(1666, up), aHp = c(54.5, up), aSt = c(221, up), aDc = c(4, up), aB = c(20, up);
        over.run(d, n, [&](float* u, int m) { for (int i = 0; i < m; ++i)
        {
            b1 += aB * (bias - b1); in += aIn * (u[i] - in); lp += aLp * (u[i] - in - lp); float x = sig(84.4f * lp + b1); dc += aDc * (x - dc); x -= dc; hp += aHp * (x - hp); st += aSt * (x - hp - 0.313f * x - st); u[i] = sig(1.64f - 400 * st);
        } });
        // Klangnetz am Ausgang, an BIAS angepasst: Tiefpass mit Durchschlag in den Hoehen
        const double ft = at(tone, { 446.8f, 570, 704.9f, 872.4f, 1199.5f }); res.set(sr, 1636.7, 1, 9.233, -6.787, 1, 1 / 0.695, 1); shelf.set(sr, ft, 1, ft / (2392.4 * at(fuzz, { 7, 6, 5, 3.6f, 2.3f, 1.5f, 1, 1, 1 })), 0, 1, 1, 0);
        const float d2 = c(4, sr), a2 = c(at(bass, { 105.8f, 144.5f, 135.5f, 33.6f, 319.6f }), sr), aw = c(85, sr), k = at(bass, { 0.871f, 0.746f, 0.772f, -0.975f, -1.675f }), ag = c(20, sr);
        for (int i = 0; i < n; ++i) { float x = d[i]; dc2 += d2 * (x - dc2); x -= dc2; h2 += a2 * (x - h2); w += aw * (x - w); gain += ag * (g - gain); d[i] = -0.2443f * gain * shelf.tick(res.tick(x - h2 + k * w)); }
    }
};
}
