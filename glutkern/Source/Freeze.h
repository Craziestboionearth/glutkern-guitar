// Freeze: haelt den Akkord, der beim Einschalten klingt. Aus den letzten rund 0,3 Sekunden werden die Teiltoene gemessen und als stehende Sinusschwingungen
// weitergespielt. Dadurch gibt es keine Schleife, die man wiederkehren hoert, und keine Naht. Hoert auch ausgeschaltet zu, damit der Akkord sofort bereitliegt.
#pragma once

namespace gk
{
struct Freeze
{
    static constexpr int Max = 240, Banks = 4, Step = 64, Lanes = 8, MaxPeaks = 6000, Front = 500; enum Stage { Idle, Want, Transform, Pick }; enum Shape { Swap, Release };
    struct Bank
    {
        float re[Max] {}, im[Max] {}, cr[Max] {}, ci[Max] {}, l[Max] {}, r[Max] {}, dl[Max] {}, dr[Max] {}, hz[Max] {}, amp[Max] {}, p1[Max] {}, p2[Max] {}, r1[Max] {}, r2[Max] {};
        int n = 0, shape = Swap; float at = 0, to = 0; bool fresh = false;
        float level() const { return shape == Swap ? std::sin(1.5707963f * at) : at * at; }      // Wechsel mit gleicher Leistung, Ausklang wie eine Saite
        void bend(int s) { if (s == shape) return; const float v = juce::jlimit(0.0f, 1.0f, level()); shape = s; at = s == Swap ? std::asin(v) / 1.5707963f : std::sqrt(v); }
    };
    double sr = 48000; int order = 15, size = 32768, wp = 0, L = 0, cc = 0, stage = Idle, waited = 0, since = 1 << 28; std::vector<float> ring, z; std::unique_ptr<juce::dsp::FFT> fft; std::unique_ptr<Bank[]> bank; double sumW = 1, power = 0; juce::uint32 seed = 1;
    float fast = 0, bed = 0, hfast = 0, hbed = 0, hx = 0, peak = 0, top = 0, inNow = 0; bool armed = true, was = false; Glide level, dry; int pk[MaxPeaks] {}; float pd[Front] {}; std::vector<int> keep;

    void prepare(double s) { sr = s; order = 15; while ((1 << order) < 0.66 * sr) ++order; size = 1 << order; fft = std::make_unique<juce::dsp::FFT>(order); z.assign((size_t) size * 2, 0); ring.assign((size_t) size / 2, 0); keep.reserve(MaxPeaks); if (! bank) bank = std::make_unique<Bank[]>(Banks); wp = 0; since = 1 << 28; fast = bed = hfast = hbed = hx = peak = top = inNow = 0; armed = true; reset(); }
    void reset() { for (int b = 0; b < Banks; ++b) { bank[b].n = 0; bank[b].at = bank[b].to = 0; } stage = Idle; was = false; cc = 0; waited = 0; }      // Ringspeicher bleibt: der Akkord von eben soll greifbar sein
    float dice() { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / 16777216.0f; }

    // Anschlag wie bei der Talkbox: schnelle gegen langsame Huellkurve, dazu die Hoehen, in denen das Plektrum auch in klingende Saiten hinein auffaellt
    bool struck(float x)
    {
        const float fs = float(sr), ax = std::abs(x); hx += (x - hx) * std::min(1.0f, 6.2832f * 1800 / fs); const float ah = std::abs(x - hx), kb = 1 / (fs * 0.045f);
        fast = std::max(ax, fast * (1 - 1 / (fs * 0.012f))); bed += (fast - bed) * kb; hfast = std::max(ah, hfast * (1 - 1 / (fs * 0.006f))); hbed += (hfast - hbed) * kb; peak = std::max(fast, peak * (1 - 1 / (fs * 5))); since = std::min(since + 1, 1 << 28); top = since < int(sr * 0.04) ? fast : std::max(top, fast);
        if (fast < bed * 1.2f && hfast < hbed * 1.5f) armed = true;
        if (armed && fast > std::max(0.0016f, peak * 0.05f) && since > int(sr * 0.088) && (fast > bed * 1.75f || (hfast > hbed * 3.0f && hfast > 0.04f * peak && fast > bed * 1.12f))) { armed = false; since = 0; return true; } return false;
    }
    bool listen(const float* l, const float* r, int n, const float* di)
    {
        const int m = size / 2 - 1; bool hit = false; const float d = 1 - 1 / float(sr * 0.05);
        for (int i = 0; i < n; ++i) { const float x = r ? 0.5f * (l[i] + r[i]) : l[i]; ring[(size_t) wp] = x; wp = (wp + 1) & m; inNow = std::max(std::abs(x), inNow * d); if (struck(di ? di[i] : x)) hit = true; } return hit;
    }

