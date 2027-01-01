#include "Drums.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <map>
#include <numeric>
#include "DrumData.h"
using namespace juce;
using namespace gk;

// Abtastrate umrechnen, gefensterter Sinc. Beide Raten sind ganze Zahlen, deshalb gibt es nur wenige Zwischenstellungen und jede hat ihren fertigen Filter.
struct Rates
{
    int up, down, half; std::vector<float> k; Rates(int from, int to) { const int g = std::gcd(from, to); up = to / g; down = from / g; const double cut = jmin(1.0, double(to) / from) * 0.96; half = (int(std::ceil(16 / cut)) + 3) / 4 * 4; k.resize(size_t(up) * size_t(2 * half)); for (int p = 0; p < up; ++p) for (int q = 0; q < 2 * half; ++q) { const double t = std::abs(q - half + 1 - double(p) / up), y = MathConstants<double>::pi * t * cut, z = t / half; k[size_t(p) * size_t(2 * half) + size_t(q)] = z >= 1 ? 0.0f : float(cut * (y < 1.0e-9 ? 1 : std::sin(y) / y) * (0.42 + 0.5 * std::cos(MathConstants<double>::pi * z) + 0.08 * std::cos(MathConstants<double>::twoPi * z))); } }
    std::vector<float> run(const float* x, int n) const
    {
        if (up == down) return { x, x + n }; std::vector<float> in(size_t(n + 2 * half), 0.0f); std::copy(x, x + n, in.begin() + half); std::vector<float> o(size_t(int64(n) * up / down)); const int len = 2 * half;
        for (size_t i = 0; i < o.size(); ++i) { const int64 at = int64(i) * down; const float *a = in.data() + at / up + 1, *f = k.data() + size_t(at % up) * size_t(len); float s[8] {}; for (int q = 0; q < len; q += 8) for (int j = 0; j < 8; ++j) s[j] += a[q + j] * f[q + j]; o[i] = s[0] + s[1] + s[2] + s[3] + s[4] + s[5] + s[6] + s[7]; } return o;
    }
};
std::shared_ptr<const DrumKit> DrumKit::load(int number, double rate)
{
    static CriticalSection lock; static std::map<std::pair<int, int>, std::weak_ptr<const DrumKit>> known; const ScopedLock sl(lock); auto& slot = known[{ number, roundToInt(rate) }]; if (auto k = slot.lock()) return k;
    static const char* const names[NumDrums] { "kick", "snare", "stick", "hatc", "hath", "hato", "hatp", "ride", "bell", "crash", "tom1", "tom2" }; const std::pair<const char*, int> data[Num] { { DrumData::rock_zip, DrumData::rock_zipSize }, { DrumData::club_zip, DrumData::club_zipSize }, { DrumData::elektro_zip, DrumData::elektro_zipSize } };
    auto kit = std::make_shared<DrumKit>(); kit->sr = rate; kit->number = number; const auto [bytes, size] = data[jlimit(0, Num - 1, number)]; MemoryInputStream in(bytes, (size_t) size, false); ZipFile zip(in); FlacAudioFormat flac; std::unique_ptr<Rates> rates; double fileRate = 0;
    for (int d = 0; d < NumDrums; ++d) for (int v = 0; v < 3; ++v) for (int t = 1; t <= 8; ++t)
    {
        const int i = zip.getIndexOfFileName(String(names[d]) + "_" + String(v + 1) + "_" + String(t) + ".flac"); if (i < 0) break; std::unique_ptr<InputStream> s(zip.createStreamForEntry(i)); auto mem = std::make_unique<MemoryBlock>(); s->readIntoMemoryBlock(*mem);
        std::unique_ptr<AudioFormatReader> r(flac.createReaderFor(new MemoryInputStream(*mem, false), true)); if (! r) continue; const int n = (int) r->lengthInSamples; AudioBuffer<float> b(2, n); r->read(&b, 0, n, 0, true, true); if (! rates || fileRate != r->sampleRate) { fileRate = r->sampleRate; rates = std::make_unique<Rates>(roundToInt(fileRate), roundToInt(rate)); } Hit h; for (int c = 0; c < 2; ++c) h.ch[c] = rates->run(b.getReadPointer(c), n); kit->hit[d][v].push_back(std::move(h));
    }
    slot = kit; return kit;
}
