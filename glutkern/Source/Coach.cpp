#include "Coach.h"
#include "PluginProcessor.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif
using namespace juce;

namespace coach
{
// ---- Anschlaege
void Ear::prepare(double rate) { *this = Ear(); sr = rate; }
int Ear::listen(const float* x, int n, int (&at)[MaxHits])
{
    // Erkannt wird wie bei Talkbox und bewegten Reglern: schnelle gegen langsame Huellkurve, dazu die Hoehen des Plektrums. Der Mindestabstand ist kuerzer, damit schnelle Sechzehntel zaehlen.
    const float fs = float(sr), kh = std::min(1.0f, 6.2832f * 1800 / fs), kf = 1 - 1 / (fs * 0.012f), kb = 1 / (fs * 0.045f), kg = 1 - 1 / (fs * 0.006f), kp = 1 - 1 / (fs * 5); const int gap = int(sr * 0.065), near = int(sr * 0.11), back = jmin(Size / 2 - 1, int(sr * 0.012)); int found = 0;
    for (int i = 0; i < n; ++i)
    {
        const float v = std::isfinite(x[i]) ? x[i] : 0.0f, ax = std::abs(v); hx += (v - hx) * kh; const float ah = std::abs(v - hx); w = (w + 1) & (Size - 1); edge[w] = ah;
        fast = std::max(ax, fast * kf); bed += (fast - bed) * kb; hfast = std::max(ah, hfast * kg); hbed += (hfast - hbed) * kb; peak = std::max(fast, peak * kp); since = std::min(since + 1, 1 << 28);
        if (fast < bed * 1.2f && hfast < hbed * 1.5f) armed = true;
        if (! armed || since <= gap || fast <= std::max(0.003f, peak * 0.08f) || ! (fast > bed * 1.75f || (hfast > hbed * 3.0f && hfast > 0.04f * peak && fast > bed * 1.12f))) continue;
        if (since < near && ! (fast > bed * 1.75f && hfast > hbed * 2.2f)) continue;      // so kurz nach dem letzten Ton zaehlt nur ein deutlicher neuer Anschlag, sonst waere es oft dessen eigenes Schnarren
        // Die Huellkurve springt erst kurz nach dem Anfang an: in den Hoehen zurueckgehen, bis sie sich aus dem Klang davor heben
        armed = false; since = 0; const auto e = [&](int ago) { return edge[(w - ago) & (Size - 1)]; }; float before = 0, top = 0; for (int k = back; k < 2 * back; ++k) before = std::max(before, e(k)); for (int k = 0; k < back; ++k) top = std::max(top, e(k)); const float thr = std::max(before * 1.3f, top * 0.3f); int ago = 0; for (int k = back - 1; k > 0; --k) if (e(k) > thr) { ago = k; break; }
        if (found < MaxHits) at[found++] = i - ago;
    }
    return found;
}

// ---- Auswertung
static float devOf(const Note& a, int k) { const double x = a.beat * k; return float((x - std::round(x)) / k); }      // in Zaehlzeiten
static int rasterOf(const Note* a, int n, int fallback)
{
    // Mittlere Abweichung gemessen am Abstand des Rasters: das richtige Raster liegt weit unter allen anderen, ein zu feines verliert durch seinen kleinen Abstand
    if (n < 4) return fallback; int best = 1; double low = 1e9; for (int k = 1; k <= (a->unit == 8 ? 3 : 4); ++k) { if (k > 1 && a->msPerBeat / float(k) < 70) continue; double s = 0; for (int i = 0; i < n; ++i) s += std::abs(devOf(a[i], k)); s *= double(k) / n; if (s < low * 0.98) { low = s; best = k; } } return best;
}
Result analyse(const std::vector<Note>& a, int choice)
{
    Result r; r.notes = (int) a.size(); if (a.empty()) return r; const int N = r.notes, Part = 16; r.dev.resize((size_t) N); r.off.resize((size_t) N); r.unit = a.back().unit; double sq = 0, bpm = 0; std::vector<float> on; int hit = 0, k = 1;
    for (int i = 0; i < N; i += Part)      // je 16 Toene ein Raster, damit ein Wechsel von Achteln zu Sechzehnteln mitten im Durchgang zaehlt
    {
        const int n = jmin(Part, N - i), from = n < Part ? jmax(0, N - Part) : i; k = choice > 0 ? gk::Metronome::ticks({ 4, a[(size_t) i].unit }, choice) : rasterOf(a.data() + from, jmin(Part, N - from), k); if (choice == 3) k = 3; else if (choice == 4 && a[(size_t) i].unit == 4) k = 4;
        for (int j = i; j < i + n; ++j)
        {
            const auto& q = a[(size_t) j]; const float d = devOf(q, k), ms = d * q.msPerBeat; r.dev[(size_t) j] = ms; bpm += 60000.0 / q.msPerBeat * 4 / q.unit; if (std::abs(d) * float(k) > 0.35f) { r.off[(size_t) j] = 1; continue; }
            ++r.used; on.push_back(ms); if (std::abs(ms) <= TightMs) ++hit;
        }
    }
    r.raster = k; r.bpm = float(bpm / N); r.tight = float(hit) / float(N); if (r.used > 0) { double mean = 0; for (float v : on) mean += v / r.used; for (float v : on) sq += (v - mean) * (v - mean); r.spread = float(std::sqrt(sq / r.used)); const auto mid = on.begin() + r.used / 2; std::nth_element(on.begin(), mid, on.end()); r.bias = *mid; } return r;      // Versatz als mittlerer Wert der Reihe: ein einzelner Ausrutscher verschiebt ihn nicht
}
String rasterName(int k, int unit) { return T(k == 3 ? "Triolen" : unit == 8 ? (k == 1 ? "Achtel" : "Sechzehntel") : k == 1 ? "Viertel" : k == 2 ? "Achtel" : "Sechzehntel"); }

std::vector<Bucket> buckets(const std::vector<Run>& runs, bool weeks, int count, int64 now, float lo, float hi)
{
    // Kalendertage in Ortszeit, Wochen ab Montag. Ueber Zeitumstellungen hinweg: Mittag plus ganze Tage
    const auto day = [](int64 t, int plus) { const Time a(t); const Time noon(a.getYear(), a.getMonth(), a.getDayOfMonth(), 12, 0); const Time b(noon.toMilliseconds() + int64(plus) * 86400000); return Time(b.getYear(), b.getMonth(), b.getDayOfMonth(), 0, 0).toMilliseconds(); };
    const int step = weeks ? 7 : 1; const int64 last = weeks ? day(now, -((Time(now).getDayOfWeek() + 6) % 7)) : day(now, 0); std::vector<Bucket> b((size_t) count); for (int i = 0; i < count; ++i) b[(size_t) i].from = day(last, -(count - 1 - i) * step); const int64 end = day(last, step);
    for (auto& r : runs)
    {
        if (r.time < b.front().from || r.time >= end || r.bpm < lo || r.bpm >= hi || r.notes <= 0) continue; size_t i = b.size() - 1; while (r.time < b[i].from) --i; auto& q = b[i]; const float all = float(q.notes + r.notes), g = float(r.notes) / all;
        q.bias += (r.bias - q.bias) * g; q.spread += (r.spread - q.spread) * g; q.tight += (r.tight - q.tight) * g; q.notes += r.notes; q.seconds += r.seconds; ++q.runs;
    }
    return b;
}

// ---- Audio-Thread
void Coach::listen(const float* x, int n, bool counts) { count = ear.listen(x, n, hits); if (! counts) count = 0; }
void Coach::after(const gk::Metronome& m, bool on, int unit, int n)
{
    running = on; ran = on ? ran + n : 0; const double spb = m.lengthNow(); if (! on || spb <= 0 || count == 0) { count = 0; return; }
    const double lat = (jmax(0.0, latency.load()) + value(Adjust)) * 0.001 * sr, end = m.beatNow();
    for (int i = 0; i < count; ++i)
    {
        const double back = n - hits[i] + lat; if (back > double(ran)) continue;      // vor dem ersten Klick gespielt
        int a, b, c, d; fifo.prepareToWrite(1, a, b, c, d); if (b + d < 1) break; const double at = end - back / spb; box[b > 0 ? a : c] = { at - std::floor(at), float(spb / sr * 1000), unit }; fifo.finishedWrite(1);
    }
    count = 0;
}

// ---- Nachrichten-Thread
Coach::Coach(GlutkernProcessor& q) : pr(q)
{
    p[Raster] = std::make_unique<AudioParameterChoice>(ParameterID("coach_raster", 1), "coach_raster", StringArray { "Selbst erkennen", "Viertel", "Achtel", "Triolen", "Sechzehntel" }, 0);
    p[Adjust] = std::make_unique<AudioParameterFloat>(ParameterID("coach_ausgleich", 1), "coach_ausgleich", NormalisableRange<float>(-50, 300, 1), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { const int k = roundToInt(v); return (k > 0 ? "+" : "") + String(k) + " ms"; }));
    reread(true); choice = roundToInt(value(Raster));
}
void Coach::reread(bool settingsToo)
{
    if (settingsToo) { set(Raster, settings::get("coach_raster").getFloatValue()); set(Adjust, settings::get("coach_ausgleich").getFloatValue()); keep = settings::get("coach_verlauf", "1") != "0"; remembered = String(value(Raster)) + "/" + String(value(Adjust)); } ++serial;      // den Verlauf liest runs() selbst neu
}
String Coach::joined(const String& mine, const String& theirs)
{
    const auto key = [](const String& l) { return l.upToFirstOccurrenceOf(";", false, false); }; const auto a = StringArray::fromLines(mine), b = StringArray::fromLines(theirs); StringArray have, more; for (auto& l : a) have.add(key(l));
    for (auto& l : b) if (key(l).getLargeIntValue() > 0 && ! have.contains(key(l))) more.add(l); if (mine.trim().isEmpty()) return theirs; return more.isEmpty() ? mine : mine + (mine.endsWithChar('\n') ? "" : "\n") + more.joinIntoString("\n") + "\n";
}
Coach::~Coach() { finish(); remember(); }
void Coach::prepare(double rate) { sr = rate; ear.prepare(rate); count = 0; ran = 0; polled = -10; }
void Coach::setKeeping(bool k) { keep = k; settings::set("coach_verlauf", k ? "1" : "0"); ++serial; }
bool Coach::saves() const { return keep && ! pr.offlineOnly && (keepForTest || (pr.wrapperType == AudioProcessor::wrapperType_Standalone && deviceKnown())); }
void Coach::remember()
{
    const auto k = String(value(Raster)) + "/" + String(value(Adjust)); if (k == remembered) return; remembered = k; settings::set("coach_raster", String(roundToInt(value(Raster)))); settings::set("coach_ausgleich", String(roundToInt(value(Adjust))));
}
void Coach::tick(double now)
{
    if (now - polled >= 1)
    {
        polled = now; remember();
       #if JucePlugin_Build_Standalone
        if (pr.wrapperType == AudioProcessor::wrapperType_Standalone) if (auto* h = StandalonePluginHolder::getInstance()) if (auto* d = h->deviceManager.getCurrentAudioDevice()) if (const double r = d->getCurrentSampleRate(); r > 0) latency = (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples()) * 1000.0 / r;
       #endif
    }
    int a, b, c, d; fifo.prepareToRead(fifo.getNumReady(), a, b, c, d); const int n = b + d; const bool other = roundToInt(value(Raster)) != choice; choice = roundToInt(value(Raster));
    if (running) stoppedAt = 0; else if (stoppedAt == 0) stoppedAt = now;
    if (active && (n > 0 ? now - lastAt > 90 : (stoppedAt > 0 && now - stoppedAt > 2) || now - lastAt > 90)) finish();      // kurz anhalten und weiterspielen bleibt derselbe Durchgang
    if (n > 0) { if (! active) { active = true; notes.clear(); firstAt = now; } for (int i = 0; i < b; ++i) notes.push_back(box[a + i]); for (int i = 0; i < d; ++i) notes.push_back(box[c + i]); fifo.finishedRead(n); lastAt = now; }
    if (n > 0 || other) { res = analyse(notes, choice); ++serial; }
}
void Coach::finish()
{
    if (! std::exchange(active, false)) return; ++serial; if (res.used < MinNotes || ! saves()) return;
    Run r; r.time = Time::currentTimeMillis(); r.seconds = float(jmax(1.0, lastAt - firstAt)); r.bpm = res.bpm; r.bias = res.bias; r.spread = res.spread; r.tight = res.tight; r.notes = res.notes;
    runs(); list.push_back(r); file().getParentDirectory().createDirectory(); const bool fresh = ! file().existsAsFile(); FileOutputStream o(file()); if (! o.openedOk()) return;      // nur anhaengen: so verliert kein zweites Fenster etwas
    if (fresh) o << "zeit;sekunden;bpm;versatz_ms;streuung_ms;genau;toene\n"; o << String(r.time) << ";" << String(r.seconds, 1) << ";" << String(r.bpm, 1) << ";" << String(r.bias, 2) << ";" << String(r.spread, 2) << ";" << String(r.tight, 4) << ";" << r.notes << "\n"; o.flush(); loaded = file().getLastModificationTime(); loadedSize = file().getSize();
}

