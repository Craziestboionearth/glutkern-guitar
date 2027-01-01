#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
using namespace juce;
int main(int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; AudioPluginFormatManager fm; addDefaultFormatsToManager(fm);
    if (argc > 4 && String(argv[1]) == "ref")   // ref Plugin Signal.f32 Zustand...: rendert dasselbe Signal mit verschiedenen Zustaenden
    {
        OwnedArray<PluginDescription> d; const String path = String::fromUTF8(argv[2]); for (auto* f : fm.getFormats()) if (f->fileMightContainThisPluginType(path)) f->findAllTypesForFile(d, path); String err; if (d.isEmpty()) return 1; auto p = fm.createPluginInstance(*d[0], 48000, 128, err); if (! p) return 1; p->enableAllBuses(); p->setRateAndBufferSizeDetails(48000, 128); p->prepareToPlay(48000, 128); MessageManager::getInstance()->runDispatchLoopUntil(3000);
        MemoryBlock in; File(String::fromUTF8(argv[3])).loadFileAsData(in); const float* x = (const float*) in.getData(); const int n = int(in.getSize() / 4) / 128 * 128; const int nch = jmax(2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()); AudioBuffer<float> b(nch, 128); MidiBuffer m;
        for (int a = 4; a < argc; ++a) { const File f(String::fromUTF8(argv[a])); MemoryBlock st; f.loadFileAsData(st); p->setStateInformation(st.getData(), (int) st.getSize()); for (int k = 0; k < 25; ++k) { MessageManager::getInstance()->runDispatchLoopUntil(60); for (int i = 0; i < 20; ++i) { b.clear(); p->processBlock(b, m); } } std::vector<float> o; o.reserve((size_t) n * 2); for (int i = 0; i < n; i += 128) { b.clear(); for (int c = 0; c < 2; ++c) b.copyFrom(c, 0, x + i, 128); p->processBlock(b, m); for (int k = 0; k < 128; ++k) for (int c = 0; c < 2; ++c) o.push_back(b.getSample(c, k)); } f.withFileExtension("bias").replaceWithData(o.data(), o.size() * 4); }
        std::cout << "fertig\n"; p->releaseResources(); p.reset(); return 0;
    }
    if (argc > 2 && String(argv[1]) == "kennungen")   // kennungen Plugin: eine Zeile je Parameter, zum Vergleich zweier Fassungen
    {
        OwnedArray<PluginDescription> d; const String path = String::fromUTF8(argv[2]); for (auto* f : fm.getFormats()) if (f->fileMightContainThisPluginType(path)) f->findAllTypesForFile(d, path); String err; if (d.isEmpty()) return 1; auto p = fm.createPluginInstance(*d[0], 48000, 128, err); if (! p) return 1;
        for (auto* q : p->getParameters()) if (auto* h = dynamic_cast<HostedAudioProcessorParameter*>(q)) std::cout << "ID " << h->getParameterID() << "|" << q->getName(64) << "\n"; return 0;
    }
    for (int a = 1; a < argc; ++a)
    {
        const String path = String::fromUTF8(argv[a]); OwnedArray<PluginDescription> d; for (auto* f : fm.getFormats()) if (f->fileMightContainThisPluginType(path)) f->findAllTypesForFile(d, path);
        String err; if (d.isEmpty()) { std::cout << path << ": nicht gefunden\n"; continue; } auto p = fm.createPluginInstance(*d[0], 44100, 128, err);
        if (! p) { std::cout << d[0]->name << ": " << err << "\n"; continue; }
        p->enableAllBuses(); p->setRateAndBufferSizeDetails(44100, 128); p->prepareToPlay(44100, 128); MessageManager::getInstance()->runDispatchLoopUntil(6000);
        if (const char* dump = getenv("GK_STATE")) { MemoryBlock mb; p->getStateInformation(mb); File(String::fromUTF8(dump)).replaceWithData(mb.getData(), mb.getSize()); std::cout << "Zustand " << mb.getSize() << " Bytes, Parameter " << p->getParameters().size() << ", Programme " << p->getNumPrograms() << "\n"; for (int i = 0; i < jmin(60, p->getParameters().size()); ++i) std::cout << i << ":" << p->getParameters()[i]->getName(30) << "=" << p->getParameters()[i]->getText(p->getParameters()[i]->getValue(), 20) << "  "; std::cout << "\n"; }
        if (getenv("GK_EDITOR")) { std::unique_ptr<AudioProcessorEditor> e(p->createEditorIfNeeded()); if (e) { e->addToDesktop(ComponentPeer::windowHasTitleBar); e->setVisible(true); MessageManager::getInstance()->runDispatchLoopUntil(3000); } std::cout << "Fenster " << (e ? e->getWidth() : 0) << " x " << (e ? e->getHeight() : 0) << "\n" << std::flush; if (e) p->editorBeingDeleted(e.get()); }
        const int nch = jmax(2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()); AudioBuffer<float> b(nch, 128); MidiBuffer m; double sum = 0; bool fin = true; const int blocks = 44100 * 8 / 128; std::vector<double> t; long s = 0;
        for (int k = 0; k < blocks; ++k) { b.clear(); for (int i = 0; i < 128; ++i, ++s) { const double x = s / 44100.0, e = std::fmod(x, 0.5); double y = 0; for (double f : { 82.4, 123.5, 164.8 }) for (int h = 1; h < 7; ++h) y += std::sin(6.283185307 * f * h * x) * std::exp(-e * (2 + h)) / h; b.setSample(0, i, float(y * 0.14)); b.setSample(1, i, float(y * 0.14)); }
            const auto t0 = Time::getHighResolutionTicks(); p->processBlock(b, m); t.push_back(Time::highResolutionTicksToSeconds(Time::getHighResolutionTicks() - t0)); for (int i = 0; i < 128; ++i) { const float o = b.getSample(0, i); fin = fin && std::isfinite(o); sum += o * o; } }
        double tot = 0; for (auto x : t) tot += x; std::sort(t.begin(), t.end()); const double bl = 128 / 44100.0;
        std::cout << d[0]->pluginFormatName << " " << d[0]->name << " " << d[0]->version << ": Mittel " << String(tot / double(t.size()) / bl * 100, 2) << " %, 99-Perzentil " << String(t[size_t(double(t.size()) * 0.99)] / bl * 100, 2) << " %, Pegel " << String(Decibels::gainToDecibels(std::sqrt(sum / (blocks * 128))), 1) << " dB, Latenz " << p->getLatencySamples() << ", endlich " << (fin ? "ja" : "NEIN") << "\n" << std::flush;
        p->releaseResources(); p.reset(); MessageManager::getInstance()->runDispatchLoopUntil(300);
    }
}