    // Greifen in drei Schritten, je einer pro Block, damit kleine Puffer nicht ins Stocken kommen
    void grab()
    {
        const float ms = float(sr) * 0.001f;
        if (stage == Want)
        {
            if (fast < 0.0015f || inNow < 1.0e-4f) { waited = 0; return; }          // nichts klingt: auf den naechsten Akkord warten
            const bool ripe = since >= int(240 * ms), dying = since >= int(90 * ms) && fast < 0.3f * top; if (! ripe && ! dying && waited < int(300 * ms))
                return;
            // Den Anschlag selbst auslassen. Wird dauernd weitergezupft, zaehlt ein fester Ausschnitt mit den letzten Toenen.
            L = ripe || dying ? juce::jlimit(int(64 * ms), size / 2, since - int(25 * ms)) : int(200 * ms); const int m = size / 2 - 1; sumW = power = 0; double w2 = 0; std::fill(z.begin(), z.end(), 0.0f);
            const double st = juce::MathConstants<double>::twoPi / L; double c = 1, s = 0; const double cs = std::cos(st), sn = std::sin(st);
            for (int i = 0; i < L; ++i) { const float w = float(0.5 - 0.5 * c), x = ring[size_t((wp - L + i) & m)] * w; z[(size_t) i] = x; sumW += w; w2 += double(w) * w; power += double(x) * x; const double t = c * cs - s * sn; s = s * cs + c * sn; c = t; } power /= w2; stage = Transform; return;
        }
        if (stage == Transform) { fft->performRealOnlyForwardTransform(z.data(), true); stage = Pick; return; }
        if (stage != Pick) return; stage = Idle;
        const int half = size / 2; const double bin = sr / size; float* P = z.data(); float hi = 0; for (int i = 0; i <= half; ++i) { P[i] = z[(size_t) i * 2] * z[(size_t) i * 2] + z[(size_t) i * 2 + 1] * z[(size_t) i * 2 + 1]; }
        const int from = std::max(2, int(38 / bin)), to = std::min(half - 2, int(std::min(11000.0, sr * 0.45) / bin)); for (int i = from; i < to; ++i) hi = std::max(hi, P[i]); if (hi <= 0) return;
        int cnt = 0; for (int i = from; i < to && cnt < MaxPeaks; ++i) if (P[i] > P[i - 1] && P[i] >= P[i + 1] && P[i] > hi * 1.0e-6f) pk[cnt++] = i;
        const auto louder = [P](int a, int b) { return P[a] * float(a) > P[b] * float(b); };       // hohe Teiltoene zaehlen etwas mehr
        if (cnt > Front) { std::nth_element(pk, pk + Front, pk + cnt, louder); cnt = Front; std::sort(pk, pk + cnt); } for (int i = 0; i < cnt; ++i) pd[i] = 10 * std::log10(P[pk[i]]);
        // Nebenzipfel des Fensters sind keine Teiltoene
        const float per = float(L) / float(size); const int reach = int(40 / per); keep.clear();
        for (int a = 0; a < cnt; ++a)
        {
            bool ok = true; const auto covers = [&](int b) { const float d = float(std::abs(pk[a] - pk[b])) * per; return pd[b] - (d < 2.5f ? 26.0f : 28 + 18 * std::log2(d / 2.5f)) > pd[a]; };
            for (int b = a - 1; ok && b >= 0 && pk[a] - pk[b] < reach; --b) ok = ! covers(b); for (int b = a + 1; ok && b < cnt && pk[b] - pk[a] < reach; ++b) ok = ! covers(b); if (ok) keep.push_back(pk[a]);
        }
        if (keep.size() > (size_t) Max) { std::nth_element(keep.begin(), keep.begin() + Max, keep.end(), louder); keep.resize(Max); }
        int q = 0; for (int b = 1; b < Banks; ++b) if (bank[b].level() < bank[q].level()) q = b; auto& k = bank[q]; k.n = 0; double sum = 0;
        for (int i : keep)
        {
            const double x = std::log(P[i - 1] + 1e-20), y = std::log(P[i] + 1e-20), v = std::log(P[i + 1] + 1e-20), den = x - 2 * y + v, o = den < -1e-9 ? juce::jlimit(-0.5, 0.5, 0.5 * (x - v) / den) : 0.0; const int j = k.n++;
            k.hz[j] = float((i + o) * bin); k.amp[j] = float(std::exp(0.5 * (y - 0.25 * (x - v) * o)) / (sumW * 0.5)); sum += 0.5 * k.amp[j] * k.amp[j]; const float ph = 6.2831853f * dice(); k.re[j] = std::cos(ph); k.im[j] = std::sin(ph);
            k.p1[j] = dice(); k.p2[j] = dice(); k.r1[j] = 0.07f + 0.35f * dice(); k.r2[j] = 0.05f + 0.22f * dice();
        }
        while (k.n % Lanes) { const int j = k.n++; k.hz[j] = 100; k.amp[j] = k.p1[j] = k.p2[j] = k.r1[j] = k.r2[j] = 0; k.re[j] = 1; k.im[j] = 0; }
        const float fit = float(juce::jlimit(0.7, 1.6, std::sqrt(power / (sum + 1e-20)))); for (int j = 0; j < k.n; ++j) k.amp[j] *= fit;
        for (int b = 0; b < Banks; ++b) if (b != q && bank[b].n) { bank[b].bend(Swap); bank[b].to = 0; bank[b].fresh = false; } k.shape = Swap; k.at = 0; k.to = 1; k.fresh = true;
    }

