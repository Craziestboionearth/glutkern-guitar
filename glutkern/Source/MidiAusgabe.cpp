#include "PluginProcessor.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif
using namespace juce;

namespace midiout
{
static std::unique_ptr<MidiOutput> ownPort()
{
   #if JUCE_WINDOWS      // Windows legt keine Anschluesse an. Einer aus loopMIDI mit diesem Namen tut denselben Dienst
    for (auto& d : MidiOutput::getAvailableDevices()) if (d.name.equalsIgnoreCase(PortName)) return MidiOutput::openDevice(d.identifier); return nullptr;
   #else
    return MidiOutput::createNewDevice(PortName);
   #endif
}
void Keyboard::load(bool start)
{
    chords = settings::get("midi_ausgabe_art", "akkorde") != "einzeln"; bend = settings::get("midi_ausgabe_beugen", "an") != "aus"; touch = jlimit(0.0f, 1.0f, settings::get("midi_ausgabe_dynamik", "100").getFloatValue() / 100); octave = jlimit(-2, 2, settings::get("midi_ausgabe_oktave", "0").getIntValue()); if (start) setOn(settings::get("midi_ausgabe") == "an");
}
void Keyboard::save() const { settings::set("midi_ausgabe", on ? "an" : "aus"); settings::set("midi_ausgabe_art", chords ? "akkorde" : "einzeln"); settings::set("midi_ausgabe_beugen", bend ? "an" : "aus"); settings::set("midi_ausgabe_dynamik", String(roundToInt(touch * 100))); settings::set("midi_ausgabe_oktave", String(octave.load())); }
void Keyboard::reread() { load(true); }
bool Keyboard::setOn(bool want)
{
    if (want == on) return true; if (! want) { stop(); return true; }
    error.clear(); if (! dry) port = ownPort(); if (! port && ! dry) { error = T("Der MIDI-Anschluss ließ sich nicht anlegen."); return false; }
    std::fill(sent, sent + 128, -1); bent = false; lost = true; alive = heard = Time::getMillisecondCounter(); on = true; startThread(Priority::high); guardInput(); return true;
}
void Keyboard::stop() { if (! on.exchange(false)) return; signalThreadShouldExit(); notify(); stopThread(2000); port.reset(); }      // der Thread laesst beim Beenden alle Tasten los
void Keyboard::guardInput()      // am Namen erkannt: JUCE gibt fuer selbst angelegte Anschluesse keine Kennung heraus
{
   #if JucePlugin_Build_Standalone
    if (! on) return; if (auto* h = StandalonePluginHolder::getInstance()) for (auto& d : MidiInput::getAvailableDevices()) if (d.name == PortName && h->deviceManager.isMidiInputDeviceEnabled(d.identifier)) h->deviceManager.setMidiInputDeviceEnabled(d.identifier, false);
   #endif
}

String Keyboard::waiting(bool tunerMutes) const
{
    if (! on) return {}; if (tunerMutes) return T("Der Tuner ist offen und schaltet stumm. Solange er offen ist, kommen keine Töne an. Schließ ihn zum Spielen.");
    const auto since = [now = Time::getMillisecondCounter()](uint32 t) { return int32(now - t); };
   #if JucePlugin_Build_Standalone
    if (auto* h = StandalonePluginHolder::getInstance())
    {
        if (h->muteInput) return T("Der Gitarreneingang ist in den Audio-Einstellungen stummgeschaltet. Deshalb kommen keine Töne an.");
        if (auto* a = h->deviceManager.getCurrentAudioDevice(); a != nullptr && a->getActiveInputChannels().isZero()) return T("In den Audio-Einstellungen ist kein Eingang gewählt. Deshalb kommen keine Töne an.");
    }
   #endif
    if (since(alive) > 1000) return T("Das Audiogerät läuft nicht. Deshalb kommen keine Töne an. Prüfe die Audio-Einstellungen.");
    if (since(heard) > 8000) return T("Gerade ist keine Gitarre zu hören. Wenn du spielst, prüfe Kabel, Eingang und den Regler Eingang."); return {};
}

void Keyboard::prepare(double sr) { ear.prepare(sr); was = false; lost = true; }
void Keyboard::listen(const float* di, int n, bool quiet)
{
    if (on) { const auto now = Time::getMillisecondCounter(); alive = now; if (gk::Block::peakOf(di, n) > 0.003f) heard = now; }
    const bool run = on && ! quiet; if (! run) { if (was) { ear.reset(); was = false; lost = true; } return; }      // lost: der Sende-Thread laesst alles los
    if (! was) { ear.reset(); was = true; } const gk::NoteEar::Settings s { chords, bend, touch };
    for (int i = 0; i < n; ++i) if (ear.push(di[i], s)) { int a, na, b, nb; fifo.prepareToWrite(ear.count, a, na, b, nb); if (na + nb < ear.count) lost = true; else { for (int k = 0; k < na; ++k) events[a + k] = ear.out[k]; for (int k = 0; k < nb; ++k) events[b + k] = ear.out[na + k]; fifo.finishedWrite(na + nb); } ear.count = 0; }
}

void Keyboard::send(const MidiMessage& m) { if (port) port->sendMessageNow(m); if (tap) tap(m); }
void Keyboard::key(int note, int v)
{
    const auto lamp = [this](int k, bool lit) { const uint64 bit = uint64(1) << (k & 63); if (lit) shown[k >> 6] |= bit; else shown[k >> 6] &= ~bit; };
    if (int& s = sent[note & 127]; s >= 0) { send(MidiMessage::noteOff(1, s)); lamp(s, false); s = -1; } if (v <= 0) return; const int k = note + 12 * octave; if (k < 0 || k > 127) return; send(MidiMessage::noteOn(1, k, uint8(v))); lamp(k, true); sent[note & 127] = k;
}
void Keyboard::release() { for (int i = 0; i < 128; ++i) key(i, 0); if (std::exchange(bent, false)) send(MidiMessage::pitchWheel(1, 8192)); }
void Keyboard::allOff() { release(); send(MidiMessage::allNotesOff(1)); }
void Keyboard::run()
{
    while (! threadShouldExit())
    {
        if (lost.exchange(false)) { fifo.finishedRead(fifo.getNumReady()); release(); }
        int a, na, b, nb; fifo.prepareToRead(fifo.getNumReady(), a, na, b, nb); const auto play = [this](const gk::NoteEar::Event& e) { if (e.kind == gk::NoteEar::Event::On) key(e.note, e.value); else if (e.kind == gk::NoteEar::Event::Off) key(e.note, 0); else { send(MidiMessage::pitchWheel(1, e.value)); bent = e.value != 8192; } };
        for (int i = 0; i < na; ++i) play(events[a + i]); for (int i = 0; i < nb; ++i) play(events[b + i]); fifo.finishedRead(na + nb);
        if ((shown[0] | shown[1]) != 0 && Time::getMillisecondCounter() - alive.load() > 400) release();      // Audio steht, etwa weil das Interface abgezogen wurde: nichts haengen lassen
        wait(1);
    }
    allOff();
}
}
