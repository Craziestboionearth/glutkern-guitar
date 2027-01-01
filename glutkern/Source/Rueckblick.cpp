#include "Rueckblick.h"
#include "PluginProcessor.h"
using namespace juce;
using namespace gk;

namespace raw
{
// ---- Ringspeicher
void Memory::prepare(double r, double seconds)
{
    const auto want = r > 0 && seconds > 0 ? (int64) std::ceil(r * seconds) : 0; if (std::abs(r - rate) < 0.01 && want == room && active == (want > 0)) return;
    std::vector<float> old; int64 from = 0; if (want > 0 && std::abs(r - rate) < 0.01) old = copy(from);
    std::unique_ptr<std::atomic<float>[]> next; const int64 cap = want > 0 ? want + (int64) std::ceil(r * 5) : 0; if (cap > 0) next.reset(new std::atomic<float>[(size_t) cap] {});
    active = false; while (inside) Thread::yield();             // ab hier fasst der Audio-Thread nichts mehr an
    // Was waehrend des Umbaus gespielt wurde, fehlt; es sind Millisekunden
    const int64 keep = jmin((int64) old.size(), want), end = from + (int64) old.size(); if (cap > 0) for (int64 i = 0; i < keep; ++i) next[size_t((end - keep + i) % cap)].store(old[old.size() - size_t(keep - i)], std::memory_order_relaxed);
    ring = std::move(next); size = cap; room = want; rate = r; if (keep == 0) { quiet = int64(r * HoldSeconds); rest = true; floor = 1; } else count = end;
    at = cap > 0 ? count % cap : 0; frameLen = 0; framePeak = 0; first = keep > 0 ? end - keep : count.load(); active = want > 0;
}
void Memory::write(const float* l, const float* r, int channel, int n) noexcept
{
    inside = true;
    if (active && n > 0)
    {
        const auto in = [&](int i) { const float v = r == nullptr || channel == 0 ? l[i] : channel == 1 ? r[i] : 0.5f * (l[i] + r[i]); return std::isfinite(v) ? v : 0.0f; };
        float pk = 0; for (int i = 0; i < n; ++i) pk = jmax(pk, std::abs(in(i)));
        // Grundrauschen: folgt Pausen sofort, steigt nur langsam. Die Grenze liegt 10 dB darueber, aber nie ueber -45 dB, damit leises Spiel nicht als Pause gilt.
        framePeak = jmax(framePeak, pk); if ((frameLen += n) >= int(rate * 0.05)) { floor = jmax(1e-5f, jmin(framePeak, floor * std::exp2(float(frameLen / (rate * 3))))); framePeak = 0; frameLen = 0; }
        if (pk > jlimit(0.001f, 0.0056f, floor * 3)) quiet = 0; else quiet += n;
        const bool pause = quiet > int64(rate * HoldSeconds); if (! pause) { for (int i = 0; i < n; ++i) { ring[(size_t) at].store(in(i), std::memory_order_relaxed); if (++at >= size) at = 0; } count.store(count.load(std::memory_order_relaxed) + n, std::memory_order_release); } rest = pause;
    }
    inside = false;
}
std::vector<float> Memory::copy(int64& from) const
{
    std::vector<float> x; const int64 end = count.load(std::memory_order_acquire); from = oldest(end); if (size <= 0 || end <= from) { from = end; return x; }
    x.resize(size_t(end - from)); int64 k = from % size; for (auto& v : x) { v = ring[(size_t) k].load(std::memory_order_relaxed); if (++k >= size) k = 0; }
    if (const int64 late = count.load(std::memory_order_acquire) - from - size; late > 0) { const auto cut = jmin((int64) x.size(), late + int64(rate)); x.erase(x.begin(), x.begin() + cut); from += cut; }      // der Schreiber hat den Anfang schon eingeholt: nur moeglich, wenn dieser Thread sekundenlang stand
    return x;
}

// ---- Eingefrorener Stand
void Clip::analyse()
{
    const int64 n = length(); peaks.assign(size_t((n + PeakLen - 1) / PeakLen), 0.0f); for (int64 i = 0; i < n; ++i) { auto& q = peaks[size_t(i / PeakLen)]; q = jmax(q, std::abs(x[(size_t) i])); }
    phrases.clear(); if (peaks.empty()) return; const int hop = jmax(1, roundToInt(rate * 0.02 / PeakLen)), N = int((peaks.size() + (size_t) hop - 1) / (size_t) hop); std::vector<float> f((size_t) N); for (size_t i = 0; i < peaks.size(); ++i) { auto& q = f[i / (size_t) hop]; q = jmax(q, peaks[i]); }
    auto sorted = f; std::nth_element(sorted.begin(), sorted.begin() + N / 10, sorted.end()); const float limit = jlimit(0.001f, 0.01f, sorted[size_t(N / 10)] * 3); const double len = double(hop) * PeakLen / rate; const int gap = int(2 / len);
    int a = -1, last = 0, loud = 0; const auto close = [&] { if (a >= 0 && loud * len >= 0.3) phrases.push_back({ jmax((int64) 0, int64(a) * hop * PeakLen - int64(rate * 0.15)), jmin(n, int64(last + 1) * hop * PeakLen + int64(rate * 0.5)) }); a = -1; loud = 0; };      // kuerzer als 0,3 s: ein Knacken, kein Riff
    for (int i = 0; i < N; ++i) if (f[(size_t) i] > limit) { if (a >= 0 && i - last > gap) close(); if (a < 0) a = i; last = i; ++loud; } close();
}
const Mark* Clip::markAt(int64 i) const { const Mark* r = nullptr; for (auto& m : marks) if (r == nullptr || m.at <= from + i) r = &m; else break; return r; }
const Mark* Clip::soundOf(int64 a, int64 b) const
{
    const Mark* best = nullptr; int64 most = -1; for (size_t i = 0; i < marks.size(); ++i)
    {
        if (marks[i].state == nullptr) continue; int64 sum = 0; for (size_t k = 0; k < marks.size(); ++k) if (marks[k].state == marks[i].state) { const int64 s = k == 0 ? 0 : marks[k].at - from, e = k + 1 < marks.size() ? marks[k + 1].at - from : length(); sum += jmax((int64) 0, jmin(b, e) - jmax(a, s)); } if (sum > most) { most = sum; best = &marks[i]; }
    }
    return best;
}
int64 Clip::timeAt(int64 i) const { const auto* m = markAt(i + int64(rate * 0.2));      // eine Stelle beginnt etwas vor ihrem ersten Ton, die Uhrzeit gilt ab der Pause davor
    return m == nullptr ? 0 : m->time + int64(double(from + i - m->at) * 1000 / rate); }
float Clip::peak(int64 a, int64 b) const { float v = 0; const int64 e = jmin((int64) peaks.size(), jmax(b, a + 1) / PeakLen + 1); for (int64 i = jmax((int64) 0, a / PeakLen); i < e; ++i) v = jmax(v, peaks[(size_t) i]); return v; }

struct ClipReader : AudioFormatReader
{
    ClipReader(std::shared_ptr<const Clip> c, int64 s, int64 e) : AudioFormatReader(nullptr, "Rueckblick"), clip(std::move(c)), start(s) { sampleRate = clip->rate; bitsPerSample = 32; usesFloatingPointData = true; numChannels = 1; lengthInSamples = e - s; }
    bool readSamples(int* const* d, int nd, int off, int64 pos, int n) override
    {
        for (int c = 0; c < nd; ++c) if (auto* o = reinterpret_cast<float*>(d[c])) for (int i = 0; i < n; ++i) { const int64 k = pos + i; o[off + i] = c == 0 && k >= 0 && k < lengthInSamples ? clip->x[size_t(start + k)] : 0.0f; } return true;
    }
    std::shared_ptr<const Clip> clip; int64 start;
};
std::unique_ptr<AudioFormatReader> Clip::reader(const std::shared_ptr<const Clip>& self, int64 a, int64 b) const { a = jlimit((int64) 0, length(), a); return std::make_unique<ClipReader>(self, a, jlimit(a, length(), b)); }

// ---- Steuerung
Lookback::~Lookback() { while (pending > 0) Thread::sleep(5); }     // was gesichert werden soll, wird noch fertig geschrieben
static bool inPlugin(const GlutkernProcessor& p) { return p.wrapperType != AudioProcessor::wrapperType_Standalone && p.wrapperType != AudioProcessor::wrapperType_Undefined; }
int Lookback::minutes() const { return p.offlineOnly ? 0 : jlimit(0, 30, settings::get(inPlugin(p) ? "rueckblick_plugin" : "rueckblick", inPlugin(p) ? "0" : "5").getIntValue()); }
void Lookback::setMinutes(int m) { settings::set(inPlugin(p) ? "rueckblick_plugin" : "rueckblick", String(m)); prepare(lastRate); }
void Lookback::prepare(double r)
{
    if (std::abs(r - lastRate) > 0.01) marks.clear(); lastRate = r; if (r <= 0) return; memory.prepare(r, minutes() * 60.0); seen = memory.total(); rested = true; if (! memory.on()) marks.clear();
}
int64 Lookback::soundKey() const
{
    int64 h = p.presetName.hashCode64() * 31 + (int64) p.structure(); const auto add = [&h](float v) { h = h * 1000003 + roundToInt(v * 1000); }; for (int v = 0; v < NumVals; ++v) add(p.valueNow(v)); for (int g : { (int) GInGain, (int) GTranspose, (int) GGate, (int) GGateThr, (int) GDenoise }) add(p.globalNow(g)); if (const auto t = p.tune(); t.mode > 0) add(float(t.mode * 100 + t.limit * 2 + int(t.chords))); return h * 31 + p.scene();
}
void Lookback::mark(int64 at, int64 time)
{
    const auto k = soundKey(); Mark m { at, time, p.presetName, nullptr }; if (! marks.empty() && k == key && marks.back().state) { m.state = marks.back().state; m.sound = marks.back().sound; } else { auto mb = std::make_shared<MemoryBlock>(); p.getStateInformation(*mb); m.state = std::move(mb); key = k; } checked = Time::currentTimeMillis(); marks.push_back(std::move(m));
}
// Merkt sich zu jeder Stelle Uhrzeit und Sound. Der Zaehler steht in Pausen still, daher ist sein letzter Stand genau der Anfang des neuen Spiels.
void Lookback::watch()
{
    if (! memory.on()) return; const int64 t = memory.total(), now = Time::currentTimeMillis(); const auto ms = [&](int64 n) { return int64(double(n) * 1000 / memory.sampleRate()); };
    if (t != seen) { if (rested) { mark(seen, now - ms(t - seen)); rested = false; } else if (now - checked > 2000) { checked = now; if (soundKey() != key) mark(t, now); } }
    if (memory.resting()) rested = true; seen = t; while (marks.size() > 1 && marks[1].at <= memory.oldest()) marks.erase(marks.begin());
}
std::shared_ptr<const Clip> Lookback::freeze() const
{
    auto c = std::make_shared<Clip>(); c->rate = jmax(1.0, memory.sampleRate()); c->x = memory.copy(c->from); c->marks = marks; c->analyse(); return c;
}
std::shared_ptr<const Clip> Lookback::open(const File& f)
{
    AudioFormatManager m; m.registerBasicFormats(); const std::unique_ptr<AudioFormatReader> r(m.createReaderFor(f)); if (! r || r->sampleRate <= 0 || r->lengthInSamples < 1 || double(r->lengthInSamples) > MaxTake * r->sampleRate) return {};
    TakeSource s; if (! s.open(f, r->sampleRate)) return {}; auto c = std::make_shared<Clip>(); c->rate = r->sampleRate; c->take = f; c->x.resize((size_t) s.length()); for (int64 i = 0; i < s.length(); i += 65536) if (! s.read(i, c->x.data() + i, int(jmin((int64) 65536, s.length() - i)))) return {};
    Mark k; if (const auto x = parseXML(f.withFileExtension("glutraw"))) { k.time = x->getStringAttribute("zeit").getLargeIntValue(); k.sound = x->getStringAttribute("sound"); } if (k.time <= 0) k.time = f.getLastModificationTime().toMilliseconds(); c->marks.push_back(k); c->analyse(); return c;
}
void Lookback::save(std::shared_ptr<const Clip> c, int64 a, int64 b, const File& folder)
{
    if (c == nullptr) return; a = jlimit((int64) 0, c->length(), a); b = jlimit(a, c->length(), b); if (b <= a) return;
    std::shared_ptr<XmlElement> note; if (c->take != File()) { if (auto x = parseXML(c->take.withFileExtension("glutraw"))) note = std::move(x); } else if (const auto* m = c->soundOf(a, b)) { note = std::make_shared<XmlElement>("GlutkernTake"); note->setAttribute("format", 1); note->setAttribute("sound", m->sound); if (auto x = AudioProcessor::getXmlFromBinary(m->state->getData(), (int) m->state->getSize())) note->addChildElement(x.release()); }
    if (note) { note->setAttribute("zeit", String(c->timeAt(a))); note->removeAttribute("verloren"); note->removeAttribute("abgebrochen"); }
    const auto base = c->take != File() ? c->take.getFileNameWithoutExtension() + " - " + T("Ausschnitt") : T("Rückblick") + " " + Time(c->timeAt(a)).formatted("%Y-%m-%d %H.%M.%S"); ++pending;
    pool.addJob([this, c, a, b, folder, note, base]
    {
        Result r; r.done = true; folder.createDirectory(); WavFile w; const auto side = [&] { return r.file.withFileExtension("glutraw"); };
        for (int k = 1; ! w.isOpen() && k < 9999; ++k) { r.file = folder.getChildFile(base + (k > 1 ? " (" + String(k) + ")" : String()) + ".wav"); if (side().exists()) continue; if (! w.create(r.file, 1, roundToInt(c->rate)) && w.error() != EEXIST) break; }
        if (w.isOpen())
        {
            r.ok = true; for (int64 i = a; r.ok && i < b; i += 65536) r.ok = w.append(c->x.data() + i, int(jmin((int64) 65536, b - i))); w.close(); if (r.ok && note) r.ok = note->writeTo(side());
            if (! r.ok) { r.file.deleteFile(); side().deleteFile(); }       // nur die eben selbst angelegten Dateien
        }
        { const ScopedLock l(lock); results.push_back(r); } --pending;
    });
}
Lookback::Result Lookback::poll() { watch(); const ScopedLock l(lock); if (results.empty()) return {}; const auto r = results.front(); results.erase(results.begin()); return r; }
} // namespace raw
