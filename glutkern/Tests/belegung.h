// Eine fertige midi.xml (Kopie) laden und jede Taste des Stream-Deck-Profils "Glutkern" (CC 102 bis 115) wie die Taste schicken: Wert 127, nie 0.
#pragma once
static void belegung(const File& root, const File& xml)
{
    xml.copyFileTo(root.getChildFile("midi.xml")); GlutkernProcessor p; p.prepareToPlay(48000, 128); empty(p); const auto n = [&](int c) { cc(p, c, 127); idle(p, 0.3); p.update(); };
    check(p.maps().size() == 48, "48 Zuordnungen geladen", String((int) p.maps().size()));
    n(106); check(p.scene() == 1, "CC 106: Szene vor"); n(105); check(p.scene() == 0, "CC 105: Szene zurueck");
    n(106); n(106); n(105); n(105); const auto aim = [&] { return roundToInt(p.globalNow(GMorphTo)); }; const int a0 = aim(); n(108); const int a1 = aim(); n(107); check(a1 != a0 && aim() == a0, "CC 108 und 107: Morph-Ziel vor und zurueck", String(a0 + 1) + " " + String(a1 + 1));
    n(104); const float t1 = p.globalNow(GMorphTime); n(104); const float t2 = p.globalNow(GMorphTime); check(std::abs(jmin(t1, t2) - 1) < 0.06f && std::abs(jmax(t1, t2) - 4) < 0.06f, "CC 104: Morph-Zeit springt zwischen 1 und 4 s", String(t1, 2) + " " + String(t2, 2));
    p.setGlobal(GMorphTime, 0.1f); const int ziel = aim(); n(102); idle(p, 0.3); p.update(); check(p.scene() == ziel, "CC 102: Morph zur Zielszene"); n(103); idle(p, 0.3); p.update(); check(p.scene() == 0, "CC 103: und zurueck");
    n(111); const bool m1 = p.practice.metronomeOn(); n(111); check(m1 && ! p.practice.metronomeOn(), "CC 111: Metronom an und aus");
    const int s0 = p.transpose(); n(114); const int s1 = p.transpose(); n(115); check(s1 == s0 - 1 && p.transpose() == s0, "CC 114 und 115: Halbton tiefer und hoeher");
    n(109); const bool r1 = p.studio.rec.recording(); n(109); check(r1 && ! p.studio.rec.recording(), "CC 109: Raw-Aufnahme an und aus"); Thread::sleep(500); p.update();
    n(110); const bool w1 = p.studio.player.playing(); n(110); check(w1 && ! p.studio.player.playing(), "CC 110: Raw abspielen und stoppen");
    { AudioBuffer<float> b(2, 48000 * 4); for (int i = 0; i < b.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) b.setSample(c, i, 0.2f * std::sin(0.05f * float(i))); const File f = root.getChildFile("track.wav"); WavAudioFormat w; std::unique_ptr<AudioFormatWriter> o(w.createWriterFor(f.createOutputStream().release(), 48000, 2, 16, {}, 0)); o->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()); o.reset();
      p.practice.open(f); for (int i = 0; i < 200 && p.practice.state() != Practice::State::Ready; ++i) { Thread::sleep(10); p.update(); idle(p, 0.01); }
      n(112); idle(p, 1); p.update(); const bool an = p.practice.playing(); const double vor = p.practice.position(); n(113); const double nach = p.practice.position(); check(an && vor > 1 && nach < vor - 0.5, "CC 112 und 113: Backing-Track starten und von vorn", String(vor, 2) + " " + String(nach, 2)); n(112); check(! p.practice.playing(), "CC 112: Backing-Track pausieren"); }
}
// Stream-Deck-App neu gestartet, waehrend Glutkern laeuft: der Anschluss kommt mit neuer Kennung wieder, Glutkern muss ihn am Namen erkennen (eigener Testname, nie der echte).
static void anschluss()
{
    struct Zaehler : MidiInputCallback { std::atomic<int> n { 0 }; void handleIncomingMidiMessage(MidiInput*, const MidiMessage& m) override { if (m.isController()) n += m.getControllerNumber(); } } z;
    const auto warte = [] { MessageManager::getInstance()->runDispatchLoopUntil(800); }; const String name("Glutkern Testanschluss"); AudioDeviceManager d; d.addMidiInputDeviceCallback({}, &z);
    const auto kennung = [&] { for (auto& i : MidiInput::getAvailableDevices()) if (i.name == name) return i.identifier; return String(); };
    auto o = MidiOutput::createNewDevice(name); warte(); const auto k1 = kennung(); d.setMidiInputDeviceEnabled(k1, true); const auto xml = d.createStateXml(); check(xml != nullptr, "Anschluss gemerkt"); if (xml) d.initialise(0, 0, xml.get(), false);
    o->sendMessageNow(MidiMessage::controllerEvent(1, 102, 127)); warte(); check(z.n == 102, "Taste kommt an", String(z.n)); o.reset(); warte(); o = MidiOutput::createNewDevice(name); warte(); const auto k2 = kennung();
    z.n = 0; o->sendMessageNow(MidiMessage::controllerEvent(1, 103, 127)); warte(); check(k1 != k2 && z.n == 103, "Nach Neustart der Gegenseite wieder verbunden", k1 + " " + k2 + ": " + String(z.n));
}
