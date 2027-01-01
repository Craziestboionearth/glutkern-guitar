// Gitarre als MIDI-Keyboard: erkannte Noten, Haenger, Dynamik, Bending, Wiederanschlag, Anschluss, Rueckkopplung, Speicher, Bedienung, Bilder
#pragma once
#include "../Source/MidiAusView.h"
#if JUCE_WINDOWS
constexpr bool Ports = false; static void warte() {}                                      // ohne loopMIDI gibt es hier keinen Anschluss, auf den man warten koennte
#else
extern "C" { extern const struct __CFString* const kCFRunLoopDefaultMode; int CFRunLoopRunInMode(const struct __CFString*, double, unsigned char); }      // von Hand: der Kopf von CoreFoundation bringt ein zweites Point mit
constexpr bool Ports = true; static void warte() { CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false); }
#endif
namespace midiaus
{
using Ton = tuning::Ton;
struct Hit { double at; MidiMessage m; };
// Am Faden erkannt statt mit thread_local: dessen erste Beruehrung in einem fremden Thread holt selbst Speicher und ruft den Zaehler endlos wieder auf
static std::atomic<pthread_t> watched { nullptr }; static std::atomic<int> grabbed { 0 }; static void counted(uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if (pthread_self() == watched.load()) ++grabbed; }
// Erkennung allein, ohne Thread: Zeitpunkte sind damit genau
static std::vector<Hit> listen(const AudioBuffer<float>& b, double sr, gk::NoteEar::Settings s = {}, std::unique_ptr<gk::NoteEar> e = std::make_unique<gk::NoteEar>())
{
    std::vector<Hit> r; e->prepare(sr); const auto take = [&](double t) { for (int k = 0; k < e->count; ++k) { const auto& o = e->out[k]; r.push_back({ t, o.kind == gk::NoteEar::Event::On ? MidiMessage::noteOn(1, o.note, uint8(o.value)) : o.kind == gk::NoteEar::Event::Off ? MidiMessage::noteOff(1, o.note) : MidiMessage::pitchWheel(1, o.value) }); } e->count = 0; };
    for (int i = 0; i < b.getNumSamples(); ++i) if (e->push(b.getSample(0, i), s)) take(i / sr); return r;
}
static String names(const std::vector<Hit>& h) { String s; for (auto& x : h) if (x.m.isNoteOn()) s << gitarre::noteName(x.m.getNoteNumber()) << "@" << String(x.at, 2) << " "; return s; }
static bool closed(const std::vector<Hit>& h) { int on[128] {}; for (auto& x : h) { if (x.m.isNoteOn()) ++on[x.m.getNoteNumber()]; if (x.m.isNoteOff()) --on[x.m.getNoteNumber()]; } for (int n : on) if (n != 0) return false; return true; }
static std::vector<int> ons(const std::vector<Hit>& h) { std::vector<int> r; for (auto& x : h) if (x.m.isNoteOn()) r.push_back(x.m.getNoteNumber()); return r; }
static AudioBuffer<float> sweep(double sr, int note, double semis)      // 0,5 s gerade, 0,4 s ziehen, 0,5 s halten
{
    AudioBuffer<float> b(2, int(sr * 2)); b.clear(); double ph = 0; for (int i = int(0.1 * sr); i < int(1.6 * sr); ++i) { const double t = i / sr - 0.1, d = semis * jlimit(0.0, 1.0, (t - 0.5) / 0.4); ph += MathConstants<double>::twoPi * 440 * std::pow(2.0, (note + d - 69) / 12) / sr; double y = 0; for (int h = 1; h < 12; ++h) y += std::sin(ph * h) / h * std::exp(-t * (0.5 + 0.3 * h)); y *= 0.1 * jmin(1.0, t / 0.002) * jlimit(0.0, 1.0, (1.5 - t) / 0.02); b.setSample(0, i, float(y)); b.setSample(1, i, float(y)); } return b;
}
static void tests(const File& root)
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::vector<Ton> t; const std::vector<int> want { 40, 45, 50, 55, 59, 64, 67, 71, 76 }; for (size_t i = 0; i < want.size(); ++i) t.push_back({ want[i], 0.1 + 0.4 * double(i), 0.35 }); const auto b = tuning::strings(sr, 4.2, t);
        for (bool many : { false, true }) { gk::NoteEar::Settings s; s.chords = many; const auto h = listen(b, sr, s); double worst = 0; size_t k = 0; for (auto& x : h) if (x.m.isNoteOn() && k < t.size()) worst = jmax(worst, x.at - t[k++].at); check(ons(h) == want && worst < 0.05, String(many ? "Akkorde" : "Einzeln") + " " + String(int(sr)) + ": neun Toene richtig", names(h) + ", spaetestens " + String(worst * 1000, 0) + " ms"); check(closed(h), "und alle wieder losgelassen"); }
    }
    const double sr = 48000;
    {   // Griffe
        struct { const char* n; std::vector<int> g, want; } w[] { { "Powerchord E5", { 40, 47, 52 }, { 40, 47 } }, { "Am", { 45, 52, 57, 60, 64 }, { 45, 52, 60 } }, { "C", { 48, 52, 55, 60, 64 }, { 48, 52, 55 } }, { "Dm", { 50, 57, 62, 65 }, { 50, 57, 65 } } };
        for (auto& c : w) { std::vector<Ton> t; for (size_t i = 0; i < c.g.size(); ++i) t.push_back({ c.g[i], 0.1 + 0.004 * double(i), 1.2, 0.07f }); const auto h = listen(tuning::strings(sr, 1.8, t), sr); int good = 0, odd = 0; double last = 0; for (int n : c.want) for (auto& x : h) if (x.m.isNoteOn() && x.m.getNoteNumber() == n) { ++good; last = jmax(last, x.at - 0.1); break; } for (int n : ons(h)) odd += std::find(c.g.begin(), c.g.end(), n) == c.g.end(); check(good == int(c.want.size()) && odd == 0 && closed(h), String("Griff ") + c.n, names(h) + ", vollstaendig nach " + String(last * 1000, 0) + " ms"); }
    }
    {   // Dynamik
        const auto loud = [&](float g, float touch) { gk::NoteEar::Settings s; s.touch = touch; const auto h = listen(tuning::strings(sr, 0.8, { { 52, 0.1, 0.5, g } }), sr, s); for (auto& x : h) if (x.m.isNoteOn()) return int(x.m.getVelocity()); return -1; };
        const int a = loud(0.02f, 1), b = loud(0.08f, 1), c = loud(0.3f, 1); check(a > 0 && a + 12 < b && b + 8 < c, "Fester Anschlag ist lauter", String(a) + " / " + String(b) + " / " + String(c)); check(loud(0.02f, 0) == 100 && loud(0.3f, 0) == 100, "Dynamik 0: alle gleich");
    }
    for (bool many : { false, true })
    {   // Bending und Wiederanschlag
        const String m = many ? "Akkorde: " : "Einzeln: "; gk::NoteEar::Settings s; s.chords = many; const auto h = listen(sweep(sr, 62, 2), sr, s); int top = 8192, endv = 0; for (auto& x : h) if (x.m.isPitchWheel()) { top = jmax(top, x.m.getPitchWheelValue()); endv = x.m.getPitchWheelValue(); } check(ons(h) == std::vector<int> { 62 } && top > 15700 && closed(h), m + "Ganzton-Bending haelt die Taste und zieht", names(h) + String(top) + " " + String(endv));
        s.bend = false; const auto q = listen(sweep(sr, 62, 2), sr, s); bool wheel = false; for (auto& x : q) wheel |= x.m.isPitchWheel(); check(! wheel && ! ons(q).empty() && ons(q).back() == 64 && closed(q), m + "ohne Bending kommen neue Tasten", names(q)); s.bend = true;
        std::vector<Ton> t; for (int i = 0; i < 6; ++i) t.push_back({ 45, 0.1 + 0.25 * i, 0.25 }); const auto r = listen(tuning::strings(sr, 2, t), sr, s); check(ons(r) == std::vector<int>(6, 45), m + "sechsmal derselbe Ton sind sechs Anschlaege", names(r));
    }
    { AudioBuffer<float> b(2, int(sr * 4)); Random rnd(3); for (int i = 0; i < b.getNumSamples(); ++i) b.setSample(0, i, 0.0012f * (rnd.nextFloat() * 2 - 1) + 0.003f * float(std::sin(MathConstants<double>::twoPi * 50 * i / sr))); gk::NoteEar::Settings s; const auto x = listen(b, sr, s); s.chords = false; const auto y = listen(b, sr, s); check(ons(x).empty() && ons(y).empty(), "Brummen und Rauschen spielen nichts", names(x) + names(y)); }
    {   // im Ganzen: Thread, Anschluss, Stummschaltung, Tuner, Oktave
        GlutkernProcessor p; tuning::rig(p); check(! p.keyboardPossible(), "Im Plugin und in Tests aus"); p.perform(action::MidiOut); check(! p.keyboard.isOn(), "dort wirkt auch die Funktion nicht"); p.keyboardForTest = true; p.keyboard.dry = ! Ports; CriticalSection lock; std::vector<MidiMessage> got; p.keyboard.tap = [&](const MidiMessage& m) { const ScopedLock sl(lock); got.push_back(m); };
        p.perform(action::MidiOut); check(p.keyboard.isOn() && settings::get("midi_ausgabe") == "an", "Funktion schaltet ein", p.keyboard.error); struct In : MidiInputCallback { std::atomic<int> on { 0 }, off { 0 }; void handleIncomingMidiMessage(MidiInput*, const MidiMessage& m) override { if (m.isNoteOn()) ++on; if (m.isNoteOff()) ++off; } } in; std::unique_ptr<MidiInput> dev; for (int i = 0; i < 20 && Ports && ! dev; ++i) { for (auto& d : MidiInput::getAvailableDevices()) if (d.name == midiout::PortName) dev = MidiInput::openDevice(d.identifier, &in); if (! dev) warte(); } check(dev != nullptr || ! Ports, "Andere Programme sehen den Anschluss"); if (dev) dev->start();
        const auto live = [&](std::vector<Ton> t, double secs, std::function<void(int)> each = {}) { { const ScopedLock sl(lock); got.clear(); } auto b = tuning::strings(sr, secs, t); run(p, b, sr, 128, false, [&](int k) { if (each) each(k); Thread::sleep(1); }); Thread::sleep(30); const ScopedLock sl(lock); std::vector<int> r; for (auto& m : got) if (m.isNoteOn()) r.push_back(m.getNoteNumber()); return r; };
        const auto closedNow = [&] { const ScopedLock sl(lock); int n = 0; for (auto& m : got) n += m.isNoteOn() ? 1 : m.isNoteOff() ? -1 : 0; return n == 0; };
        const std::vector<Ton> t { { 52, 0.1, 0.3 }, { 57, 0.5, 0.3 } }; const auto str = [](const std::vector<int>& v) { String s; for (int n : v) s << n << " "; return s; }; auto r = live(t, 1.2); check(r == std::vector<int> { 52, 57 } && closedNow(), "Durch das ganze Glutkern", str(r)); Thread::sleep(50); check(! dev || (in.on == 2 && in.off == 2), "kommt am Anschluss an", String(in.on.load()) + "/" + String(in.off.load()));
        dev.reset(); p.perform(action::MidiOut); for (int i = 0; i < 6; ++i) warte(); bool there = false; for (auto& d : MidiInput::getAvailableDevices()) there |= d.name == midiout::PortName; check(! there, "Ausschalten nimmt den Anschluss weg"); p.keyboard.dry = true; p.perform(action::MidiOut); p.perform(action::Mute); r = live(t, 1.2); check(r == std::vector<int> { 52, 57 }, "Stumm: das Instrument spielt weiter", str(r)); p.perform(action::Mute); p.perform(action::Tuner); p.setGlobal(GTunerMute, 1); r = live(t, 1.2); check(r.empty(), "Tuner offen und stumm: nichts", str(r)); p.setGlobal(GTunerMute, 0); r = live(t, 1.2); check(r == std::vector<int> { 52, 57 }, "Tuner offen ohne Stummschaltung: spielt", str(r)); p.perform(action::Tuner);
        p.setTranspose(-2); p.update(); r = live(t, 1.2); check(r == std::vector<int> { 50, 55 }, "Transponieren gilt auch hier", str(r)); p.setTranspose(0); p.update();
        r = live({ { 52, 0.1, 1.0 } }, 1.2, [&](int k) { if (k == 150) p.keyboard.octave = 1; }); check(r == std::vector<int> { 52 } && closedNow(), "Oktavwechsel bei klingendem Ton laesst nichts haengen"); r = live(t, 1.2); check(r == std::vector<int> { 64, 69 }, "Oktave +1", str(r)); p.keyboard.octave = 0;
        r = live({ { 52, 0.1, 1.0 } }, 0.5); Thread::sleep(600); check(r.size() == 1 && closedNow(), "Audio steht: Taste wird losgelassen"); live({ { 52, 0.1, 1.0 } }, 0.5); p.perform(action::MidiOut); check(closedNow() && ! p.keyboard.isOn(), "Ausschalten laesst los");
        for (int i = 0; i < 5; ++i) { p.keyboard.setOn(true); p.keyboard.setOn(false); } check(! p.keyboard.isOn(), "Schnell an und aus");
    }
    {   // der Klang bleibt gleich, kein Speicher im Audio-Thread, Rechenzeit
        GlutkernProcessor p, q; tuning::rig(p); tuning::rig(q); q.keyboardForTest = q.keyboard.dry = true; q.keyboard.setOn(true); auto a = tuning::strings(sr, 3.2, tuning::riff()), b = a, c = a; const auto x = run(p, a, sr, 128), y = run(q, b, sr, 128); check(tuning::diff(a, b) == 0, "Der Klang bleibt bitgleich"); check(y.load - x.load < 4, "Rechenzeit", String(y.load - x.load, 2) + " % eines Kerns");
        malloc_logger = counted; const int before = grabbed; { AudioBuffer<float> s(2, 128); MidiBuffer m; for (int i = 0; i + 128 <= c.getNumSamples(); i += 128) { for (int k = 0; k < 2; ++k) s.copyFrom(k, 0, c, k, i, 128); watched = pthread_self(); q.processBlock(s, m); watched = nullptr; } } const int got = grabbed - before; watched = pthread_self(); { void* volatile z = ::operator new(4000); ::operator delete(z); } watched = nullptr; malloc_logger = nullptr; check(grabbed > before + got, "Der Zaehler zaehlt"); check(got == 0, "Keine Speicherbelegung im Audio-Thread", String(got));
    }
    {   // Bedienung und Merken
        GlutkernProcessor p; tuning::rig(p); p.keyboardForTest = p.keyboard.dry = true; std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); auto& v = dynamic_cast<GlutkernEditor*>(e.get())->view(); v.header.openKeys(); auto& k = *v.keys; check(k.isVisible(), "Menue klappt das Feld auf"); k.power.onClick(); check(p.keyboard.isOn(), "Einschalten"); k.one.onClick(); k.bend.onClick(); k.up.onClick(); k.par->setValueNotifyingHost(0.4f); k.tick(); check(! p.keyboard.chords && ! p.keyboard.bend && p.keyboard.octave == 1 && std::abs(p.keyboard.touch - 0.4f) < 0.001f, "Alle Regler wirken");
        midiout::Keyboard o; o.load(false); check(! o.chords && ! o.bend && o.octave == 1 && std::abs(o.touch - 0.4f) < 0.001f, "und werden gemerkt"); for (int i = 0; i < 6; ++i) k.up.onClick(); check(p.keyboard.octave == 2, "Oktave begrenzt"); settings::set("midi_ausgabe", "aus"); p.keyboard.reread(); check(! p.keyboard.isOn(), "Zurueckgespielte Sicherung wirkt sofort"); p.keyboard.setOn(true); p.engine.tuneMute = true; p.engine.tuning = true; k.tick(); check(k.note.contains("Tuner"), "Seite sagt, dass der Tuner die Noten anhaelt"); p.engine.tuning = false; k.tick(); check(! k.note.contains("Tuner"), "und danach nicht mehr"); Thread::sleep(1100); k.tick(); check(k.note.contains(U8("Audiogerät")) && k.held, "Seite sagt, dass kein Audio laeuft", k.note); { AudioBuffer<float> still(2, 128); still.clear(); const auto feed = [&](double secs) { for (const auto t = Time::getMillisecondCounter(); Time::getMillisecondCounter() - t < secs * 1000;) { still.clear(); MidiBuffer m; p.processBlock(still, m); Thread::sleep(3); } k.tick(); }; feed(0.1); check(! k.held, "laeuft es wieder, ist der Hinweis weg", k.note); feed(8.2); check(k.note.contains("keine Gitarre") && k.held, "Seite sagt, dass keine Gitarre ankommt", k.note); auto b = tuning::strings(sr, 0.4, { { 52, 0.05, 0.3 } }); run(p, b, sr, 128); k.tick(); check(! k.held, "mit Gitarre ist der Hinweis weg", k.note); } p.keyboard.setOn(false); k.close.onClick(); check(! k.isVisible(), "Schliessen");
        p.assign(action::MidiOut, midi::CC, 85); const auto cc = [&](int val) { MidiBuffer m; m.addEvent(MidiMessage::controllerEvent(1, 85, val), 0); AudioBuffer<float> b(2, 128); b.clear(); p.processBlock(b, m); p.update(); }; cc(127); cc(0); check(p.keyboard.isOn(), "Fussschalter schaltet ein"); p.keyboard.setOn(false);
    }
    juce::ignoreUnused(root);
}
static void pictures(const File& dir, const String& l)
{
    dir.createDirectory(); settings::set("sprache", l); GlutkernProcessor p; lang::set(lang::indexOf(l)); tuning::rig(p); p.keyboardForTest = p.keyboard.dry = true; std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); auto* ed = dynamic_cast<GlutkernEditor*>(e.get()); auto& v = ed->view(); v.header.openKeys();
    const auto snap = [&](const String& n) { for (int k = 0; k < 4; ++k) ed->step(); auto im = e->createComponentSnapshot(e->getLocalBounds(), true, 1.5f); const auto f = dir.getChildFile(n + "-" + l + ".png"); f.deleteFile(); FileOutputStream o(f); PNGImageFormat().writeImageToStream(im, o); };
    snap("1-aus"); p.keyboard.setOn(true); auto b = tuning::strings(48000, 0.6, { { 45, 0.1, 1, 0.07f }, { 52, 0.1, 1, 0.07f }, { 60, 0.1, 1, 0.07f } }); run(p, b, 48000, 128, false, [](int) { Thread::sleep(1); }); Thread::sleep(10); v.keys->tick(); snap("2-an"); p.engine.tuneMute = true; p.engine.tuning = true; snap("3-tuner"); p.keyboard.setOn(false);
}
}