    // Reglerstand und Bewegung alle 64 Samples, dazwischen laeuft alles geradlinig
    void steer(Bank& k, float tone, float move)
    {
        const float dt = float(Step / sr), inv = 1.0f / Step, e = (tone - 5) * 0.22f;
        for (int j = 0; j < k.n; ++j)
        {
            k.p1[j] += k.r1[j] * dt; if (k.p1[j] >= 1) k.p1[j] -= 1; k.p2[j] += k.r2[j] * dt; if (k.p2[j] >= 1) k.p2[j] -= 1; const float u = Osc::sine(k.p1[j]) * move, v = Osc::sine(k.p2[j]) * move;
            const float a = k.amp[j] * (k.hz[j] > 400 ? std::min(4.0f, std::pow(k.hz[j] / 400, e)) : 1.0f), gl = a * (1 + 0.5f * u + 0.4f * v), gr = a * (1 + 0.5f * u - 0.4f * v);
            const float w = 6.2831853f * k.hz[j] * (1 + 0.0026f * v) / float(sr); k.cr[j] = std::cos(w); k.ci[j] = std::sin(w); const float g = 1.5f - 0.5f * (k.re[j] * k.re[j] + k.im[j] * k.im[j]); k.re[j] *= g; k.im[j] *= g;
            if (k.fresh) { k.l[j] = gl; k.r[j] = gr; } k.dl[j] = (gl - k.l[j]) * inv; k.dr[j] = (gr - k.r[j]) * inv;
        }
        k.fresh = false;
    }
    static void sing(Bank& k, float& L, float& R)
    {
        float sl[Lanes] {}, sr[Lanes] {};
        for (int j = 0; j < k.n; j += Lanes) { float *re = k.re + j, *im = k.im + j, *l = k.l + j, *r = k.r + j; const float *cr = k.cr + j, *ci = k.ci + j, *dl = k.dl + j, *dr = k.dr + j;
            for (int q = 0; q < Lanes; ++q) { const float t = re[q] * cr[q] - im[q] * ci[q]; im[q] = re[q] * ci[q] + im[q] * cr[q]; re[q] = t; l[q] += dl[q]; r[q] += dr[q]; sl[q] += t * l[q]; sr[q] += t * r[q]; } }
        for (int q = 0; q < Lanes; ++q) { L += sl[q]; R += sr[q]; }
    }

    // p: Lautstaerke, Einblenden, Ausklang, Ton, Bewegung, Ausloeser, Gitarre. di fehlt, wenn nur nachgeklungen oder gemessen wird: dann nichts greifen und loslassen.
    void process(float* l, float* r, int n, const float* p, const float* di, juce::SmoothedValue<float>& in)
    {
        const bool on = in.getTargetValue() > 0.5f && di != nullptr, hit = listen(l, r, n, di);
        if (on && (! was || (p[5] > 0.5f && hit))) { if (stage != Want) waited = 0; stage = Want; } if (! on) { stage = Idle; for (int b = 0; b < Banks; ++b) if (bank[b].n) { bank[b].bend(Release); bank[b].to = 0; } } was = on;
        if (stage != Idle) { waited += n; grab(); }
        const float up = 1 / float(sr * std::max(0.005f, p[1])), down = 1 / float(sr * std::max(0.02f, p[2])), vol = p[0] * 0.01f, thru = di ? p[6] * 0.01f : 1.0f, move = p[4] * 0.01f;
        for (int i = 0; i < n; ++i)
        {
            float a = 0, b = 0; for (int q = 0; q < Banks; ++q)
            {
                auto& k = bank[q]; if (k.n == 0) continue; if (cc == 0 || k.fresh) steer(k, p[3], move);
                const float s = k.shape == Release ? down : up; k.at = k.to > k.at ? std::min(k.to, k.at + s) : std::max(k.to, k.at - s); if (k.at <= 0 && k.to <= 0) { k.n = 0; continue; } float x = 0, y = 0; sing(k, x, y); const float g = k.at >= 1 ? 1.0f : k.level(); a += x * g; b += y * g;
            }
            cc = (cc + 1) % Step; const float v = level.to(vol, 0.002f), d = 1 + (dry.to(thru, 0.002f) - 1) * in.getNextValue(); l[i] = l[i] * d + a * v; r[i] = r[i] * d + b * v;
        }
    }
    bool holding() const { for (int b = 0; b < Banks; ++b) if (bank[b].n && bank[b].to > 0) return true; return false; }
};
} // namespace gk
