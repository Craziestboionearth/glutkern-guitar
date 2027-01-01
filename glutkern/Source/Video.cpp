#include "Video.h"
#include "PluginProcessor.h"
#include <time.h>
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif
using namespace juce;

kamera::System*& kamera::system() { static System* s = nullptr; return s; }

namespace video
{
int64 hostNow() noexcept
{
   #if JUCE_MAC
    return (int64) clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
   #elif JUCE_WINDOWS
    return int64(Time::highResolutionTicksToSeconds(Time::getHighResolutionTicks()) * 1e9);
   #else
    timespec t {}; clock_gettime(CLOCK_MONOTONIC, &t); return int64(t.tv_sec) * 1000000000 + t.tv_nsec;
   #endif
}

// ---- Abgriff
void Tap::arm(bool b) { if (b && ring.empty()) { ring.resize(size_t(Frames) * 2); list.resize(Blocks); } on.store(b, std::memory_order_release); }
void Tap::push(const float* l, const float* r, int n, double sr, int64 host, int64 now) noexcept
{
    if (! on.load(std::memory_order_acquire) || n <= 0) return; for (int c = 0; c < 2; ++c) { const auto e = FloatVectorOperations::findMinAndMax(c ? r : l, n); const float v = jmax(-e.getStart(), e.getEnd()); if (v > top[c].load()) top[c] = v; }
    if (audio.getFreeSpace() < n || blocks.getFreeSpace() < 1) { lost += n; return; }
    int a, an, b, bn; audio.prepareToWrite(n, a, an, b, bn); for (int i = 0; i < an; ++i) { ring[size_t(a + i) * 2] = l[i]; ring[size_t(a + i) * 2 + 1] = r[i]; } for (int i = 0; i < bn; ++i) { ring[size_t(b + i) * 2] = l[an + i]; ring[size_t(b + i) * 2 + 1] = r[an + i]; } audio.finishedWrite(n);
    blocks.prepareToWrite(1, a, an, b, bn); list[(size_t) (an > 0 ? a : b)] = { n, sr, host, now }; blocks.finishedWrite(1);
}
bool Tap::pull(Block& q, std::vector<float>& lr)
{
    int a, an, b, bn; blocks.prepareToRead(1, a, an, b, bn); if (an + bn < 1) return false; q = list[(size_t) (an > 0 ? a : b)]; blocks.finishedRead(1); lr.resize(size_t(q.n) * 2);
    audio.prepareToRead(q.n, a, an, b, bn); std::copy_n(ring.data() + size_t(a) * 2, size_t(an) * 2, lr.data()); if (bn > 0) std::copy_n(ring.data() + size_t(b) * 2, size_t(bn) * 2, lr.data() + size_t(an) * 2); audio.finishedRead(q.n); return true;
}

// ---- Gleichlauf
static constexpr int Phases = 512;
void Follower::kernel(double sr)
{
    if (exactlyEqual(tableFor, sr)) return; tableFor = sr; const double c = 0.96 * jmin(1.0, Rate / sr); half = int(std::ceil(32 * jmax(1.0, sr / Rate))); const int taps = half * 2; table.assign(size_t(Phases + 1) * (size_t) taps, 0);
    const auto bessel = [](double x) { double s = 1, t = 1; for (int i = 1; i < 40; ++i) { t *= x * x / (4.0 * i * i); s += t; } return s; }; const double b0 = bessel(9);
    for (int q = 0; q <= Phases; ++q) { double sum = 0; auto* h = table.data() + size_t(q) * (size_t) taps; for (int j = 0; j < taps; ++j) { const double x = j - (half - 1) - double(q) / Phases, w = x / half, y = MathConstants<double>::pi * x * c; const double v = std::abs(w) >= 1 ? 0 : (std::abs(y) < 1e-9 ? 1 : std::sin(y) / y) * bessel(9 * std::sqrt(1 - w * w)) / b0; h[j] = float(v); sum += v; } for (int j = 0; j < taps; ++j) h[j] = float(h[j] / sum); }
}
void Follower::start(double t, double sr, int64 sh, int64 sn)
{
    // Neuer Abschnitt nach Start, Aussetzer oder Geraetewechsel. Die Nullen davor trennen ihn vom alten.
    ++segments; if (! live || ! exactlyEqual(nominal, sr)) { kernel(sr); nominal = sr; per = 1 / sr; age = 0; } hist.insert(hist.end(), size_t(half) * 4, 0.0f); latched = sh; latchedNow = sn; next = t; live = true; timed = false; fade = jmax(1, int(sr * 0.003)); faded = 0;
}
void Follower::feed(const Tap::Block& b, const float* lr, int64 sh, int64 sn)
{
    if (! haveBase) { base = b.now; haveBase = true; } const bool host = b.host > 0; const double len = b.n / b.sr; bool fresh = ! live || ! exactlyEqual(b.sr, nominal) || (lastNow > 0 && double(b.now - lastNow) * 1e-9 > 0.25 + 2 * len); lastNow = b.now;
    double e = 0; if (! fresh) { if (host) { e = sec(b.host + latched) - next; fresh = std::abs(e) > 0.003 && timed; if (! timed && std::abs(e) > 0.003) fresh = true; timed = true; } else if (! timed) { e = sec(b.now + latchedNow) - next; fresh = std::abs(e) > 0.06; } }
    if (fresh) { start(sec(host ? b.host + sh : b.now + sn), b.sr, sh, sn); timed = host; e = 0; }
    // Regelschleife zweiter Ordnung: folgt der mittleren Geschwindigkeit, einzelne ungenaue Zeitstempel hoert man nicht
    const double w = jmin(0.3, MathConstants<double>::twoPi * jlimit(0.05, 2.0, 1 / (age + 0.25)) * len), corr = jlimit(-0.02 * len, 0.02 * len, MathConstants<double>::sqrt2 * w * e); const Piece q { next, next + b.n * per + corr, first + int64(hist.size() / 2), b.n }; next = q.t1; per = jlimit(0.995 / nominal, 1.005 / nominal, per + w * w * e / b.n); age += len; pieces.push_back(q);
    const size_t at = hist.size(); hist.insert(hist.end(), lr, lr + size_t(b.n) * 2); for (int i = 0; i < b.n && faded < fade; ++i, ++faded) for (size_t c = 0; c < 2; ++c) hist[at + size_t(i) * 2 + c] *= float(faded) / float(fade);
    if (! going) while (pieces.size() > 1 && pieces.front().t1 < next - 1.5) pieces.pop_front();
    if (const auto keep = pieces.front().i - half - first; keep > 48000) { hist.erase(hist.begin(), hist.begin() + keep * 2); first += keep; }
}
void Follower::anchor(int64 ns, int64 sh, int64 sn)
{
    if (! haveBase) { base = ns; haveBase = true; } if (live) { const double d = double(timed ? sh - latched : sn - latchedNow) * 1e-9; next += d; for (auto& q : pieces) { q.t0 += d; q.t1 += d; } latched = sh; latchedNow = sn; }
    origin = sec(ns); k = 0; segments = 0; going = true; last[0] = last[1] = 0;
}
void Follower::quiet(std::vector<float>& o) { for (auto& x : last) { x = std::abs(x) < 1e-5f ? 0.0f : x * 0.97f; o.push_back(x); } ++k; }
void Follower::render(std::vector<float>& o, int64 limit)
{
    const int taps = half * 2; for (; k < limit;)
    {
        const double t = origin + double(k) / Rate; while (! pieces.empty() && pieces.front().t1 <= t) pieces.pop_front(); if (pieces.empty()) return; const auto& q = pieces.front(); if (t < q.t0) { quiet(o); continue; }
        const double x = double(q.i - first) + (t - q.t0) / (q.t1 - q.t0) * q.n; const auto i = (int64) std::floor(x); if (i + half + 1 > int64(hist.size() / 2)) return; const double ph = (x - double(i)) * Phases; const int a = jmin(Phases - 1, int(ph)); const float f = float(ph - a); const auto *h = table.data() + size_t(a) * (size_t) taps, *g = h + taps;
        double l = 0, r = 0; const int64 s = i - (half - 1); for (int j = 0; j < taps; ++j) if (s + j >= 0) { const float c = h[j] + f * (g[j] - h[j]); l += c * hist[size_t(s + j) * 2]; r += c * hist[size_t(s + j) * 2 + 1]; }
        last[0] = jlimit(-1.0f, 1.0f, float(l)); last[1] = jlimit(-1.0f, 1.0f, float(r)); o.push_back(last[0]); o.push_back(last[1]); ++k;
    }
}
void Follower::silence(std::vector<float>& o, int64 until) { while (k < until) quiet(o); }

// ---- Aufnahme
Recorder::Recorder(GlutkernProcessor& o) : Thread("Glutkern Video"), p(o) { offsetMs = jlimit(-300, 300, settings::get("video_versatz", "0").getIntValue()); cameraId = settings::get("video_kamera"); }
Recorder::~Recorder() { *alive = false; shut(); }
File Recorder::folder() { return library::root().getChildFile("Videos"); }
std::vector<kamera::Geraet> Recorder::cameras() const { auto* s = kamera::system(); return s ? s->geraete() : std::vector<kamera::Geraet>(); }
void Recorder::setOffset(int ms) { offsetMs = jlimit(-300, 300, ms); settings::set("video_versatz", String(offsetMs.load())); }
void Recorder::reread() { if (recording()) return; offsetMs = jlimit(-300, 300, settings::get("video_versatz", "0").getIntValue()); if (const auto id = settings::get("video_kamera"); id != cameraId) { cameraId = id; if (opened) { trouble = None; startCamera(); } } }      // nach dem Zurueckholen einer Sicherung
void Recorder::fail(Problem q, const String& s) { { const std::lock_guard<std::mutex> l(m); why = s; } trouble = q; }

void Recorder::open()
{
    if (opened || kamera::system() == nullptr) return; opened = true; trouble = None; wantStart = wantStop = false; { const std::lock_guard<std::mutex> l(m); done = File(); why.clear(); } length = 0; ticks = 0; routes(); tap.arm(true); startThread(); startCamera();
}
void Recorder::startCamera()
{
    auto* s = kamera::system(); if (! opened || ! s) return; cam.reset(); { const std::lock_guard<std::mutex> l(m); preview = {}; queue.clear(); } serial = 0; gone = false;
    switch (s->freigabe())
    {
        case kamera::Freigabe::Offen: if (! waiting.exchange(true)) s->fragen([this, a = alive] { MessageManager::callAsync([this, a] { if (*a) { waiting = false; startCamera(); } }); }); return;
        case kamera::Freigabe::Nein: fail(Denied); return; case kamera::Freigabe::Gesperrt: fail(Restricted); return; case kamera::Freigabe::Ja: break;
    }
    if (trouble != None && ! recording()) trouble = None; cam = s->oeffnen(cameraId.toStdString(), *this); if (! cam) fail(NoCamera);
}
void Recorder::shut()
{
    if (! opened) return; opened = false; wantStart = false; cam.reset(); tap.arm(state != Idle);      // die Kamera ist sofort aus, der Ton laeuft bis zum letzten Bild weiter
    signalThreadShouldExit(); notify(); waitForThreadToExit(-1); tap.arm(false); const std::lock_guard<std::mutex> l(m); preview = {}; queue.clear(); serial = 0;
}
void Recorder::choose(const String& id) { if (recording()) return; cameraId = id; settings::set("video_kamera", id); trouble = None; startCamera(); }
void Recorder::record()
{
    if (! opened || recording() || cam == nullptr || serial == 0) return; trouble = None; { const std::lock_guard<std::mutex> l(m); title = p.presetName; done = File(); why.clear(); } routes(); wantStop = false; length = 0; wantStart = true; notify();
}
void Recorder::tick()
{
    if (! opened) return; if (++ticks % 15 == 0) routes(); if (gone && ! recording() && cam) { cam.reset(); const std::lock_guard<std::mutex> l(m); preview = {}; serial = 0; }
    if (ticks % 30 == 0 && ! cam && ! waiting) { auto* s = kamera::system(); const auto f = s->freigabe(); bool there = false; for (auto& c : s->geraete()) there = there || trouble != CameraLost || cameraId.isEmpty() || String(c.id) == cameraId; if ((trouble == Denied && f == kamera::Freigabe::Ja) || ((trouble == NoCamera || trouble == CameraLost) && there)) { const auto old = trouble.load(); startCamera(); if (old == CameraLost && saved() != File()) trouble = old; } }      // wieder angesteckt oder in den Systemeinstellungen erlaubt
}
// Wie weit liegt der Anschlag vor dem Zeitstempel des Blocks? Der Stempel meint bei JUCE das erste Sample am Ausgang, bei getrennten Geraeten das erste am Eingang.
void Recorder::routes()
{
   #if JucePlugin_Build_Standalone
    auto* h = StandalonePluginHolder::getInstance(); auto* d = h ? h->deviceManager.getCurrentAudioDevice() : nullptr; if (d == nullptr || d->getCurrentSampleRate() <= 0) return; const auto s = h->deviceManager.getAudioDeviceSetup(); const double sr = d->getCurrentSampleRate(), chain = p.getLatencySamples() / sr; auto* k = kamera::system();
    const bool in = s.inputDeviceName.isNotEmpty(), apart = in && s.outputDeviceName.isNotEmpty() && s.inputDeviceName != s.outputDeviceName; const double inAll = in ? d->getInputLatencyInSamples() / sr : 0, outAll = d->getOutputLatencyInSamples() / sr;
    const double before = apart ? k->wandler(s.inputDeviceName.toStdString(), true) : inAll + jmax(0.0, outAll - k->wandler(s.outputDeviceName.toStdString(), false));
    shiftHost = -int64((before + chain) * 1e9); shiftNow = -int64((inAll + chain) * 1e9);
   #endif
}

// Kamera-Thread
void Recorder::bild(kamera::Bild b, int64_t ns)
{
    const int w = b.width(), h = b.height(); if (w < 2 || h < 2) return; const auto copy = b; const int pw = jmin(960, w), ph = jmax(1, roundToInt(double(pw) * h / w)); Image i(Image::ARGB, pw, ph, false, SoftwareImageType()); { Image::BitmapData d(i, Image::BitmapData::writeOnly); if (! kamera::system()->verkleinern(b, d.data, pw, ph, d.lineStride)) i = {}; }
    { const std::lock_guard<std::mutex> l(m); if (i.isValid()) preview = i; if (state == Armed || state == Rolling || state == Stopping || wantStart) { queue.emplace_back(std::move(b), ns); if (queue.size() > 8) { queue.pop_front(); if (state == Rolling) ++skipped; } } else queue.clear(); } ++serial; notify(); { const std::lock_guard<std::mutex> l(gm); if (guest) guest->bild(copy, ns); }      // mehr haelt die Kamera nicht vor
}
void Recorder::verloren(const std::string& s) { { const std::lock_guard<std::mutex> l(m); why = String::fromUTF8(s.c_str()); } trouble = CameraLost; gone = true; notify(); }

// Schreib-Thread
void Recorder::run()
{
    Tap::Block b; while (tap.pull(b, block)) {} follow = Follower(); state = Idle; out.reset();
    for (;;) { const bool leaving = threadShouldExit(); takeAudio(); if (wantStart && state == Idle && ! leaving) begin(); if (state != Idle) roll(leaving); if (leaving && state == Idle) return; wait(4); }
}
void Recorder::takeAudio() { Tap::Block b; while (tap.pull(b, block)) { follow.feed(b, block.data(), shiftHost, shiftNow); heardAt = clock(); if (state == Rolling || state == Stopping) sound(); } ppm = follow.drift(); }
void Recorder::begin()
{
    folder().createDirectory(); if (const auto free = folder().getBytesFreeOnVolume(); free < needToStart) { fail(DiskFull); wantStart = false; return; }
    { const std::lock_guard<std::mutex> l(m); queue.clear(); } askAt = picAt = clock(); stopAt = zero = lastPic = 0; written = 0; skipped = 0; picsDone = false; pend.clear(); pendAt = 0; state = Armed; wantStart = false;
}
bool Recorder::create(int w, int h)
{
    String t; { const std::lock_guard<std::mutex> l(m); t = File::createLegalFileName(title).substring(0, 80).trim(); } if (t.isEmpty()) t = "Glutkern"; const auto name = t + " " + Time::getCurrentTime().formatted("%Y-%m-%d %H.%M.%S"); File f; for (int i = 1; f == File() || f.exists(); ++i) f = folder().getChildFile(name + (i > 1 ? " " + String(i) : String()) + ".mp4");
    std::string e; out = kamera::system()->datei(f.getFullPathName().toStdString(), w, h, e); if (! out) { fail(CannotCreate, String::fromUTF8(e.c_str())); return false; } const std::lock_guard<std::mutex> l(m); target = f; return true;
}
void Recorder::frames()
{
    for (;;)
    {
        std::pair<kamera::Bild, int64> f; { const std::lock_guard<std::mutex> l(m); if (queue.empty()) return; f = queue.front(); } const auto pop = [this, &f] { const std::lock_guard<std::mutex> l(m); if (! queue.empty() && queue.front().first.get() == f.first.get()) queue.pop_front(); }; const int64 t = f.second + int64(offsetMs) * 1000000;
        if (state == Armed) { if (t < askAt) { pop(); continue; } if (! create(f.first.width(), f.first.height())) { state = Idle; return; } zero = t; follow.anchor(zero, shiftHost, shiftNow); state = Rolling; diskTick = Time::getMillisecondCounter(); }
        if (stopAt > 0 && t >= stopAt) { picsDone = true; pop(); continue; } if (written > 0 && t <= lastPic) { pop(); continue; } if (! out->bereit(false)) return;
        if (out->video(f.first, t - zero)) { ++written; lastPic = t; } picAt = clock(); pop();
    }
}
void Recorder::sound()
{
    const auto limit = stopAt > 0 ? (stopAt - zero) * Follower::Rate / 1000000000 : std::numeric_limits<int64>::max(); follow.render(pend, limit); const auto now = clock(); if (now - heardAt > 500000000) follow.silence(pend, jmin(limit, (now - 300000000 - zero) * Follower::Rate / 1000000000));      // kein Audiogeraet: das Bild laeuft weiter
    while (! pend.empty() && out->bereit(true)) { const int n = int(jmin((size_t) 8192, pend.size() / 2)); if (! out->ton(pend.data(), n, pendAt)) break; pendAt += n; pend.erase(pend.begin(), pend.begin() + n * 2); }
}
void Recorder::roll(bool leaving)
{
    const auto now = clock(); const auto tickNow = Time::getMillisecondCounter(); frames(); if (state == Idle) return;
    if (state == Armed) { if (wantStop || leaving || gone) state = Idle; else if (now - askAt > 5000000000) { fail(NoPicture); state = Idle; } return; }
    if (state == Rolling)
    {
        const bool dry = tickNow - diskTick > 1000 && (diskTick = tickNow, folder().getBytesFreeOnVolume() < needToGo), lost = gone || (now - picAt > 3000000000 && ! leaving); if (dry) fail(DiskFull); else if (lost && ! gone) fail(NoPicture);
        if (wantStop || leaving || dry || lost || out->kaputt()) { stopAt = lost || leaving ? lastPic + 33333333 : jmax(lastPic + 1000000, now); stopTick = tickNow; picsDone = picsDone || lost || leaving; state = Stopping; }
    }
    sound(); length = double(stopAt > 0 ? stopAt - zero : jmax(lastPic, now) - zero) * 1e-9; if (state != Stopping) return;
    const auto since = tickNow - stopTick; const auto need = (stopAt - zero) * Follower::Rate / 1000000000; if (since > 700 && follow.made() < need) { follow.silence(pend, need); sound(); }
    if (out->kaputt() || since > 5000 || ((picsDone || since > 300) && follow.made() >= need && pend.empty())) finish();
}
void Recorder::finish()
{
    frames(); const bool ok = written > 0 && out->fertig(stopAt - zero); const auto e = String::fromUTF8(out->fehler().c_str()); out.reset(); follow.end(); File f; { const std::lock_guard<std::mutex> l(m); f = target; target = File(); queue.clear(); if (f.existsAsFile() && written > 0) done = f; }
    if (written == 0) f.deleteFile(); if (! ok && trouble == None) fail(folder().getBytesFreeOnVolume() < needToGo ? DiskFull : WriteFailed, e); wantStop = false; state = Idle;
}
} // namespace video
