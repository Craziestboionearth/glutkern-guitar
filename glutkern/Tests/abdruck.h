// Fingerabdruck des Gitarrenausgangs: benutzt nichts Neues und laesst sich deshalb auch mit einem aelteren Stand uebersetzen, um beide zu vergleichen.
#pragma once
static void abdruck(const File& models)
{
    const auto list = library::audioFiles(models, "*.nam"); const auto nam = list.isEmpty() ? File() : list[0];
    for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int block : { 64, 333, 1024 })
    {
        GlutkernProcessor p; p.setGlobal(GAutoLvl, 0); p.setGlobal(GDenoise, block == 333 ? 1.0f : 0.0f); p.setGlobal(GTranspose, block == 1024 ? -2.0f : 0.0f); p.prepareToPlay(sr, block); if (nam != File()) p.addBlock(TNam, Pre, 0, nam); for (int s = 0; s < NumSlots; ++s) if (p.chain().slot[s].type >= 0) p.setValue(onOf(s), 1); p.waitBuilt(); p.update(); p.prepareToPlay(sr, block);
        AudioBuffer<float> b(2, block); MidiBuffer m; Random rn(9); uint64 h = 1469598103934665603ull; double e = 0; int64 at = 0; const int blocks = int(4 * sr / block);
        for (int k = 0; k < blocks; ++k) { for (int i = 0; i < block; ++i, ++at) { const double t = at / sr, q = std::fmod(t, 0.4); const float x = float(0.25 * std::exp(-q * 5) * std::sin(6.283185307 * 110 * t) + 0.002 * (rn.nextFloat() - 0.5f)); b.setSample(0, i, x); b.setSample(1, i, x); } if (k == blocks / 4 || k == blocks / 2) p.engine.looper.cmd = Looper::Main; p.processBlock(b, m); for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) { const float y = b.getSample(c, i); uint32 u; std::memcpy(&u, &y, 4); h = (h ^ u) * 1099511628211ull; e += y * y; } }
        std::cout << "Abdruck " << sr << " / " << block << ": " << String::toHexString((int64) h) << "  Energie " << String(e, 6) << "  Latenz " << p.getLatencySamples() << "\n";
    }
}