// ---- Verlauf
File Coach::file() { return library::root().getChildFile("uebungsverlauf.csv"); }
void Coach::load()
{
    list.clear(); loaded = file().getLastModificationTime(); loadedSize = file().getSize(); StringArray lines; file().readLines(lines);
    for (auto& l : lines) { const auto v = StringArray::fromTokens(l, ";", ""); if (v.size() < 7) continue; Run r; r.time = v[0].getLargeIntValue(); r.seconds = v[1].getFloatValue(); r.bpm = v[2].getFloatValue(); r.bias = v[3].getFloatValue(); r.spread = v[4].getFloatValue(); r.tight = v[5].getFloatValue(); r.notes = v[6].getIntValue(); if (r.time > 0 && r.notes > 0 && r.bpm > 0 && r.seconds >= 0 && r.tight >= 0 && r.tight <= 1 && std::isfinite(r.bias) && std::isfinite(r.spread)) list.push_back(r); }
    std::stable_sort(list.begin(), list.end(), [](auto& a, auto& b) { return a.time < b.time; });
}
const std::vector<Run>& Coach::runs() { if (file().getSize() != loadedSize || file().getLastModificationTime() != loaded) load(); return list; }
void Coach::removeLast()      // nur die letzte Zeile faellt weg, alles andere bleibt Zeichen fuer Zeichen
{
    runs(); if (list.empty()) return; const auto key = String(list.back().time) + ";"; StringArray l; file().readLines(l); for (int i = l.size(); --i >= 0;) if (l[i].startsWith(key)) { l.remove(i); break; } while (l.size() > 0 && l[l.size() - 1].isEmpty()) l.remove(l.size() - 1); if (file().replaceWithText(l.joinIntoString("\n") + "\n")) load(); ++serial;
}
void Coach::clear() { if (file().existsAsFile() && ! file().moveToTrash()) file().moveFileTo(file().getNonexistentSibling()); load(); ++serial; }
} // namespace coach
