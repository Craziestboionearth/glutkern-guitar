// Sichert den Loop als WAV und laedt ihn wieder. Alle Dateiarbeit laeuft in einem eigenen Thread, nie im Audio-Thread.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Looper.h"
#include "Platte.h"
#include <stdio.h>

class LoopFiles
{
public:
    enum Note { Nothing, Saved, SaveFailed, LoadFailed, TooLong };
    explicit LoopFiles(gk::Looper& l) : looper(l) {}
    ~LoopFiles() { pool.removeAllJobs(true, 10000); }

    std::atomic<bool> busy { false }, any { false }; std::atomic<int> fails { 0 }, note { Nothing }, notes { 0 };   // any: im Ordner liegt mindestens ein Loop. notes zaehlt Meldungen
    bool saved() const { return looper.state != gk::Looper::Empty && looper.content == savedAt; }
    juce::String lastName() const { const juce::ScopedLock l(nameLock); return name; }

    static juce::Array<juce::File> list(const juce::File& dir) { auto f = dir.findChildFiles(juce::File::findFiles, false, "*.wav;*.aif;*.aiff"); std::sort(f.begin(), f.end(), [](const juce::File& a, const juce::File& b) { const auto x = a.getLastModificationTime(), y = b.getLastModificationTime(); return x != y ? x > y : a.getFileName() > b.getFileName(); }); return f; }
    static juce::File newest(const juce::File& dir) { const auto f = list(dir); return f.isEmpty() ? juce::File() : f[0]; }
    void scan(const juce::File& dir) { pool.addJob([this, dir] { any = ! list(dir).isEmpty(); }); }
    void clean() { if (looper.outgoing.load() != nullptr) { const juce::ScopedLock l(looper.memory); delete looper.outgoing.exchange(nullptr); } }   // nie im Audio-Thread

    bool save(const juce::File& dir)
    {
        const int s = looper.state; if ((s != gk::Looper::Playing && s != gk::Looper::Stopped) || saved() || busy.exchange(true)) return false;
        pool.addJob([this, dir] { const bool ok = write(dir); if (ok) any = true; tell(ok ? Saved : SaveFailed); busy = false; }); return true;
    }
    bool load(const juce::File& f)
    {
        if (f == juce::File() || looper.state == gk::Looper::Recording || busy.exchange(true)) return false;
        pool.addJob([this, f] { read(f); busy = false; }); return true;
    }
    bool wait(int ms = 5000) const { for (int i = 0; i < ms && busy; i += 2) juce::Thread::sleep(2); return ! busy; }     // nur fuer Tests

private:
    static bool stopping() { auto* j = juce::ThreadPoolJob::getCurrentThreadPoolJob(); return j != nullptr && j->shouldExit(); }
    void tell(int n) { note = n; if (n != Saved) ++fails; ++notes; }

