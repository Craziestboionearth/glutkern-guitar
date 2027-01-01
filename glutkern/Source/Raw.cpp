#include "Raw.h"
#include "PluginProcessor.h"
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
using namespace juce;
using namespace gk;

namespace raw
{
// ---- WAV-Datei
static bool writeAll(int fd, const void* d, size_t n, int64 at, int64& written, int& err)
{
    auto* c = static_cast<const char*>(d); written = 0;
    while (n > 0) { const auto k = ::pwrite(fd, c, n, at); if (k < 0 && errno == EINTR) continue; if (k <= 0) { err = k < 0 ? errno : EIO; return false; } c += k; at += k; written += k; n -= (size_t) k; }
    return true;
}
bool WavFile::create(const File& f, int channels, int rate)
{
    close(); err = 0; bytes = 0; chans = channels; sr = rate; fd = ::open(f.getFullPathName().toRawUTF8(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0644);   // O_EXCL: zwei Instanzen bekommen nie dieselbe Datei
    if (fd < 0) { err = errno; return false; }
    ::flock(fd, LOCK_EX | LOCK_NB); if (writeHead()) return true; const int e = err; close(); ::unlink(f.getFullPathName().toRawUTF8()); err = e; return false;
}
bool WavFile::writeHead()
{
    char h[HeadSize] {}; const bool big = bytes + HeadSize > 0xfffffff0LL; const auto tag = [&](int at, const char* t) { std::memcpy(h + at, t, 4); }; const auto u16 = [&](int at, int v) { const auto x = ByteOrder::swapIfBigEndian((uint16) v); std::memcpy(h + at, &x, 2); }; const auto u32 = [&](int at, int64 v) { const auto x = ByteOrder::swapIfBigEndian((uint32) v); std::memcpy(h + at, &x, 4); }; const auto u64 = [&](int at, int64 v) { const auto x = ByteOrder::swapIfBigEndian((uint64) v); std::memcpy(h + at, &x, 8); };
    tag(0, big ? "RF64" : "RIFF"); u32(4, big ? 0xffffffffLL : bytes + HeadSize - 8); tag(8, "WAVE"); tag(12, big ? "ds64" : "JUNK"); u32(16, 28); if (big) { u64(20, bytes + HeadSize - 8); u64(28, bytes); u64(36, frames()); }
    tag(48, "fmt "); u32(52, 18); u16(56, 3); u16(58, chans); u32(60, sr); u32(64, int64(sr) * chans * 4); u16(68, chans * 4); u16(70, 32); tag(74, "fact"); u32(78, 4); u32(82, jmin((int64) 0xffffffffLL, frames())); tag(86, "data"); u32(90, big ? 0xffffffffLL : bytes);
    int64 n; return writeAll(fd, h, HeadSize, 0, n, err);
}
bool WavFile::append(const float* d, int n)
{
    if (fd < 0) return false; int64 w = 0; const bool ok = writeAll(fd, d, size_t(n) * size_t(chans) * 4, HeadSize + bytes, w, err); bytes += w - w % (4 * chans); const int e = err; const bool head = writeHead(); if (! ok) { err = e; (void) ::ftruncate(fd, HeadSize + bytes); } return ok && head;
}
bool WavFile::truncate(int64 n) { bytes = jmin(bytes, n * 4 * chans); return writeHead() && ::ftruncate(fd, HeadSize + bytes) == 0; }
void WavFile::sync() { if (fd >= 0) ::fsync(fd); }
void WavFile::close() { if (fd >= 0) { ::fsync(fd); ::close(fd); fd = -1; } }

bool isBeingRecorded(const File& f)
{
    const int d = ::open(f.getFullPathName().toRawUTF8(), O_RDONLY | O_CLOEXEC); if (d < 0) return false; const bool held = ::flock(d, LOCK_SH | LOCK_NB) != 0 && errno == EWOULDBLOCK; ::close(d); return held;
}
// Umbenennen, ohne je etwas zu ueberschreiben
static int moveNew(const File& a, const File& b)
{
    const auto x = a.getFullPathName(), y = b.getFullPathName(); if (::renamex_np(x.toRawUTF8(), y.toRawUTF8(), RENAME_EXCL) == 0) return 0; if (errno != ENOTSUP && errno != EINVAL) return errno;
    if (b.exists()) return EEXIST; return ::rename(x.toRawUTF8(), y.toRawUTF8()) == 0 ? 0 : errno;    // Laufwerke ohne diese Funktion, etwa exFAT
}
static std::unique_ptr<AudioFormatReader> readerFor(const File& f) { AudioFormatManager m; m.registerBasicFormats(); return std::unique_ptr<AudioFormatReader>(m.createReaderFor(f)); }

// ---- Take lesen
bool TakeSource::open(const File& f, double outRate) { return open(readerFor(f), outRate); }
bool TakeSource::open(std::unique_ptr<AudioFormatReader> r, double outRate)
{
    in = std::move(r); outLen = 0; if (! in || in->sampleRate <= 0 || in->numChannels < 1 || in->lengthInSamples < 1 || outRate <= 0) { in.reset(); return false; }
    step = in->sampleRate / outRate; edge = jmax(1, int(outRate * EdgeSeconds)); if (std::abs(step - 1) < 1e-9) { step = 1; taps = 0; outLen = in->lengthInSamples; return true; }
    // Sinc mit Kaiser-Fenster; beim Herunterrechnen entsprechend laenger und tiefer begrenzt
    outLen = jmax((int64) 1, (int64) std::floor(double(in->lengthInSamples) / step)); const double c = 0.95 * jmin(1.0, 1 / step); const int half = int(std::ceil(64 * jmax(1.0, step))); taps = half * 2; table.resize(size_t(Phases + 1) * (size_t) taps);
    const auto bessel = [](double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= x * x / (4.0 * k * k); s += t; } return s; }; const double b0 = bessel(9);
    for (int q = 0; q <= Phases; ++q) { auto* w = &table[size_t(q) * (size_t) taps]; double sum = 0; for (int t = 0; t < taps; ++t) { const double x = t - (half - 1) - double(q) / Phases, y = MathConstants<double>::pi * x * c, z = x / half, v = std::abs(z) >= 1 ? 0 : (std::abs(y) < 1e-9 ? 1 : std::sin(y) / y) * bessel(9 * std::sqrt(1 - z * z)) / b0; w[t] = float(v); sum += v; } for (int t = 0; t < taps; ++t) w[t] = float(w[t] / sum); }
    return true;
}
bool TakeSource::read(int64 pos, float* d, int n)
{
    if (! in) { FloatVectorOperations::clear(d, n); return false; } const auto first = (int64) std::floor(double(pos) * step), end = (int64) std::floor(double(pos + n - 1) * step); const int half = taps / 2; const int64 from = taps ? first - (half - 1) : first; const int count = int(end - first) + (taps ? taps : 1), ch = jmin(2, (int) in->numChannels);
    buf.setSize(ch, count, false, false, true); buf.clear(); const int64 a = jlimit((int64) 0, in->lengthInSamples, from), b = jlimit(a, in->lengthInSamples, from + count); const bool ok = b <= a || in->read(&buf, int(a - from), int(b - a), a, true, true);
    mono.resize((size_t) count); const float* x = buf.getReadPointer(0); if (ch == 2) { const float* y = buf.getReadPointer(1); for (int i = 0; i < count; ++i) mono[(size_t) i] = 0.5f * (x[i] + y[i]); } else std::copy(x, x + count, mono.begin());
    for (int i = 0; i < n; ++i)
    {
        const int64 at = pos + i; if (at < 0 || at >= outLen) { d[i] = 0; continue; } float v;
        if (! taps) v = mono[(size_t) i]; else { const double q = double(at) * step, fl = std::floor(q); const double f = (q - fl) * Phases; const int ph = jmin(Phases - 1, int(f)); const float g = float(f - ph); const float* s = &mono[size_t((int64) fl - first)]; const float* w0 = &table[size_t(ph) * (size_t) taps]; const float* w1 = w0 + taps; float y = 0; for (int t = 0; t < taps; ++t) y += s[t] * (w0[t] + g * (w1[t] - w0[t])); v = y; }
        const int64 e = jmin(at, outLen - 1 - at); d[i] = e < edge ? v * float(e + 1) / float(edge + 1) : v;
    }
    return ok;
}

// ---- Aufnahme
bool Recorder::start(const File& folder, int channels, double r, std::unique_ptr<XmlElement> n)
{
    if (armed || r <= 0 || ! waitForThreadToExit(3000)) return false; while (inside) Thread::yield();
    chans = jlimit(1, 2, channels); rate = r; const int cap = jmax(32768, int(r * bufferSeconds)); ring.resize(size_t(cap) * (size_t) chans); chunk.assign(size_t(8192) * (size_t) chans, 0.0f); fifo.setTotalSize(cap); gapFifo.reset();
    pushed = gapLen = taken = 0; total = lost = saved = 0; top = 0; trouble = None; finishing = false; dir = folder; note = std::move(n); { const ScopedLock l(lock); target = File(); }
    armed = true; if (startThread(Priority::normal)) return true; armed = false; trouble = CannotCreate; return false;      // die Datei legt der Hintergrund-Thread an, bis dahin puffert der Ring
}
void Recorder::stop() { armed = false; while (inside) Thread::yield(); finishing = true; notify(); }
void Recorder::capture(const float* l, const float* r, int channel, int n) noexcept
{
    inside = true;
    if (armed && n > 0)
    {
        const auto clean = [](float x) { return std::isfinite(x) ? x : 0.0f; }; int a, na, b, nb; bool room = fifo.getFreeSpace() >= n;
        if (room && gapLen > 0) { gapFifo.prepareToWrite(1, a, na, b, nb); room = na > 0; if (room) { gaps[a] = { pushed, gapLen }; gapFifo.finishedWrite(1); gapLen = 0; } }
        if (! room) { gapLen += n; lost += n; }                 // Luecke merken: der Schreiber fuellt sie mit Stille, der Take bleibt im Takt
        else
        {
            float pk = top; fifo.prepareToWrite(n, a, na, b, nb); int i = 0; for (auto [s, c] : { std::pair<int, int> { a, na }, { b, nb } }) for (int k = 0; k < c; ++k, ++i)
            {
                float* o = ring.data() + size_t(s + k) * (size_t) chans; if (chans == 2) { o[0] = clean(l[i]); o[1] = clean(r != nullptr ? r[i] : l[i]); pk = jmax(pk, std::abs(o[0]), std::abs(o[1])); } else { o[0] = clean(channel == 2 && r != nullptr ? 0.5f * (l[i] + r[i]) : channel == 1 && r != nullptr ? r[i] : l[i]); pk = jmax(pk, std::abs(o[0])); }
            }
            fifo.finishedWrite(n); pushed += n; top = pk;
        }
        total += n;
    }
    inside = false;
}
bool Recorder::drain(WavFile& w)
{
    const auto silence = [&](int64 n) { std::fill(chunk.begin(), chunk.end(), 0.0f); for (int k; n > 0; n -= k) { k = int(jmin(n, (int64) 8192)); if (! w.append(chunk.data(), k)) return false; saved = w.frames(); } return true; };
    for (;;)
    {
        int64 ready = fifo.getNumReady(); int a, na, b, nb; gapFifo.prepareToRead(1, a, na, b, nb);      // Reihenfolge wichtig: eine Luecke ist immer vor dem Ton danach sichtbar
        if (na > 0) { if (gaps[a].at == taken) { if (! silence(gaps[a].len)) return false; gapFifo.finishedRead(1); continue; } ready = jmin(ready, gaps[a].at - taken); }
        if (ready <= 0) break; fifo.prepareToRead(int(jmin(ready, (int64) 32768)), a, na, b, nb); const bool ok = w.append(ring.data() + size_t(a) * (size_t) chans, na) && (nb == 0 || w.append(ring.data() + size_t(b) * (size_t) chans, nb)); saved = w.frames(); if (! ok) return false; fifo.finishedRead(na + nb); taken += na + nb;
    }
    return true;
}
void Recorder::run()
{
    WavFile w; File f; dir.createDirectory(); const auto base = "Raw " + Time::getCurrentTime().formatted("%Y-%m-%d %H.%M.%S"); const auto side = [&] { return f.withFileExtension("glutraw"); };
    for (int k = 1; ! w.isOpen(); ++k) { f = dir.getChildFile(base + (k > 1 ? " (" + String(k) + ")" : String()) + ".wav"); if (side().exists()) continue; if (! w.create(f, chans, roundToInt(rate)) && (w.error() != EEXIST || k > 9999)) { armed = false; trouble = CannotCreate; return; } }
    { const ScopedLock l(lock); target = f; } if (note) note->writeTo(side()); auto synced = Time::getMillisecondCounter(); bool ok = true;
    for (;;)
    {
        if (stallForTest) { Thread::sleep(2); continue; } const bool last = finishing; ok = drain(w); if (! ok || last) break;
        if (const auto t = Time::getMillisecondCounter(); t - synced > 2000) { w.sync(); synced = t; } wait(40);
    }
    if (ok && gapLen > 0) { std::fill(chunk.begin(), chunk.end(), 0.0f); for (int64 n = gapLen; ok && n > 0; n -= 8192) ok = w.append(chunk.data(), int(jmin(n, (int64) 8192))); }
    if (! ok) { armed = false; trouble = WriteFailed; } const bool nothing = w.frames() == 0; saved = w.frames(); w.close();
    if (nothing) { f.deleteFile(); side().deleteFile(); return; }                                       // nur die eben selbst angelegte, leere Datei
    if (note && (lost > 0 || ! ok)) { note->setAttribute("verloren", lostSeconds()); if (! ok) note->setAttribute("abgebrochen", 1); note->writeTo(side()); }
}

// ---- Wiedergabe
void Player::play(const File& f, double at)
{
    if (slots.empty()) slots.resize(Count); { const ScopedLock l(lock); file = f; clip.reset(); startAt = at; ++gen; } posSec = at; want = true; if (! isThreadRunning()) startThread(Priority::normal); notify();
}
void Player::play(std::shared_ptr<const Clip> c, int64 a, int64 b, double at)
{
    if (slots.empty()) slots.resize(Count); { const ScopedLock l(lock); clip.swap(c); clipA = a; clipB = b; startAt = at; ++gen; } posSec = at; want = true; if (! isThreadRunning()) startThread(Priority::normal); notify();
}
void Player::prepare(double r) { rate = r; playGen = -1; cur = nullptr; take = 0; live = 1; if (playing()) { File f; std::shared_ptr<const Clip> c; int64 a, b; { const ScopedLock l(lock); f = file; c = clip; a = clipA; b = clipB; } if (c) play(c, a, b, posSec); else play(f, posSec); } }
void Player::run()
{
    TakeSource src; int mine = -1; int64 pos = 0; bool open = false, halted = false;
    while (! threadShouldExit())
    {
        if (gen != mine) { File f; std::shared_ptr<const Clip> c; int64 a, b; double at; { const ScopedLock l(lock); f = file; c = clip; a = clipA; b = clipB; at = startAt; mine = gen; } const double r = rate; open = c ? src.open(c->reader(c, a, b), r) : src.open(f, r); if (! open) failGen = mine; pos = (int64) std::llround(at * r); if (pos < 0 || pos >= src.length()) pos = 0; halted = false; }
        if (! open || ! want || endGen == mine) { wait(500); continue; } if (halted && loop) halted = false;
        while (! halted && gen == mine && fifo.getFreeSpace() > 0 && ! threadShouldExit())
        {
            int a, na, b, nb; fifo.prepareToWrite(1, a, na, b, nb); if (na < 1) break; auto& s = slots[(size_t) a]; s.gen = mine; s.at = pos; s.n = int(jmin((int64) Len, src.length() - pos)); src.read(pos, s.x, s.n); pos += s.n; s.last = pos >= src.length(); if (s.last) { pos = 0; halted = ! loop; } fifo.finishedWrite(1);
        }
        wait(10);
    }
}
// Legt den vordersten Block des Abschnitts g bereit und wirft aeltere weg
bool Player::front(int g) noexcept
{
    while (fifo.getNumReady() > 0) { int a, na, b, nb; fifo.prepareToRead(1, a, na, b, nb); auto& s = slots[(size_t) a]; if (s.gen == g) { cur = &s; idx = 0; return true; } if (s.gen > g) return false; fifo.finishedRead(1); } return false;
}
void Player::replace(float* l, int n, bool offline) noexcept
{
    const int g = gen; bool on = want && endGen != g && failGen != g; if (! on && playGen < 0 && live >= 1) return;
    const auto ready = [&] { if (cur != nullptr && cur->gen != g && take <= 0) cur = nullptr; return cur != nullptr ? cur->gen == g : fifo.getNumReady() > 0 && take <= 0 && front(g); }; const float st = float(1 / (rate.load() * 0.005)); double at = -1; bool hole = false;
    const auto await = [&](auto&& f) { if (offline) for (int k = 0; k < 2000 && ! f() && want && failGen != g; ++k) Thread::sleep(1); return f(); };   // nur beim Offline-Rendern der DAW, nie live
    bool primed = on && playGen != g && take <= 0 && await(ready);
    for (int i = 0; i < n; ++i)
    {
        if (on && playGen != g && take <= 0) { if (! primed && playGen >= 0) primed = ready(); if (primed && live <= 0) { cur = nullptr; if (front(g)) { playGen = g; take = cur->at == 0 ? 1.0f : 0.0f; } } }   // vom Anfang an ungekuerzt, mitten im Take weich
        const bool goal = on && playGen == g; float x = 0;
        if (playGen >= 0 && (take > 0 || goal))
        {
            if (cur == nullptr && ! await([&] { return front(playGen); })) { take = 0; hole = goal; }
            else { x = cur->x[idx] * take; if (goal) at = double(cur->at + idx + 1); if (++idx >= cur->n) { const bool end = cur->last && ! loop; cur = nullptr; fifo.finishedRead(1); if (end) { if (goal) { endGen = g; on = false; } take = 0; } } }
        }
        l[i] = l[i] * live + x; const bool off = on && (playGen >= 0 || primed); live = jlimit(0.0f, 1.0f, live + (off ? -st : st)); if (take > 0 || (on && playGen == g && cur != nullptr)) take = jlimit(0.0f, 1.0f, take + (on && playGen == g ? st : -st));
        if (! on && take <= 0) { playGen = -1; cur = nullptr; }
    }
    if (at >= 0) posSec = at / rate; if (hole) ++holes;
}

// ---- Export
Exporter::Exporter() : Thread("Glutkern Raw Export") {}
Exporter::~Exporter() { signalThreadShouldExit(); waitForThreadToExit(-1); }
bool Exporter::start(std::unique_ptr<GlutkernProcessor> c, const File& take, const File& dest, double rate, int block)
{
    if (clone) return false; clone = std::move(c); in = take; out = dest; sr = rate; bl = jlimit(64, 1024, block); done = 0; factor = 0; res = None; if (startThread(Priority::normal)) return true; clone.reset(); res = CannotRead; return false;
}
void Exporter::poll() { if (clone && ! isThreadRunning()) clone.reset(); }
void Exporter::run() { res = render(); }
Exporter::Result Exporter::render()
{
    TakeSource src; if (! src.open(in, sr)) return CannotRead; auto& c = *clone; c.setNonRealtime(true); c.setRateAndBufferSizeDetails(sr, bl); c.prepareToPlay(sr, bl);
    for (int i = 0; i < 1500 && c.globalNow(GAutoLvl) > 0.5f && c.measuring() && ! threadShouldExit(); ++i) Thread::sleep(20);      // Lautheit des Sounds steht noch nicht fest
    out.getParentDirectory().createDirectory(); const File part = out.getSiblingFile("." + Uuid().toString() + ".part"); WavFile w; if (! w.create(part, 2, roundToInt(sr))) return CannotWrite;
    const auto drop = [&](Result r) { w.close(); part.deleteFile(); return r; }; const auto t0 = Time::getMillisecondCounterHiRes();
    // Kurzer stiller Vorlauf, bis alle Blenden stehen. Er wird samt Latenz weggeschnitten.
    const int64 pre = int64(std::ceil(sr * 0.1 / bl)) * bl, len = src.length(), tail = int64(sr * 30), calm = int64(sr * 2.3); int64 fed = -pre, at = -(pre + c.getLatencySamples()), loud = len; AudioBuffer<float> b(2, bl); MidiBuffer m; std::vector<float> o((size_t) bl * 2);
    for (;; fed += bl, at += bl)
    {
        if (threadShouldExit()) return drop(Cancelled); src.read(fed, b.getWritePointer(0), bl); b.copyFrom(1, 0, b, 0, 0, bl); c.processBlock(b, m); int k = 0;
        for (int i = 0; i < bl; ++i) { const int64 t = at + i; if (t < 0 || t >= len + tail) continue; const float g = float(jmin(1.0, double(len + tail - t) / (sr * 2))); const float x = b.getSample(0, i) * g, y = b.getSample(1, i) * g; if (std::abs(x) > 3e-5f || std::abs(y) > 3e-5f) loud = jmax(loud, t); o[(size_t) k++] = x; o[(size_t) k++] = y; }
        if (k > 0 && ! w.append(o.data(), k / 2)) return drop(CannotWrite); done = float(jlimit(0.0, 1.0, double(fed) / double(len))); if (at >= len + tail || at - loud > calm) break;      // laenger still als jedes Echo
    }
    if (! w.truncate(jmin(w.frames(), loud + (loud > len ? int64(sr * 0.1) : 0)))) return drop(CannotWrite); factor = double(w.frames()) / sr / jmax(1e-6, (Time::getMillisecondCounterHiRes() - t0) / 1000); w.close();
    for (int k = 1; k < 9999; ++k) { const auto to = k == 1 ? out : out.getSiblingFile(out.getFileNameWithoutExtension() + " (" + String(k) + ").wav"); const int e = moveNew(part, to); if (e == 0) { out = to; done = 1; return Ok; } if (e != EEXIST) break; } part.deleteFile(); return CannotWrite;
}

// ---- Steuerung
File Studio::defaultFolder() { return library::root().getChildFile("Raw"); }
File Studio::folder() { const auto s = settings::get("raw_ordner"); return File::isAbsolutePath(s) ? File(s) : defaultFolder(); }
void Studio::setFolder(const File& f) { settings::set("raw_ordner", f == defaultFolder() ? String() : f.getFullPathName()); }
void Studio::prepare(double r) { if (rec.recording() && std::abs(r - rate) > 0.01) stopRecord(); rate = r; player.prepare(r); past.prepare(r); }
bool Studio::startRecord()
{
    if (rate <= 0 || rec.recording()) return false; stopPlay(); say({}, false); exported = File(); startedAt = Time::getMillisecondCounter(); auto note = std::make_unique<XmlElement>("GlutkernTake"); note->setAttribute("format", 1); note->setAttribute("zeit", String(Time::currentTimeMillis())); note->setAttribute("sound", p.presetName);
    MemoryBlock mb; p.getStateInformation(mb); if (auto x = AudioProcessor::getXmlFromBinary(mb.getData(), (int) mb.getSize())) note->addChildElement(x.release()); wasBusy = true; return rec.start(folder(), p.getTotalNumInputChannels() > 1 && roundToInt(p.globalNow(GInCh)) == 2 ? 2 : 1, rate, std::move(note));
}
void Studio::stopRecord() { rec.stop(); }
bool Studio::play()
{
    if (rec.recording() || rate <= 0) return false; if (! current.existsAsFile()) { const auto t = takes(); if (t.empty()) return false; select(t[0].file); } say({}, false); exported = File(); clipOn = false; player.play(current, from); return true;      // waehrend einer Aufnahme bleibt der Eingang live
}
void Studio::stopPlay() { player.stop(); }
void Studio::seek(double s) { from = jmax(0.0, s); if (player.playing() && ! clipOn) player.play(current, from); }
double Studio::position() const { return player.playing() && ! clipOn ? player.position() : from; }
void Studio::select(const File& f) { if (f == current) return; say({}, false); exported = File(); const bool on = player.playing() && ! clipOn; current = f; from = 0; if (on) player.play(current, 0); }
bool Studio::playClip(std::shared_ptr<const Clip> c, int64 a, int64 b, double at)
{
    if (rec.recording() || rate <= 0 || c == nullptr || b <= a) return false; say({}, false); exported = File(); clipOn = true; player.play(std::move(c), a, b, at); return true;
}
void Studio::keep()
{
    show = true; if (! past.memory.on()) { say(T("Der Riff-Rückblick ist ausgeschaltet."), true); return; }
    const auto c = past.freeze(); if (c->phrases.empty()) { say(T("Noch nichts gespielt, was sich zurückholen lässt."), false); return; }
    if (c->from + c->phrases.back().b - int64(c->rate * 0.6) <= kept) { say(T("Schon gesichert, seitdem kam nichts Neues."), false); return; } kept = c->from + c->length(); saveClip(c, c->phrases.front().a, c->phrases.back().b);
}
void Studio::poll()
{
    if (const auto k = past.poll(); k.done) { ++changes; if (k.ok) { say(T("Gesichert:") + " " + k.file.getFileNameWithoutExtension(), false); if (! rec.busy() && (! player.playing() || clipOn)) { current = k.file; from = 0; } } else { kept = -1; say(T("In den Raw-Ordner lässt sich nicht schreiben."), true); } }
    exporter.poll(); const bool x = exporter.running(); if (wasExport && ! x) { const auto r = exporter.result(); say(r == Exporter::Ok ? T("Exportiert:") + " " + exporter.file().getFileNameWithoutExtension() : T(r == Exporter::Cancelled ? "Export abgebrochen" : r == Exporter::CannotRead ? "Dieser Take ist nicht lesbar." : "Export fehlgeschlagen. Ist das Laufwerk voll?"), r != Exporter::Ok && r != Exporter::Cancelled); exported = r == Exporter::Ok ? exporter.file() : File(); } wasExport = x;
    if (clipOn && ! player.playing()) clipOn = false; if (const int g = player.failures(); g > badGen) { badGen = g; say(T("Dieser Take ist nicht lesbar."), true); }
    const bool b = rec.busy(); if (wasBusy && ! b)
    {
        ++changes; if (rec.problem() == Recorder::CannotCreate) say(T("In den Raw-Ordner lässt sich nicht schreiben."), true); else if (rec.problem() == Recorder::WriteFailed) say(T("Aufnahme abgebrochen, Laufwerk voll oder getrennt. Gesichert:") + " " + String(rec.savedSeconds(), 1) + " s", true); else if (rec.lostSeconds() > 0) say(T("Lücken, Laufwerk zu langsam:") + " " + String(rec.lostSeconds(), 2) + " s", true);
         if (const auto f = rec.file(); f.existsAsFile()) { if (! player.playing() || clipOn) { current = f; from = 0; } }
    }
    wasBusy = b;
}
Take Studio::info(const File& f)
{
    const auto n = noteOf(f); const int64 key = f.getLastModificationTime().toMilliseconds() * 31 + f.getSize() * 7 + n.getLastModificationTime().toMilliseconds(); const auto it = cache.find(f.getFullPathName()); if (it != cache.end() && it->second.first == key) return it->second.second;
    Take t; t.file = f; t.name = f.getFileNameWithoutExtension(); t.date = f.getLastModificationTime(); if (const auto r = readerFor(f); r && r->sampleRate > 0) { t.rate = r->sampleRate; t.seconds = double(r->lengthInSamples) / r->sampleRate; t.channels = (int) r->numChannels; }
    if (const auto x = parseXML(n); x && x->hasTagName("GlutkernTake")) { if (const auto z = x->getStringAttribute("zeit").getLargeIntValue(); z > 0) t.date = Time(z); t.lost = x->getDoubleAttribute("verloren"); t.sound = x->getStringAttribute("sound"); t.hasSound = x->getChildByName("Glutkern") != nullptr; } cache[f.getFullPathName()] = { key, t }; return t;
}
std::vector<Take> Studio::takes()
{
    std::vector<Take> r; const auto mine = rec.busy() ? rec.file() : File(); for (const auto& f : folder().findChildFiles(File::findFiles | File::ignoreHiddenFiles, false, "*.wav;*.aif;*.aiff;*.flac")) if (f != mine) r.push_back(info(f));
    std::sort(r.begin(), r.end(), [](auto& a, auto& b) { return a.date != b.date ? a.date > b.date : a.name.compareNatural(b.name) > 0; }); return r;
}
Studio::Outcome Studio::rename(const File& f, const String& name)
{
    const auto n = File::createLegalFileName(name.trim()); if (n.isEmpty()) return Failed; const auto to = f.getSiblingFile(n + f.getFileExtension()); if (to.getFullPathName() == f.getFullPathName()) return Done; if (isBeingRecorded(f)) return InUse;
    const bool letters = to == f; if (! letters && (to.exists() || noteOf(to).exists())) return NameTaken; if (current == f) stopPlay();
    const int e = letters ? (f.moveFileTo(to) ? 0 : EIO) : moveNew(f, to); if (e != 0) return e == EEXIST ? NameTaken : Failed; if (const auto s = noteOf(f); s.existsAsFile()) { if (letters) s.moveFileTo(noteOf(to)); else moveNew(s, noteOf(to)); } if (current == f) current = to; ++changes; return Done;
}
Studio::Outcome Studio::remove(const File& f)
{
    if (isBeingRecorded(f)) return InUse; if (current == f) stopPlay(); if (! toTrash(f)) return Failed; if (const auto s = noteOf(f); s.existsAsFile()) toTrash(s); if (current == f) { current = File(); from = 0; } ++changes; return Done;
}
bool Studio::restoreSound(const File& f)
{
    const auto x = parseXML(noteOf(f)); const auto* s = x ? x->getChildByName("Glutkern") : nullptr; if (s == nullptr) return false; p.restoreTake(ValueTree::fromXml(*s)); restoredName = p.presetName; return true;
}
bool Studio::exportTake(const File& f)
{
    if (exporter.running() || rate <= 0 || ! f.existsAsFile()) return false; say({}, false); exported = File(); wasExport = true; auto c = std::make_unique<GlutkernProcessor>(true); MemoryBlock mb; p.getStateInformation(mb); c->setStateInformation(mb.getData(), (int) mb.getSize());
    c->setGlobal(GInCh, 0); c->setGlobal(GHostSync, 0); c->setGlobal(GTempo, float(p.tempoFromHost() ? p.tempo() : p.globalNow(GTempo))); for (int b = 0; b < Denoise::B; ++b) c->engine.denoise.noise[b] = p.engine.denoise.noise[b];      // der Rauschfilter hat dein Grundrauschen schon gelernt
    const auto name = File::createLegalFileName(f.getFileNameWithoutExtension() + " - " + (p.presetName.isEmpty() ? T("Neuer Sound") : p.presetName)); return exporter.start(std::move(c), f, folder().getChildFile("Export").getChildFile(name + ".wav"), rate, p.getBlockSize());
}
} // namespace raw

// Holt den Sound zurueck, mit dem ein Take aufgenommen wurde. Das Preset auf der Platte bleibt unberuehrt, Rueckgaengig fuehrt zurueck.
void GlutkernProcessor::restoreTake(const ValueTree& t)
{
    stopHearing(); remember(); stash.clear(); const auto q = Patch::fromTree(t); const auto g = t.getChildWithName("Global");
    for (int i : { (int) GInGain, (int) GQuality, (int) GAutoLvl, (int) GMorph, (int) GMorphTo, (int) GTempo, (int) GGate, (int) GGateThr, (int) GGateRel, (int) GDenoise, (int) GTranspose }) if (g.hasProperty(globalId(i))) put(pg[i], g[globalId(i)]);
    recallGuitar(g); notes = 0; presetFile = File(); presetName = q.name; apply(q, false); dirty = true;
}
