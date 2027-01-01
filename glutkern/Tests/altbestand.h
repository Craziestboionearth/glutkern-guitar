// Abdruck einer Bibliothek (Kopie!): MIDI-Ziele und Presets so, wie dieser Stand sie versteht. Uebersetzt sich auch mit aelteren Staenden, um beide zu vergleichen.
#pragma once
static void altbestand(const File& lib, const String& only)
{
    library::setRoot(lib); { GlutkernProcessor p; for (auto& m : p.maps()) std::cout << "MIDI " << m.kind << " " << m.num << " " << m.chan << " " << m.mode << " " << m.lo << " " << m.hi << " > " << p.targetName(m.target) << " | " << m.preset << " | " << m.only << "\n"; }
    auto fs = library::presets().findChildFiles(File::findFiles, true, "*.glut"); fs.sort(); 
    for (auto& f : fs) { GlutkernProcessor p; p.setGlobal(GAutoLvl, std::getenv("GK_AUTO") ? 1 : 0); p.prepareToPlay(48000, 128);      // je Preset ein frischer Prozessor: der Nachklang des vorigen gehoert nicht in den Vergleich
        const auto n = f.getRelativePathFrom(library::presets()); auto x = parseXML(f); if (! x) continue; std::cout << "PRESET " << n << " " << String::toHexString(Patch::fromTree(ValueTree::fromXml(*x)).toTree().toXmlString().hashCode64());
        if (n.startsWith(only)) { p.loadPreset(f); p.waitBuilt(); p.update(); { AudioBuffer<float> z(2, 48000 * 4); z.clear(); run(p, z, 48000, 128); } if (std::getenv("GK_AUTO")) p.measureNow(1); for (int s = 0; s < NumScenes; ++s) { p.setScene(s); if (std::getenv("GK_BOOST")) p.setGlobal(GBoost, 1); auto b = pluck(48000, 1); const auto r = run(p, b, 48000, 128); std::cout << " " << String(Decibels::gainToDecibels(b.getRMSLevel(0, 0, 48000)), 2) << "/" << String(r.peak, 3) << "#"; uint64 h = 1469598103934665603ull; for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) { uint32 u; const float x = b.getSample(c, i); std::memcpy(&u, &x, 4); h = (h ^ u) * 1099511628211ull; } std::cout << String::toHexString((int64) h); } } std::cout << "\n"; }
}