    // Kopiert den Loop, waehrend er spielt. Schreibt der Audio-Thread gerade hinein, gilt die Kopie nicht und wird wiederholt.
    bool copy(juce::AudioBuffer<float>& b, double& sr, juce::uint32& content)
    {
        while (! stopping())
        {
            if (looper.state == gk::Looper::Empty) return false;
            if (const auto e = looper.edits.load(); (e & 1) == 0)
            {
                const juce::ScopedLock l(looper.memory); const int n = looper.lenA; if (n <= 0) return false; sr = looper.sr; content = looper.content; b.setSize(2, n); for (int c = 0; c < 2; ++c) b.copyFrom(c, 0, looper.buf[c].get(), n);
                std::atomic_thread_fence(std::memory_order_seq_cst); if (looper.edits == e) return true;
            }
            juce::Thread::sleep(5);
        }
        return false;
    }
    bool write(const juce::File& dir)
    {
        juce::AudioBuffer<float> b; double sr = 0; juce::uint32 content = 0; if (! copy(b, sr, content) || ! dir.createDirectory()) return false;
        const auto part = dir.getChildFile("." + juce::Uuid().toString() + ".teil"); bool ok = false;
        { std::unique_ptr<juce::OutputStream> o = part.createOutputStream(); if (o != nullptr) { juce::WavAudioFormat f; const auto how = juce::AudioFormatWriterOptions().withSampleRate(sr).withNumChannels(2).withBitsPerSample(32).withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint); if (auto w = f.createWriterFor(o, how)) ok = w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()) && w->flush(); } }   // 32 Bit Gleitkomma: Sichern und Laden aendert kein Sample
        const auto base = "Loop " + juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S"); juce::File to;
        // RENAME_EXCL: vorhandene Dateien bleiben, auch wenn App und DAW gleichzeitig sichern
        for (int k = 1; ok; ++k) { to = dir.getChildFile(base + (k > 1 ? " (" + juce::String(k) + ")" : juce::String()) + ".wav"); const int e = platte::umbenennen(part, to); if (e == 0) break; if (e != EEXIST || k > 999) ok = false; }
        if (! ok) { part.deleteFile(); return false; } { const juce::ScopedLock l(nameLock); name = to.getFileNameWithoutExtension(); } savedAt = content; return true;
    }
    void read(const juce::File& f)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(f)); const double sr = looper.sr; if (r == nullptr || r->lengthInSamples <= 0 || r->sampleRate <= 0 || sr <= 0) { tell(LoadFailed); return; }
        if (double(r->lengthInSamples) / r->sampleRate > gk::Looper::MaxSecs + 0.001) { tell(TooLong); return; }
        const int n = int(r->lengthInSamples); juce::AudioBuffer<float> b(2, n); if (! r->read(&b, 0, n, 0, true, true)) { tell(LoadFailed); return; } if (r->numChannels == 1) b.copyFrom(1, 0, b, 0, 0, n);
        const int cap = int(sr * gk::Looper::MaxSecs), len = juce::jmin(cap, juce::roundToInt(n * sr / r->sampleRate)); if (len < int(sr * 0.05)) { tell(LoadFailed); return; }
        auto t = std::make_unique<gk::Looper::Take>(); t->len = len; t->sr = sr;
        for (int c = 0; c < 2; ++c)
        {
            t->ch[c].calloc(cap); const float* x = b.getReadPointer(c); if (n == len) { std::copy(x, x + n, t->ch[c].get()); continue; }
            // Andere Abtastrate: im Kreis umrechnen, damit die Naht heil bleibt
            const double ratio = double(n) / len; const int pad = 400; std::vector<float> in((size_t) (n + 4 * pad)), out((size_t) (len + int(3 * pad / ratio))); for (int i = 0; i < (int) in.size(); ++i) in[(size_t) i] = x[(((i - pad) % n) + n) % n];
            juce::WindowedSincInterpolator q; q.process(ratio, in.data(), out.data(), (int) out.size()); const int skip = juce::roundToInt((pad + juce::WindowedSincInterpolator::getBaseLatency()) / ratio); for (int i = 0; i < len && i + skip < (int) out.size(); ++i) t->ch[c][i] = out[(size_t) (i + skip)];
        }
        const auto before = looper.content.load(); delete looper.incoming.exchange(t.release());
        for (int i = 0; i < 400 && looper.incoming.load() != nullptr && ! stopping(); ++i) juce::Thread::sleep(5); for (int i = 0; i < 200 && looper.incoming.load() == nullptr && looper.content == before && ! stopping(); ++i) juce::Thread::sleep(1);      // uebernommen ist er einen Augenblick, bevor der Zaehler steigt
        if (looper.incoming.load() == nullptr && looper.content != before) savedAt = looper.content.load(); { const juce::ScopedLock l(nameLock); name = f.getFileNameWithoutExtension(); }
    }

    gk::Looper& looper; std::atomic<juce::uint32> savedAt { 0xffffffffu }; mutable juce::CriticalSection nameLock; juce::String name; juce::ThreadPool pool { 1 };
};
