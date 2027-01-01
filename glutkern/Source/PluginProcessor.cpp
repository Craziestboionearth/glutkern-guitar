#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Verlauf.h"

using namespace juce;
using namespace gk;
#define U8(x) String(CharPointer_UTF8(x))
namespace
{
const char* globalIds[NumGlobals] { "in_ch", "in_gain", "out_gain", "quality", "scene", "auto_lvl", "loop_lvl", "morph", "morph_to", "tempo", "host_sync", "sleep", "gate", "gate_thr", "gate_rel", "denoise", "transpose", "tuner_mute", "morph_time", "morph_auto", "loop_fade_time", "loop_thr", "loop_snap", "solo_on", "solo_db", "solo_mid", "solo_bass", "solo_place", "solo_hall", "solo_fade" };
const char* globalNames[NumGlobals] { "Eingangskanal", "Eingang", "Ausgang", "Rechenaufwand", "Szene", "Auto-Pegel", "Looper Pegel", "Morph", "Morph-Ziel", "Songtempo", "Tempo aus DAW", "Ruhemodus bei Stille", "Globales Gate", "Globales Gate Schwelle", "Globales Gate Ausklang", "Rauschfilter", "Transponieren", "Tuner schaltet stumm", "Morph-Zeit", "Direkt morphen", "Looper: Ausblendzeit", "Looper: Auto-Start-Schwelle", "Looper: Ganze Takte", "Solo-Boost", "Boost: Pegel", "Boost: Mitten", "Boost: Bass", "Boost: Position", "Boost: Solo-Hall", "Boost: Blende" };
const char* mixIds[] { "mix_mode", "mix_freq", "a_lvl", "a_pan", "b_lvl", "b_pan", "b_inv", "b_delay", "scene_lvl" };
const char* mixNames[] { "Wege: Aufteilung", "Wege: Trennfrequenz", "Weg A Pegel", "Weg A Panorama", "Weg B Pegel", "Weg B Panorama", "Weg B Phase drehen", "Weg B Versatz", "Szenen-Pegel" };
struct ActionName { const char* key; const char* name; };
const ActionName actions[] { { "preset_prev", "Preset zurück" }, { "preset_next", "Preset vor" }, { "tap", "Tempo tippen" }, { "tuner", "Tuner" }, { "mute", "Stumm" }, { "scene_1", "Szene 1" }, { "scene_2", "Szene 2" }, { "scene_3", "Szene 3" }, { "scene_4", "Szene 4" },
    { "loop_main", "Looper: Aufnahme / Overdub" }, { "loop_stop", "Looper: Stopp" }, { "loop_undo", "Looper: Rückgängig" }, { "loop_clear", "Looper: Löschen" }, { "scene_5", "Szene 5" }, { "scene_6", "Szene 6" }, { "scene_7", "Szene 7" }, { "scene_8", "Szene 8" }, { "scene_prev", "Szene zurück" }, { "scene_next", "Szene vor" },
    { "bank_prev", "Bank zurück" }, { "bank_next", "Bank vor" }, { "fav_prev", "Favorit zurück" }, { "fav_next", "Favorit vor" }, { "preset_last", "Letztes Preset (hin und her)" }, { "preset_value", "Preset nach CC-Wert" }, { "scene_value", "Szene nach CC-Wert" }, { "preset_goto", "Bestimmtes Preset" }, { "undo", "Rückgängig" }, { "trans_toggle", "Transponieren an/aus" }, { "trans_down", "Halbton tiefer" }, { "trans_up", "Halbton höher" },
    { "morph_go", "Morph starten" }, { "morph_back", "Morph hin und zurück" }, { "morph_to_value", "Morph-Ziel nach CC-Wert" }, { "morph_to_prev", "Morph-Ziel zurück" }, { "morph_to_next", "Morph-Ziel vor" }, { "morph_to_1", "Morph-Ziel: Szene 1" }, { "morph_to_2", "Morph-Ziel: Szene 2" }, { "morph_to_3", "Morph-Ziel: Szene 3" }, { "morph_to_4", "Morph-Ziel: Szene 4" }, { "morph_to_5", "Morph-Ziel: Szene 5" }, { "morph_to_6", "Morph-Ziel: Szene 6" }, { "morph_to_7", "Morph-Ziel: Szene 7" }, { "morph_to_8", "Morph-Ziel: Szene 8" },
    { "metro_toggle", "Metronom an/aus" }, { "track_toggle", "Backing-Track: Start / Pause" }, { "track_restart", "Backing-Track: von vorn" }, { "raw_record", "Raw: Aufnahme an/aus" }, { "raw_play", "Raw: Abspielen / Stopp" },
    { "loop_redo", "Looper: Wiederholen" }, { "loop_half", "Looper: Halbes Tempo" }, { "loop_reverse", "Looper: Rückwärts" }, { "loop_fade", "Looper: Ausblenden" }, { "loop_end", "Looper: Stopp am Loop-Ende" }, { "loop_arm", "Looper: Auto-Start" }, { "loop_save", "Looper: Loop sichern" }, { "loop_load", "Looper: Letzten Loop laden" },
    { "set_next", "Setlist: Schritt vor" }, { "set_prev", "Setlist: Schritt zurück" }, { "set_song_next", "Setlist: Nächster Song" }, { "set_song_prev", "Setlist: Voriger Song" }, { "set_start", "Setlist: Von vorn" }, { "set_value", "Setlist: Schritt nach CC-Wert" }, { "live_toggle", "Live-Ansicht an/aus" }, { "ab_switch", "A/B-Vergleich umschalten" },
    { "guitar_next", "Nächste Gitarre" }, { "guitar_sound", "Nächste Schalterstellung" },
    { "drum_toggle", "Drums: Start / Stopp" }, { "drum_next", "Drums: Nächster Groove" }, { "drum_prev", "Drums: Voriger Groove" }, { "drum_fill", "Drums: Fill spielen" },
    { "guitar_variant", "Nächste Gitarren-Variante" },
    { "boost", "Solo-Boost" }, { "raw_keep", "Raw: Rückblick sichern" }, { "song_play", "Song: Start / Stopp" }, { "neck_toggle", "Griffbrett an/aus" }, { "neck_next", "Griffbrett: nächste Lage" }, { "finder_take", "Sound-Finder: Diesen nehmen" }, { "video_record", "Video: Aufnahme / Stopp" },
    { "tune_toggle", "Virtuelles Tuning an/aus" }, { "midi_out", "Gitarre als MIDI an/aus" } };
static_assert(std::size(actions) == size_t(action::End - action::PresetPrev));
File customRoot;

// Regler eines Platzes: Name und Anzeige richten sich nach dem Baustein, der gerade dort sitzt.
struct SlotParam : AudioParameterFloat
{
    std::atomic<int>& type; int slot, knob;
    SlotParam(int s, int k, std::atomic<int>& t) : AudioParameterFloat(ParameterID(GlutkernProcessor::valueId(knobOf(s, k)), 1), "Platz " + String(s + 1) + " Regler " + String(k + 1), NormalisableRange<float>(0, 1), 0,
        AudioParameterFloatAttributes().withStringFromValueFunction([&t, k](float v, int) { const int ty = t; return ty >= 0 && k < (int) info(ty).k.size() ? info(ty).k[(size_t) k].text(v) : String(v, 2); })), type(t), slot(s), knob(k) {}
    String getName(int max) const override { const int t = type; return (t >= 0 && knob < (int) info(t).k.size() ? String(slot + 1) + " " + T(info(t).name) + ": " + T(info(t).k[(size_t) knob].name) : AudioParameterFloat::getName(200)).substring(0, max); }
};
struct SlotSwitch : AudioParameterBool
{
    std::atomic<int>& type; int slot; SlotSwitch(int s, std::atomic<int>& t) : AudioParameterBool(ParameterID(GlutkernProcessor::valueId(onOf(s)), 1), "Platz " + String(s + 1) + " an", false), type(t), slot(s) {}
    String getName(int max) const override { const int t = type; return (t >= 0 ? String(slot + 1) + " " + T(info(t).name) + ": " + T("An") : AudioParameterBool::getName(200)).substring(0, max); }
};
File orderFile(const File& dir) { return dir.getChildFile(".reihenfolge"); }
}

void library::setRoot(const File& f) { customRoot = f; }
File library::root()    { return customRoot != File() ? customRoot : File::getSpecialLocation(File::userMusicDirectory).getChildFile("Glutkern"); }
static File settingsFile() { return library::root().getChildFile("einstellungen.xml"); }
String settings::get(const String& k, const String& d) { auto x = parseXML(settingsFile()); return x ? x->getStringAttribute(k, d) : d; }
void settings::set(const String& k, const String& v) { auto x = parseXML(settingsFile()); if (! x) x = std::make_unique<XmlElement>("Einstellungen"); x->setAttribute(k, v); library::root().createDirectory(); x->writeTo(settingsFile()); }
void settings::loadLanguage() { lang::set(lang::indexOf(get("sprache", "en"))); }
File library::models()  { return root().getChildFile("Modelle"); }
File library::cabs()    { return root().getChildFile("Cabs"); }
File library::tones()   { return root().getChildFile("Klangprofile"); }
File library::folderOf(int t) { return t == TCab ? cabs() : t == TMatch ? tones() : models(); }
File library::loops()   { return root().getChildFile("Loops"); }
File library::presets() { return root().getChildFile("Presets"); }
File library::import(const File& s, const File& dir)
{
    dir.createDirectory(); if (s.isAChildOf(dir)) return s;
    auto d = dir.getChildFile(s.getFileName()); if (d.existsAsFile() && d.hasIdenticalContentTo(s)) return d;
    if (d.existsAsFile()) d = d.getNonexistentSibling(); return s.copyFileTo(d) ? d : s;
}
File library::resolve(const String& path, const File& dir)
{
    const bool mac = path.startsWithChar('/'), win = path.length() > 2 && path[1] == ':';      // ein Preset vom anderen System: den Ordner gibt es hier nicht, die Datei vielleicht schon
    if (path.isEmpty()) return {}; if (! File::isAbsolutePath(path) && ! mac && ! win) return dir.getChildFile(path);
    const auto f = File::isAbsolutePath(path) ? File(path) : named(path); if (f.existsAsFile()) return f; auto found = dir.findChildFiles(File::findFiles, true, f.getFileName()); return found.isEmpty() ? f : found[0];
}
String library::inPresets(const File& f) { return f.getRelativePathFrom(presets()).replaceCharacter(File::getSeparatorChar(), '/'); }
File library::named(const String& path)
{
    const bool win = path.length() > 2 && path[1] == ':'; auto p = win || path.startsWithChar('/') ? path : "/" + path;
   #if JUCE_WINDOWS
    return File::createFileWithoutCheckingPath(p.replaceCharacter('/', '\\'));
   #else
    return File::createFileWithoutCheckingPath(win ? "/" + p.replaceCharacter('\\', '/') : p);
   #endif
}
Array<File> library::audioFiles(const File& dir, const String& pat) { auto f = dir.findChildFiles(File::findFiles, true, pat); std::sort(f.begin(), f.end(), [](const File& a, const File& b) { return a.getFileName().compareNatural(b.getFileName()) < 0; }); return f; }
String library::prettyName(const File& f) { return f.getFileNameWithoutExtension().replaceCharacter('_', ' ').replace("  ", " ").trim(); }

const char* GlutkernProcessor::globalId(int g) { return globalIds[g]; }
String GlutkernProcessor::valueId(int v) { if (v >= MixBase) return mixIds[v - MixBase]; const int s = v / PerSlot, k = v % PerSlot; return "s" + String(s + 1).paddedLeft('0', 2) + (k == 0 ? "_on" : "_k" + String(k)); }

AudioProcessorValueTreeState::ParameterLayout GlutkernProcessor::layout()
{
    settings::loadLanguage(); AudioProcessorValueTreeState::ParameterLayout l;
    const auto num = [&l](const String& id, const String& name, float lo, float hi, float def, const String& unit, int dec = 1, float centre = 0)
    {
        NormalisableRange<float> r(lo, hi); if (centre > 0) r.setSkewForCentre(centre);
        l.add(std::make_unique<AudioParameterFloat>(ParameterID(id, 1), T(name), r, def, AudioParameterFloatAttributes().withLabel(unit).withStringFromValueFunction([unit, dec](float v, int) { if (std::abs(v) < 0.5f * std::pow(10.0f, float(-dec))) v = 0; return String(v, dec) + (unit.isEmpty() ? "" : " " + unit); })));
    };
    const auto sw = [&l](const String& id, const String& name, bool d) { l.add(std::make_unique<AudioParameterBool>(ParameterID(id, 1), T(name), d)); };
    const auto pick = [&l](const String& id, const String& name, StringArray c, int d) { for (auto& x : c) x = T(x); l.add(std::make_unique<AudioParameterChoice>(ParameterID(id, 1), T(name), c, d)); };
    StringArray nr; for (int i = 1; i <= NumScenes; ++i) nr.add(String(i));
    pick(globalIds[GInCh], "Eingangskanal", { "Eingang 1", "Eingang 2", "Eingang 1+2" }, 0); num(globalIds[GInGain], "Eingang", -24, 24, 0, "dB"); num(globalIds[GOutGain], "Ausgang", -40, 12, 0, "dB");
    pick(globalIds[GQuality], "Rechenaufwand", { "Voll", "Eco" }, 0); pick(globalIds[GScene], "Szene", nr, 0); sw(globalIds[GAutoLvl], "Auto-Pegel", true); num(globalIds[GLoopLvl], "Looper Pegel", -40, 6, 0, "dB");
    num(globalIds[GMorph], "Morph", 0, 100, 0, "%", 0); pick(globalIds[GMorphTo], "Morph-Ziel", nr, 1); num(globalIds[GTempo], "Songtempo", 40, 240, 120, "BPM", 0); sw(globalIds[GHostSync], "Tempo aus DAW", true); sw(globalIds[GSleep], "Ruhemodus bei Stille", false); sw(globalIds[GGate], "Globales Gate", false); num(globalIds[GGateThr], "Globales Gate Schwelle", -90, -20, -60, "dB"); num(globalIds[GGateRel], "Globales Gate Ausklang", 20, 600, 120, "ms", 0); sw(globalIds[GDenoise], "Rauschfilter", true); l.add(std::make_unique<AudioParameterInt>(ParameterID(globalIds[GTranspose], 1), T(globalNames[GTranspose]), -12, 12, 0, AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return (v > 0 ? "+" : "") + String(v) + " " + T("HT"); }))); sw(globalIds[GTunerMute], "Tuner schaltet stumm", true); num(globalIds[GMorphTime], globalNames[GMorphTime], 0, 30, 2, "s", 1, 3); sw(globalIds[GMorphAuto], globalNames[GMorphAuto], false);
    num(globalIds[GLoopFadeTime], globalNames[GLoopFadeTime], 0.5f, 20, 3, "s", 1, 5); num(globalIds[GLoopThr], globalNames[GLoopThr], -70, -10, -40, "dB", 0); sw(globalIds[GLoopSnap], globalNames[GLoopSnap], false);
    { const BoostSet b; sw(globalIds[GBoost], globalNames[GBoost], false); num(globalIds[GBoostDb], globalNames[GBoostDb], 0, 20, b.v[BoostDb], "dB"); num(globalIds[GBoostMid], globalNames[GBoostMid], 0, 12, b.v[BoostMid], "dB"); num(globalIds[GBoostBass], globalNames[GBoostBass], -12, 0, b.v[BoostBass], "dB"); pick(globalIds[GBoostPlace], globalNames[GBoostPlace], { "Vor dem Amp", "Nach dem Amp" }, int(b.v[BoostPlace])); num(globalIds[GBoostHall], globalNames[GBoostHall], 0, 12, b.v[BoostHall], "dB"); num(globalIds[GBoostFade], globalNames[GBoostFade], 0, 2000, b.v[BoostFade], "ms", 0, 200); }
    for (int s = 0; s < NumSlots; ++s) { l.add(std::make_unique<SlotSwitch>(s, types[s])); for (int k = 0; k < NumKnobs; ++k) l.add(std::make_unique<SlotParam>(s, k, types[s])); }
    const auto id = [](int v) { return String(mixIds[v - MixBase]); }; const auto nm = [](int v) { return U8(mixNames[v - MixBase]); };
    pick(id(SplitMode), nm(SplitMode), { "Beide", "Tief / hoch", "Nur A", "Nur B" }, 0); num(id(SplitFreq), nm(SplitFreq), 80, 4000, 500, "Hz", 0, 600); num(id(MixA), nm(MixA), -40, 12, 0, "dB"); num(id(PanA), nm(PanA), -100, 100, -40, "%", 0); num(id(MixB), nm(MixB), -40, 12, 0, "dB"); num(id(PanB), nm(PanB), -100, 100, 40, "%", 0);
    sw(id(InvB), nm(InvB), false); num(id(DelayB), nm(DelayB), 0, 30, 0, "ms"); num(id(SceneLvl), nm(SceneLvl), -12, 12, 0, "dB"); return l;
}

GlutkernProcessor::GlutkernProcessor(bool offline)
    : AudioProcessor(BusesProperties().withInput("Eingang", AudioChannelSet::stereo()).withOutput("Ausgang", AudioChannelSet::stereo())), apvts(*this, nullptr, "Glutkern", layout()), offlineOnly(offline)
{
    for (int i = 0; i < NumVals; ++i) { rv[i] = apvts.getRawParameterValue(valueId(i)); pv[i] = apvts.getParameter(valueId(i)); }
    for (int i = 0; i < NumGlobals; ++i) { rg[i] = apvts.getRawParameterValue(globalIds[i]); pg[i] = apvts.getParameter(globalIds[i]); }
    { const auto db1 = [](float v, int) { return String(v, 1) + " dB"; }; ampLevel = std::make_unique<AudioParameterFloat>(ParameterID("amp_level", 1), "amp_level", NormalisableRange<float>(-40, 12, 0.5f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction(db1)); }
    if (ampPossible()) { ampSaved = jlimit(-40.0f, 12.0f, settings::get("ausgang2_pegel", "0").getFloatValue()); ampLevel->setValue(ampLevel->convertTo0to1(ampSaved)); const auto m = settings::get("ausgang2"); setAmpOut(m == "seiten" ? AmpSides : m == "paar" ? AmpPair : AmpOff, false); }
    engine.hum.on = settings::get("brummen", "an") != "aus";
    favs.addLines(library::root().getChildFile("favoriten.txt").loadFileAsString()); favs.removeEmptyStrings();
    { auto p = Patch::standard(); p.haveTrims = true; for (auto& t : types) t = -1; apply(p, false); dirty = false; } for (auto* id : { "quality", "morph", "morph_to" }) apvts.addParameterListener(id, this); addListener(this); if (! offline) { loadMidi(); sets.recall({}, -1); startTimer(10); } guitars.load(); if (! offline) guitars.use(settings::get("gitarre"), false); if (wrapperType == wrapperType_Standalone && ! offline) enableVideo(); if (keyboardPossible()) keyboard.load(true);
}
GlutkernProcessor::~GlutkernProcessor() { backups.stop(); keyboard.setOn(false); finder.quit(); if (video) { video->share(nullptr); video->shut(); } if (mouth) mouth->want(false); remote.stop(); handy.stop(); stopTimer(); removeListener(this); for (auto* id : { "quality", "morph", "morph_to" }) apvts.removeParameterListener(id, this); ++shotId; ++abShot; ++gen; ++scanId; scanner.signalThreadShouldExit(); scanner.notify(); scanner.stopThread(20000); meter.removeAllJobs(true, 20000); pool.removeAllJobs(true, 20000); }
bool GlutkernProcessor::isBusesLayoutSupported(const BusesLayout& b) const { const auto i = b.getMainInputChannelSet(); return (b.getMainOutputChannelSet() == AudioChannelSet::stereo() || (ampPossible() && b.getMainOutputChannelSet().size() == 4)) && (i == AudioChannelSet::mono() || i == AudioChannelSet::stereo()); }
void GlutkernProcessor::put(RangedAudioParameter* p, float v) { const float n = p->convertTo0to1(v); if (std::abs(p->getValue() - n) > 1.0e-6f) p->setValueNotifyingHost(n); }
void GlutkernProcessor::setValue(int v, float r) { put(pv[v], r); }
void GlutkernProcessor::setGlobal(int g, float r) { put(pg[g], r); }

void GlutkernProcessor::setAmpOut(int m, bool remember)
{
    if (! ampPossible()) return; if (remember) settings::set("ausgang2", m == AmpSides ? "seiten" : m == AmpPair ? "paar" : "aus"); const bool was = ampMode != AmpOff, on = m != AmpOff; if (on && ! was && prepared) engine.enableDry(true);
    ampMode = m; if (on != was && prepared) { engine.dryOn = on; ++gen; rebuild(true); }
}

// ---- Graph bauen: nie im Audio-Thread
void GlutkernProcessor::prepareToPlay(double s, int b)
{
    { const ScopedLock sl(buildLock); sr = s; block = jmax(16, b); prepared = true; engine.dryOn = ampMode != AmpOff; engine.prepare(sr, block); const size_t room = ampPossible() ? (size_t) jmax(block, 8192) : 0; ampL.assign(room, 0); ampR.assign(room, 0); mover.prepare(sr); engine.cur.reset(); delete engine.pending.exchange(nullptr); }
    practice.prepare(s); coach.prepare(s); keyboard.prepare(s);
   #ifndef GK_TESTS
    if (! offlineOnly) remote.start(wrapperType == wrapperType_Standalone ? String("Glutkern") : PluginHostType().getHostDescription());
    if (! offlineOnly) handy.start();
   #endif
    lastSceneParam = -1; if (scanAt == 0 && scanId == 0) scanLevels(3000); studio.prepare(sr); guitars.prepare(sr);
    if (std::exchange(fresh, false)) { const auto fs = library::audioFiles(library::models(), "*.nam"); if (! fs.isEmpty()) for (int i = 0; i < NumSlots; ++i) if (current.slot[i].type == TNam && current.slot[i].file.isEmpty()) { current.slot[i].file = fs[0].getFullPathName(); requestMeasure(validScenes()); } }
    std::array<float, NumVals> v; for (int i = 0; i < NumVals; ++i) v[(size_t) i] = rv[i]->load(); build(gen, current, v, false, true); setLatencySamples(newLatency);
}
void GlutkernProcessor::rebuild(bool reuse)
{
    ++revision; if (! prepared) return; const int g = gen; std::array<float, NumVals> v; for (int i = 0; i < NumVals; ++i) v[(size_t) i] = rv[i]->load();
    pool.addJob([this, g, c = current, v, reuse] { if (g == gen) build(g, c, v, reuse, false); });
}
void GlutkernProcessor::build(int wanted, const Chain& c, std::array<float, NumVals> v, bool reuse, bool now)
{
    const ScopedLock sl(buildLock); if (! now && built == wanted) return;      // prepareToPlay hat diesen Stand inzwischen selbst gebaut: ein zweiter gleicher Graph gaebe nur eine kurze Luecke
    const bool eco = rg[GQuality]->load() > 0.5f; std::shared_ptr<Block> made[NumSlots];
    for (int s = 0; s < NumSlots; ++s)
    {
        const auto& q = c.slot[s]; if (q.type < 0) continue; if (! now && wanted != gen) return;      // schon wieder ueberholt
        const auto f = q.file.isEmpty() ? File() : library::resolve(q.file, library::folderOf(q.type)), f2 = q.file2.isEmpty() ? File() : library::resolve(q.file2, library::models());
        std::shared_ptr<Block> old; { const ScopedLock ll(liveLock); old = live[s]; }
        made[s] = reuse && liveReusable && old && old->type == q.type && old->file == f && old->file2 == f2 && old->sr == sr && old->max == block && (q.type != TNam || old->eco == eco) ? old : makeBlock(q.type, f, eco && q.type == TNam, sr, block, f2);
    }
    auto g = std::make_unique<Graph>(c, v.data(), sr, block, [&](int s) { return made[s]; }); g->mixSerial = wanted;
    std::shared_ptr<Block> second[NumSlots]; if (ampMode != AmpOff)      // Bausteine hinter der Box ein zweites Mal, siehe needsTwin
    {
        for (int s = 0; s < NumSlots; ++s) { const auto& q = c.slot[s]; if (! made[s] || ! needsTwin(c, s)) continue; std::shared_ptr<Block> old; { const ScopedLock ll(liveLock); old = twins[s]; } second[s] = reuse && liveReusable && made[s] == live[s] && old && old->type == q.type && old->file == made[s]->file && old->sr == sr && old->max == block ? old : makeBlock(q.type, made[s]->file, eco && q.type == TNam, sr, block, made[s]->file2); }
        g->addDry(block, [&](int s) { return second[s]; });
    }
    const int a = active; g->trimDb = outTrim(trims[a], v[SceneLvl]); newLatency = g->latency;
    { const ScopedLock ll(liveLock); for (int s = 0; s < NumSlots; ++s) { live[s] = made[s]; twins[s] = second[s]; } } liveReusable = true;
    if (now) { engine.cur = std::move(g); delete engine.pending.exchange(nullptr); } else engine.offer(std::move(g)); built = wanted;
}
void GlutkernProcessor::waitBuilt() { for (int i = 0; i < 1500 && busy(); ++i) Thread::sleep(4); }
File GlutkernProcessor::blockFile(int s) const { return current.slot[s].file.isEmpty() ? File() : library::resolve(current.slot[s].file, library::folderOf(current.slot[s].type)); }
String GlutkernProcessor::blockError(int s) const { const ScopedLock l(liveLock); return live[s] && live[s]->type == current.slot[s].type ? (live[s]->type == TTalk && ! micFree && roundToInt(info(TTalk).k[1].value(rv[knobOf(s, 1)]->load())) == Talk::Voice ? T("Für die Stimme fehlt ein freier Eingang (Gitarre nicht auf 1+2)") : live[s]->error) : String(); }
bool GlutkernProcessor::mouthShape(int s, float& open, float& wide) const { const ScopedLock l(liveLock); if (! live[s] || live[s]->type != TTalk) return false; const auto& t = static_cast<TalkBlock&>(*live[s]).t; open = t.open; wide = t.wide; return true; }
void GlutkernProcessor::synthFeel(int s, int from, int to)
{
    for (int k : { (int) SyAttack, (int) SyRelease, (int) SyGlide }) { const auto& q = info(TSynth).k[(size_t) k]; if (auto* x = value(knobOf(s, k)); std::abs(x->getValue() - q.norm(SynthGuitar::feel(from, k))) < 0.002f) { x->beginChangeGesture(); x->setValueNotifyingHost(q.norm(SynthGuitar::feel(to, k))); x->endChangeGesture(); } }
}
bool GlutkernProcessor::sustainState(int s, float& held, float& howl) const { const ScopedLock l(liveLock); if (! live[s] || live[s]->type != TSustain) return false; const auto& x = static_cast<SustainBlock&>(*live[s]).s; held = x.showHold; howl = x.showHowl; return true; }
int GlutkernProcessor::synthKeys(int s) const { const ScopedLock l(liveLock); return live[s] && live[s]->type == TSynth ? static_cast<SynthBlock&>(*live[s]).v.keys() : 0; }
bool GlutkernProcessor::harmonyNotes(int s, int& heard, int& one, int& two) const { const ScopedLock l(liveLock); if (! live[s] || live[s]->type != THarm) return false; const auto& h = static_cast<HarmBlock&>(*live[s]).h; heard = h.heard; one = h.sung[0]; two = h.sung[1]; return true; }
float GlutkernProcessor::blockLevel(int s) const { const ScopedLock l(liveLock); return live[s] ? live[s]->meter.load() : 0.0f; }
String GlutkernProcessor::status() const { for (int s = 0; s < NumSlots; ++s) if (current.slot[s].type >= 0) { const auto e = blockError(s); if (e.isNotEmpty()) return e; } return {}; }
void GlutkernProcessor::parameterChanged(const String& id, float v)
{
    if (id == "quality") reloadWanted = true; else if (id == "morph_to") aim = roundToInt(v);
    else if (v > 0.01f) { rideCancel = true; dialDown = false; }      // Morph-Regler von Hand oder per Pedal bewegt: er uebernimmt
}

// ---- Kette aendern. Jede Aenderung laeuft ueber einen vollstaendigen Zwischenstand, damit Szenen, Undo und Audio zusammenpassen.
Patch GlutkernProcessor::patch()
{
    syncScene(); storeScene(shown); Patch p; p.chain = current; p.scene = shown; p.name = presetName; p.bpm = rg[GTempo]->load();
    for (int s = 0; s < NumScenes; ++s) { p.valid[s] = sceneValid[s]; p.trim[s] = trims[s]; p.sceneName[s] = names[s]; if (p.valid[s]) for (int i = 0; i < NumVals; ++i) p.v[s][i] = sceneVal[s][i]; } p.haveTrims = ! trimsDue; for (int i = 0, k = 0; i < NumMoves; ++i) if (const auto m = moves.get(i); m.used()) p.move[k++] = m; p.even = p.haveTrims && trimsEven; p.tune = tune(); p.boostOwn = ownBoost; if (ownBoost) for (int i = 0; i < NumBoost; ++i) p.boost[i] = rg[GBoostDb + i]->load(); return p;
}
void GlutkernProcessor::apply(const Patch& next, bool reuse)
{
    Patch p(next); p.tidyMoves(); rideCancel = true; ++gen; ++shotId; for (int i = 0; i < NumMoves; ++i) moves.set(i, p.move[i]); const bool newNames = [&] { for (int i = 0; i < NumSlots; ++i) if (types[i] != p.chain.slot[i].type) return true; return false; }();
    current = p.chain; for (int i = 0; i < NumSlots; ++i) types[i] = current.slot[i].type; takeBoost(p); putTune(p.tune); checkGuitar();
    for (int s = 0; s < NumScenes; ++s) { sceneValid[s] = false; names[s] = p.sceneName[s]; trims[s] = p.trim[s]; for (int i = 0; i < NumVals; ++i) sceneVal[s][i] = p.valid[s] ? p.v[s][i] : p.v[p.scene][i]; sceneValid[s] = p.valid[s]; }
    for (int i = 0; i < NumVals; ++i) put(pv[i], p.v[p.scene][i]);
    active = p.scene; shown = p.scene; put(pg[GScene], float(p.scene)); if (newNames) updateHostDisplay(ChangeDetails().withParameterInfoChanged(true)); rebuild(reuse); trimsDue = false; trimsEven = p.even; if (! p.haveTrims) requestMeasure(validScenes());
}
// ---- Virtuelles Tuning
void GlutkernProcessor::putTune(const Tune& n) { Tune t(n); t.tidy(); tuneMode = t.mode; tuneLimit = t.limit; tuneChords = t.chords; if (t.mode > 0) lastTune = t.mode; }
void GlutkernProcessor::setTune(Tune t) { t.tidy(); if (t == tune()) return; const auto now = Time::getMillisecondCounter(); if (t.mode != tuneMode || t.chords != tuneChords || now - limitMoved > 800) remember(); limitMoved = now; putTune(t); dirty = true; }
void GlutkernProcessor::toggleTune() { auto t = tune(); t.mode = t.mode > 0 ? 0 : lastTune; setTune(t); }
void GlutkernProcessor::checkGuitar() { bool other = false; if (const auto* g = guitars.active()) { other = g->tuning.size() != 6; for (int s = 0; s < 6 && ! other; ++s) other = g->tuning[(size_t) s] != playedNote(s); } tuneRest = other; }
// ---- Solo-Boost
void GlutkernProcessor::takeBoost(const Patch& p)
{
    if (std::exchange(dropBoost, false)) { put(pg[GBoost], 0); for (auto& k : pressed) k.on = false; }      // ein anderes Preset faengt ohne Boost an
    if (p.boostOwn && ! ownBoost) for (int i = 0; i < NumBoost; ++i) allBoost[i] = rg[GBoostDb + i]->load();
    if (p.boostOwn || ownBoost) for (int i = 0; i < NumBoost; ++i) put(pg[GBoostDb + i], p.boostOwn ? p.boost[i] : allBoost[i]); ownBoost = p.boostOwn;
}
void GlutkernProcessor::setBoostOwn(bool own)      // eigene Werte beginnen bei den allgemeinen
{
    if (own == ownBoost) return; remember(); Patch p; p.boostOwn = own; for (int i = 0; i < NumBoost; ++i) p.boost[i] = rg[GBoostDb + i]->load(); takeBoost(p); dirty = true;
}
void GlutkernProcessor::boostKey(int from, bool down, double t)
{
    auto& k = pressed[from]; if (down) { k.on = ! boostOn(); k.at = t; put(pg[GBoost], k.on ? 1.0f : 0.0f); } else if (std::exchange(k.on, false) && t - k.at >= 0.35) put(pg[GBoost], 0);
}
void GlutkernProcessor::boostMidi(float v, double t, int uid)
{
    int mode = midi::Press; for (auto& m : mapping) if (m.uid == uid) mode = m.mode;
    if (mode == midi::TapHold) boostKey(KeyMidi, v > 0, t); else put(pg[GBoost], (mode == midi::Hold ? v > 0.5f : ! boostOn()) ? 1.0f : 0.0f);
}
// Ein Schritt merkt sich auch, zu welchem Preset er gehoert: so holt Rueckgaengig nach einem Presetwechsel den alten Sound zurueck.
ValueTree GlutkernProcessor::snapshot() { auto t = patch().toTree(); t.setProperty("datei", presetFile.getFullPathName(), nullptr); t.setProperty("bank", bank, nullptr); return t; }
void GlutkernProcessor::restore(const ValueTree& t)
{
    const auto p = Patch::fromTree(t); const auto path = t["datei"].toString(); const File f = path.isEmpty() ? File() : File(path); const bool same = f == presetFile && p.name == presetName;
    presetFile = f; presetName = p.name; bank = t["bank"].toString(); ++gen; if (! same && p.bpm > 0) put(pg[GTempo], float(jlimit(40.0, 240.0, p.bpm))); apply(p, same); dirty = true;
}
void GlutkernProcessor::remember()
{
    if (held.isValid()) return; past.push_back(snapshot()); if (past.size() > 80) past.erase(past.begin()); future.clear();
}
void GlutkernProcessor::undo() { if (held.isValid()) { stopHearing(); return; } if (past.empty()) return; future.push_back(snapshot()); auto t = past.back(); past.pop_back(); restore(t); }
void GlutkernProcessor::redo() { if (held.isValid()) { stopHearing(); return; } if (future.empty()) return; past.push_back(snapshot()); auto t = future.back(); future.pop_back(); restore(t); }
void GlutkernProcessor::edited() { dirty = true; requestMeasure(validScenes()); }
int GlutkernProcessor::addBlock(int type, int lane, int index, const File& f)
{
    if (current.freeSlot() < 0) return -1; remember(); auto p = patch(); const int s = p.chain.freeSlot(); p.chain.slot[s] = { type, f == File() ? String() : f.getFullPathName() }; p.chain.insert(s, lane, index); for (auto& x : p.v) Patch::slotDefaults(x, s, type); apply(p, true); edited(); return s;
}
void GlutkernProcessor::removeBlock(int s) { if (current.slot[s].type < 0) return; remember(); auto p = patch(); p.chain.remove(s); p.chain.slot[s] = {}; p.dropMoves(s); apply(p, true); edited(); }
void GlutkernProcessor::moveBlock(int s, int lane, int index)
{
    const int l0 = current.laneOf(s), i0 = current.indexOf(s); if (l0 < 0) return; if (l0 == lane && index > i0) --index; if (l0 == lane && index == i0) return;
    remember(); auto p = patch(); p.chain.remove(s); p.chain.insert(s, lane, index); apply(p, true); edited();
}
int GlutkernProcessor::duplicateBlock(int s)
{
    if (current.slot[s].type < 0 || current.freeSlot() < 0) return -1; remember(); auto p = patch(); const int d = p.chain.freeSlot(); p.chain.slot[d] = p.chain.slot[s]; p.chain.insert(d, p.chain.laneOf(s), p.chain.indexOf(s) + 1); for (auto& x : p.v) for (int i = 0; i < PerSlot; ++i) x[onOf(d) + i] = x[onOf(s) + i];
    for (int i = 0; i < NumMoves; ++i) if (const int k = moves.get(i).val - onOf(s); k > 0 && k < PerSlot) for (auto& m : p.move) if (! m.used()) { m = moves.get(i); m.val = onOf(d) + k; break; }
    apply(p, true); edited(); return d;
}
void GlutkernProcessor::changeType(int s, int type) { if (current.slot[s].type == type) return; remember(); auto p = patch(); p.chain.slot[s] = { type, {} }; p.dropMoves(s); for (auto& x : p.v) Patch::slotDefaults(x, s, type); apply(p, true); edited(); }
File GlutkernProcessor::blockFile2(int s) const { return current.slot[s].file2.isEmpty() ? File() : library::resolve(current.slot[s].file2, library::models()); }
// Zweites Modell eines NAM-Amps. Neu dazugekommen steht die Blende in dieser Szene auf der Mitte, die anderen Szenen klingen weiter wie bisher.
void GlutkernProcessor::setFile2(int s, const File& f)
{
    if (current.slot[s].type != TNam || (current.slot[s].file.isEmpty() && f != File())) return; remember(); auto p = patch(); auto& q = p.chain.slot[s]; const bool had = q.file2.isNotEmpty(); q.file2 = f == File() ? String() : f.getFullPathName(); const int k = knobOf(s, NamBlend);
    if (! had || f == File()) { for (auto& x : p.v) x[k] = 0; if (f != File()) p.v[p.scene][k] = info(TNam).k[NamBlend].norm(50); } apply(p, true); edited();
}
void GlutkernProcessor::swapFiles(int s) { if (current.slot[s].type != TNam || current.slot[s].file2.isEmpty()) return; remember(); auto p = patch(); std::swap(p.chain.slot[s].file, p.chain.slot[s].file2); for (auto& x : p.v) x[knobOf(s, NamBlend)] = 1 - x[knobOf(s, NamBlend)]; apply(p, true); edited(); }
// ---- TONE3000
t3k::Service& GlutkernProcessor::tones() { if (! toneService) toneService = std::make_unique<t3k::Service>(library::models().getChildFile("TONE3000")); return *toneService; }
void GlutkernProcessor::openTones() { tones().open(settings::get("tone3000")); }
void GlutkernProcessor::setTonesKey(const String& k) { settings::set("tone3000", k); tones().open(k); }
void GlutkernProcessor::fetchTone(int s, bool second, const t3k::Model& m) { if (tones().state().loading != 0) return; toneGoal = { s, second, presetFile, presetName }; tones().download(m); }
void GlutkernProcessor::tonesArrived()      // das Netz kann dauern: nur einsetzen, wenn der Platz noch derselbe Amp im selben Preset ist
{
    t3k::Service::Arrival a; if (! toneService || ! toneService->take(a) || a.failed) return; const auto g = std::exchange(toneGoal, {}); const int t = isPositiveAndBelow(g.slot, NumSlots) ? current.slot[g.slot].type : -1;
    const bool same = g.preset == presetFile && g.name == presetName, fits = g.second ? t == TNam && current.slot[g.slot].file.isNotEmpty() : t == TNam || t == TTube; if (! same || ! fits) { toneService->say(T("Geladen. Du findest das Modell in der Liste der NAM-Aufnahmen.")); return; }
    if (g.second) setFile2(g.slot, a.file); else { if (t != TNam) changeType(g.slot, TNam); setFile(g.slot, a.file); } toneService->say(T(g.second ? "Als Modell B eingesetzt: " : "Eingesetzt: ") + library::prettyName(a.file));
}
void GlutkernProcessor::setFile(int s, const File& f) { remember(); auto p = patch(); p.chain.slot[s].file = f == File() ? String() : f.getFullPathName(); if (f == File()) p.chain.slot[s].file2.clear(); apply(p, true); edited(); }
void GlutkernProcessor::resetBlock(int s) { remember(); for (int k = 0; k < NumKnobs; ++k) { const auto& q = info(current.slot[s].type).k; if (k < (int) q.size()) put(pv[knobOf(s, k)], q[(size_t) k].norm(q[(size_t) k].def)); } edited(); }
bool GlutkernProcessor::setSplit(bool on)
{
    if (on == current.split) return true; remember(); auto p = patch(); bool room = true; const auto grab = [&p](int s) { Stash k; k.slot = p.chain.slot[s]; for (int c = 0; c < NumScenes; ++c) std::copy(p.v[c] + onOf(s), p.v[c] + onOf(s) + PerSlot, k.v[c]); return k; };
    if (on)     // Amp samt Box wandert in Weg A, alles danach hinter die Mischung
    {
        p.chain.split = true; auto& pre = p.chain.lane[Pre]; size_t a = pre.size(); for (size_t i = 0; i < pre.size(); ++i) if (info(p.chain.slot[pre[i]].type).cat == CatAmp) { a = i; break; }
        if (a < pre.size()) { size_t e = a + 1; while (e < pre.size() && info(p.chain.slot[pre[e]].type).cat == CatCab) ++e; p.chain.lane[LaneA].assign(pre.begin() + (long) a, pre.begin() + (long) e); std::vector<int> rest(pre.begin() + (long) e, pre.end()); p.chain.lane[Post].insert(p.chain.lane[Post].begin(), rest.begin(), rest.end()); pre.resize(a); }
        // Weg B faengt nie leer an: der zuletzt abgeschaltete kommt zurueck, sonst werden Amp und Box aus Weg A kopiert.
        if (p.chain.lane[LaneB].empty())
        {
            auto want = stash; if (want.empty()) for (int s : p.chain.lane[LaneA]) want.push_back(grab(s)); int left = 0; for (auto& s : p.chain.slot) left += s.type < 0; room = (int) want.size() <= left;
            if (room) for (auto& k : want) { const int d = p.chain.freeSlot(); p.chain.slot[d] = k.slot; p.chain.lane[LaneB].push_back(d); for (int c = 0; c < NumScenes; ++c) std::copy(k.v[c], k.v[c] + PerSlot, p.v[c] + onOf(d)); }
        }
    }
    else
    {
        auto& l = p.chain.lane; stash.clear();
        if (! l[LaneA].empty() && ! l[LaneB].empty())     // zwei Amps hintereinander will niemand: Weg A bleibt, Weg B wird fuer das naechste Einschalten aufgehoben
        {
            bool same = l[LaneA].size() == l[LaneB].size(); for (size_t i = 0; same && i < l[LaneA].size(); ++i) { const auto a = grab(l[LaneA][i]), b = grab(l[LaneB][i]); same = a.slot.type == b.slot.type && a.slot.file == b.slot.file && a.slot.file2 == b.slot.file2; for (int c = 0; c < NumScenes; ++c) for (int k = 0; k < PerSlot; ++k) same = same && std::abs(a.v[c][k] - b.v[c][k]) < 1e-5f; }
            for (int s : std::vector<int>(l[LaneB])) { if (! same) stash.push_back(grab(s)); p.chain.remove(s); p.chain.slot[s] = {}; p.dropMoves(s); }
        }
        for (int k : { (int) LaneA, (int) LaneB, (int) Post }) { l[Pre].insert(l[Pre].end(), l[k].begin(), l[k].end()); l[k].clear(); } p.chain.split = false;
    }
    apply(p, true); edited(); return room;
}

// ---- Bewegte Regler
bool GlutkernProcessor::movable(int v) const { return canMove(v, v >= 0 && v < MixBase ? current.slot[v / PerSlot].type : -1); }
int GlutkernProcessor::moveOf(int v) const { for (int i = 0; i < NumMoves; ++i) if (v >= 0 && moves.get(i).val == v) return i; return -1; }
void GlutkernProcessor::setMove(int i, Move m) { if (! isPositiveAndBelow(i, NumMoves) || (m.used() && ! movable(m.val))) return; m.tidy(); if (moves.get(i) == m) return; moves.set(i, m); dirty = true; }
int GlutkernProcessor::addMove(int v, int source)
{
    if (! movable(v)) return -1; int i = 0; while (i < NumMoves && moves.get(i).used()) ++i; if (i == NumMoves) return -1; remember(); Move m; m.val = v; m.source = source; if (source != Move::Lfo) m.way = Move::Softer; setMove(i, m); return i;
}
void GlutkernProcessor::removeMove(int i) { if (! isPositiveAndBelow(i, NumMoves) || ! moves.get(i).used()) return; remember(); moves.set(i, Move()); dirty = true; }      // die Luecke bleibt, sonst faengt der LFO der naechsten von vorn an
float GlutkernProcessor::movedTo(int v) const { const int i = moveOf(v); return i < 0 ? -1.0f : mover.now[i].load(); }
Range<float> GlutkernProcessor::moveReach(int v) const
{
    float lo = 0, hi = 0; for (int i = 0; i < NumMoves; ++i) if (const auto m = moves.get(i); m.val == v && m.on && (m.scenes >> active & 1)) { const float d = m.depth; if (m.source != Move::Lfo || m.way == Move::Up) hi += d; else if (m.way == Move::Down) lo -= d; else { lo -= d / 2; hi += d / 2; } } return { lo, hi };
}
void GlutkernProcessor::touched() { const double t = Time::getMillisecondCounterHiRes(); if (t - lastRemember > 700) remember(); lastRemember = t; }

// ---- Szenen
void GlutkernProcessor::storeScene(int s) { for (int i = 0; i < NumVals; ++i) sceneVal[s][i] = rv[i]->load(); sceneValid[s] = true; }
void GlutkernProcessor::setScene(int s) { if (isPositiveAndBelow(s, NumScenes)) { active = s; rideCancel = true; syncScene(); } }
void GlutkernProcessor::syncScene()
{
    const int to = active, from = shown; if (to == from) return; storeScene(from);
    if (! sceneValid[to]) { trims[to] = trims[from].load(); storeScene(to); }      // neue Szene startet als Kopie
    for (int i = 0; i < NumVals; ++i) put(pv[i], sceneVal[to][i]); shown = to; put(pg[GScene], float(to));
}
// ---- Morph
void GlutkernProcessor::aimAt(int s, bool audio) { if (! isPositiveAndBelow(s, NumScenes)) return; aim = s; if (audio) push(EvAim, s, 0, 0, 0); else put(pg[GMorphTo], float(s)); if (rg[GMorphAuto]->load() > 0.5f) morph(s); }
bool GlutkernProcessor::morphAction(int t, float v, bool audio)
{
    if (t == action::MorphGo) morph(MorphStart); else if (t == action::MorphBack) morph(MorphReturn); else if (t == action::MorphToByValue) aimAt(roundToInt(v * 127), audio); else if (t >= action::MorphTo1 && t <= action::MorphTo8) aimAt(t - action::MorphTo1, audio);
    else if (t == action::MorphToPrev || t == action::MorphToNext) { const int d = t == action::MorphToNext ? 1 : NumScenes - 1; for (int k = 1, s = aim; k < NumScenes; ++k) { s = (s + d) % NumScenes; if (s != active && sceneValid[s]) { aimAt(s, audio); break; } } }   // nur benutzte Szenen, nie die aktive
    else return false; return true;
}
void GlutkernProcessor::blendTo(float* v, float& tr, float w, int to) const
{
    const bool liveOne = to == active && to == shown; const auto at = [&](int i) { return (liveOne ? *rv[i] : sceneVal[to][i]).load(std::memory_order_relaxed); };
    for (int s = 0; s < NumSlots; ++s) { const int ty = types[s]; if (ty < 0) continue; const auto& k = info(ty).k; if (w >= 0.5f) v[onOf(s)] = at(onOf(s)); for (size_t i = 0; i < k.size(); ++i) { const int x = knobOf(s, (int) i); const float t = at(x); if (k[i].choices) { if (w >= 0.5f) v[x] = t; } else v[x] += w * (t - v[x]); } }
    for (int i = MixBase; i < NumVals; ++i) { const float t = at(i); if (i == SplitMode || i == InvB) { if (w >= 0.5f) v[i] = t; } else v[i] += w * (t - v[i]); } tr += w * (trims[to] - tr);
}
void GlutkernProcessor::mixed(float* v, float& tr) const
{
    const int a = active; const bool tab = a != shown && sceneValid[a]; for (int i = 0; i < NumVals; ++i) v[i] = (tab ? sceneVal[a][i] : *rv[i]).load(std::memory_order_relaxed); tr = trims[sceneValid[a] || a == shown ? a : shown.load()];
    if (ride.on) { for (int s = 0; s < NumSlots; ++s) if (types[s] >= 0) std::copy(ride.base + onOf(s), ride.base + onOf(s) + PerSlot, v + onOf(s)); std::copy(ride.base + MixBase, ride.base + NumVals, v + MixBase); tr = ride.trim; blendTo(v, tr, ride.pos, ride.to); return; }
    const float w = dialDown ? 0.0f : rg[GMorph]->load() * 0.01f; const int to = int(rg[GMorphTo]->load()); if (w > 0.001f && to != a && sceneValid[to]) blendTo(v, tr, w, to);
}
void GlutkernProcessor::moveKnobs(float* v, int n, double bpm)
{
    Move m[NumMoves]; for (int i = 0; i < NumMoves; ++i) m[i] = moves.get(i); int from = active, to = from; float w = 0;      // zwischen zwei Szenen geht eine Bewegung mit dem Morph ein und aus
    if (ride.on) { from = ride.from; to = ride.to; w = ride.pos; } else if (const int t = int(rg[GMorphTo]->load()); ! dialDown && t != from && sceneValid[t]) { to = t; w = rg[GMorph]->load() * 0.01f; }
    mover.run(m, v, n, bpm, [&](int s) { return float(s >> from & 1) * (1 - w) + float(s >> to & 1) * w; });
}
void GlutkernProcessor::rideBegin()
{
    if (rideCancel.exchange(false) || (ride.on && active != ride.from)) { ride.on = false; rideTo = -1; }      // Szene von Hand gewaehlt, Preset geladen oder Morph-Regler bewegt
    const int ask = rideAsk.exchange(-1), a = active; if (ask < 0) return;
    const int to = ask < NumScenes ? ask : ask == MorphStart ? aim.load() : ride.on ? (ride.to == a ? aim.load() : a) : a != aim ? aim.load() : home.load();
    if (to < 0 || (to != a && ! sceneValid[to]) || (ride.on ? ride.to == to : to == a)) return;      // leere Szene, schon dort oder schon unterwegs
    float v[NumVals], tr; mixed(v, tr); std::copy(v, v + NumVals, ride.base); ride.trim = tr; ride.on = true; ride.from = a; ride.to = to; ride.pos = 0;      // startet beim gerade klingenden Zwischenstand
    if (to != a) home = a; if (rg[GMorph]->load() > 0) dialDown = true; ridePos = 0; rideTo = to;
}
void GlutkernProcessor::rideStep(int n) { if (! ride.on) return; const float t = rg[GMorphTime]->load(); ride.pos = t < 0.001f ? 1.0f : jmin(1.0f, ride.pos + float(n / (sr * t))); ridePos = ride.pos; }
void GlutkernProcessor::rideEnd() { if (! ride.on || ride.pos < 1) return; ride.on = false; rideTo = -1; int from = ride.from; if (! rideCancel) active.compare_exchange_strong(from, ride.to); }
void GlutkernProcessor::renameScene(int s, const String& n) { names[s] = n.trim(); dirty = true; }
void GlutkernProcessor::copyScene(int a, int b) { if (a == b) return; remember(); auto p = patch(); std::copy(p.v[a], p.v[a] + NumVals, p.v[b]); p.valid[b] = true; p.trim[b] = p.trim[a]; apply(p, true); dirty = true; }
void GlutkernProcessor::clearScene(int s) { if (s == shown) return; remember(); sceneValid[s] = false; names[s].clear(); dirty = true; }

// ---- Lautstaerkeabgleich
bool GlutkernProcessor::measure(Patch& p, uint32 mask, double sr, bool eco, float inDb, const std::function<bool()>& stop)
{
    std::shared_ptr<Block> b[NumSlots]; const int bl = 512; for (int s = 0; s < NumSlots; ++s) if (p.chain.slot[s].type >= 0) { if (stop()) return false; const auto& q = p.chain.slot[s]; b[s] = makeBlock(q.type, q.file.isEmpty() ? File() : library::resolve(q.file, library::folderOf(q.type)), eco, sr, bl, q.file2.isEmpty() ? File() : library::resolve(q.file2, library::models())); }
    for (int k = 0; k < NumScenes; ++k) if (mask >> k & 1)
    {
        if (stop()) return false; for (auto& x : b) if (x) { x->reset(); x->first = true; x->quietIn = x->quietOut = 0; }
        Graph g(p.chain, p.v[k], sr, bl, [&](int s) { return b[s]; }); g.v[SceneLvl] = 0; const float lufs = measureLoudness(g, sr, bl, p.bpm > 0 ? p.bpm : 120, inDb); p.trim[k] = lufs > -80 ? jlimit(-30.0f, 30.0f, pegel::Ziel - lufs) : 0.0f;
    }
    return ! stop();
}
void GlutkernProcessor::requestMeasure(uint32 mask)
{
    trimsDue = true; if (rg[GAutoLvl]->load() < 0.5f && abSide < 0) return; const int id = shotId; const bool eco = rg[GQuality]->load() > 0.5f;
    auto p = std::make_shared<Patch>(patch()); meter.addJob([this, p, mask, id, eco, in = rg[GInGain]->load(), s = sr] { const auto stop = [&] { return id != shotId; }; if (! stop() && measure(*p, mask, s, eco, in, stop)) { for (int k = 0; k < NumScenes; ++k) if (mask >> k & 1) trims[k] = p->trim[k]; if (id == shotId) { trimsEven = true; trimsDue = false; } } });
}
void GlutkernProcessor::measureNow(uint32 mask) { ++shotId; auto p = patch(); measure(p, mask, sr, rg[GQuality]->load() > 0.5f, rg[GInGain]->load(), [] { return false; }); for (int k = 0; k < NumScenes; ++k) if (mask >> k & 1) trims[k] = p.trim[k]; if ((validScenes() & ~mask) == 0) { trimsEven = true; trimsDue = false; } }
void GlutkernProcessor::audioProcessorParameterChangeGestureBegin(AudioProcessor*, int i) { const double t = Time::getMillisecondCounterHiRes(); const bool mine = i >= NumGlobals || (ownBoost && ownKnob(i)); if (mine && t - lastRemember > 700) remember(); if (mine) lastRemember = t; }
void GlutkernProcessor::audioProcessorParameterChangeGestureEnd(AudioProcessor*, int i) { if (i >= NumGlobals) { dirty = true; if (i - NumGlobals != SceneLvl) { ++shotId; requestMeasure(validScenes()); } } else if (ownBoost && ownKnob(i)) dirty = true; else if (i == GAutoLvl || (i == GInGain && rg[GAutoLvl]->load() > 0.5f)) { ++shotId; requestMeasure(validScenes()); scanLevels(2000); } else if (i == GMorphTo && rg[GMorphAuto]->load() > 0.5f) morph(int(rg[GMorphTo]->load())); }

// ---- Ablauf im Nachrichten-Thread
// Was die Infoleiste am Stream Deck ausser dem Looper zeigen kann. Gesendet wird nur, was sich geaendert hat.
void GlutkernProcessor::showRemote()
{
    auto* o = new DynamicObject(); const var v(o); const auto part = [&](int s) { return names[s].isEmpty() ? String() : names[s]; };
    o->setProperty("preset", presetName.isEmpty() ? T("Neuer Sound") : presetName); o->setProperty("scene", scene()); o->setProperty("part", part(scene())); o->setProperty("h", T("H"));
    o->setProperty("bpm", roundToInt(tempo() * 10) / 10.0); o->setProperty("metro", practice.metronomeOn()); o->setProperty("drums", practice.drumsOn()); o->setProperty("boost", boostOn()); o->setProperty("raw", studio.rec.recording() ? int(studio.rec.seconds()) : -1);
    if (sets.running()) { auto* q = new DynamicObject(); q->setProperty("i", sets.index()); q->setProperty("n", sets.size()); o->setProperty("set", var(q)); }
    if (const int to = morphingTo(); isPositiveAndBelow(to, NumScenes)) { auto* q = new DynamicObject(); q->setProperty("to", to); q->setProperty("part", part(to)); q->setProperty("pos", roundToInt(morphPos() * 100)); o->setProperty("morph", var(q)); }
    remote.show(v);
}
// Die Kamera folgt dem Sound: an, solange eine Talkbox auf „Kamera“ steht. Zwei Sekunden Nachlauf, damit sie beim Durchschalten nicht jedes Mal neu startet.
bool GlutkernProcessor::mouthAsked() const { for (int s = 0; s < NumSlots; ++s) if (current.slot[s].type == TTalk && roundToInt(info(TTalk).k[1].value(rv[knobOf(s, 1)]->load())) == Talk::Cam) return true; return false; }
void GlutkernProcessor::followMouth()
{
    if (! mouth) return; mouth->tick(); if (++mouthTick % 10) return; const bool w = mouthAsked(); mouthIdle = w ? 0 : mouthIdle + 1; if (w) mouth->want(true); else if (mouthIdle > 20) mouth->want(false);
    const bool page = video->isOpen(); if (page) mouth->lend(true); video->share(page && mouth->running() ? &mouth->guest() : nullptr); if (! page) mouth->lend(false);
}
void GlutkernProcessor::timerCallback()
{
    followMouth();
    if (ampPossible() && ++ampTick % 100 == 0) if (const float v = ampLevel->convertFrom0to1(ampLevel->getValue()); std::abs(v - ampSaved) > 0.01f) { ampSaved = v; settings::set("ausgang2_pegel", String(v, 1)); }
    if (keyboard.isOn() && ++keyboardTick % 100 == 0) keyboard.guardInput();
    practice.tick(); songs.tick(); cues.publish(songs.plan(), gen); if (int c = cueBoost; c >= 0) { put(pg[GBoost], float(c)); cueBoost.compare_exchange_strong(c, -1); } if (! offlineOnly) { handy.tick(); backups.tick(); } match.tick(); finder.tick(); guitars.poll(); if (! offlineOnly) coach.tick();
    pollScan(); remote.level = rg[GLoopLvl]->load(); if (const int k = remote.levelSteps.exchange(0)) setGlobal(GLoopLvl, jlimit(-40.0f, 6.0f, remote.level + 2.0f * float(k)));
    if (const int w = remote.wishes.exchange(0)) { if (w & Remote::Snap) setGlobal(GLoopSnap, globalNow(GLoopSnap) > 0.5f ? 0.0f : 1.0f); if (w & Remote::Save) perform(action::LoopSave); if (w & Remote::Load) perform(action::LoopLoad); if (w & Remote::BoostDown) boostKey(KeyDeck, true); if (w & Remote::BoostUp) boostKey(KeyDeck, false); }
    if (remote.connected && ++remoteTick % 5 == 0) showRemote();      // alle 50 ms, solange das Plugin da ist
    loops.clean(); if (const bool has = engine.looper.state != Looper::Empty; has != hadLoop) { hadLoop = has; if (! has) loops.scan(library::loops()); }
    checkGuitar(); if (const int s = transpose()) lastShift = s; engine.clean(); studio.poll(); tonesArrived(); if (reloadWanted.exchange(false)) { ++gen; rebuild(true); requestMeasure(validScenes()); }
    if (dialDown) { put(pg[GMorph], 0); dialDown = false; }
    if (prepared && ! busy() && getLatencySamples() != newLatency) setLatencySamples(newLatency);
    int a, na, b, nb; fifo.prepareToRead(fifo.getNumReady(), a, na, b, nb); std::vector<Ev> todo(events + a, events + a + na); todo.insert(todo.end(), events + b, events + b + nb); fifo.finishedRead(na + nb); bool maps = false;
    for (size_t i = 0; i < todo.size(); ++i)
    {
        const auto& e = todo[i];
        if (e.type == EvTarget) { bool later = false; if (! midi::isAction(e.a) && ! midi::isSwitch(e.a)) for (size_t k = i + 1; k < todo.size(); ++k) later = later || (todo[k].type == EvTarget && todo[k].uid == e.uid); if (later) continue; if (e.a == action::Tap) tap(e.t); else if (e.a == action::Boost) boostMidi(e.v, e.t, e.uid); else { eventTime = e.t; perform(e.a, e.v, e.uid); } }
        else if (e.type == EvAim) put(pg[GMorphTo], float(aim.load()));
        else if (e.type == EvProgram) { const auto fs = bankFiles(bank); if (isPositiveAndBelow(e.a, fs.size())) loadPreset(fs[e.a]); }
        else if (e.type == EvLearn)
        {
            if (e.v < 0) continue; assign(int(e.v), e.a >> 16, e.a & 0xffff, -1, learnOwn); maps = true;
        }
    }
    if (publishedFor != ownKey()) publish(); syncScene(); if (maps && onMaps) onMaps();
}
void GlutkernProcessor::setTranspose(int s) { put(pg[GTranspose], float(jlimit(-12, 12, s))); }
void GlutkernProcessor::setTempo(double bpm)
{
    if (const double t = Time::getMillisecondCounterHiRes(); t - lastRemember > 700) { remember(); lastRemember = t; } else lastRemember = t;
    if (hostTempo) put(pg[GHostSync], 0); put(pg[GTempo], float(jlimit(40.0, 240.0, bpm))); dirty = true;   // von Hand gesetzt gilt vor der DAW
}
void GlutkernProcessor::tap(double t)
{
    if (t - lastTap > 1.6 || t < lastTap) taps.clear(); else taps.add(t - lastTap); lastTap = t; if (taps.size() > 4) taps.remove(0); if (taps.isEmpty()) return;
    double m = 0; for (auto x : taps) m += x; m /= taps.size(); double bpm = 60 / m; while (bpm > 240) bpm /= 2; put(pg[GTempo], float(jmax(40.0, bpm)));
    for (int s = 0; s < NumSlots; ++s) if (current.slot[s].type == TDelay && rv[knobOf(s, 1)]->load() < 0.05f) put(pv[knobOf(s, 0)], info(TDelay).k[0].norm(float(m * 1000)));   // freie Delays folgen dem Tippen auch
}
int GlutkernProcessor::targetForValue(int v) const
{
    if (v >= MixBase) return midi::MixTarget + v - MixBase; const int s = v / PerSlot, k = v % PerSlot, ty = current.slot[s].type; if (ty < 0) return 0; int nth = 0;
    for (auto& l : current.lane) for (int x : l) { if (x == s) return midi::blockTarget(ty, jmin(8, nth), k); if (current.slot[x].type == ty) ++nth; } return 0;
}
void GlutkernProcessor::perform(int t, float v, int uid)
{
    auto& L = engine.looper; const auto drive = [&](RangedAudioParameter* p) { if (! p) return; if (p->isBoolean()) { float n = v;
        if (uid != 0) for (auto& m : mapping) if (m.uid == uid && m.mode == midi::TapHold) { const bool was = p->getValue() > 0.5f; if (v > 0) tapped = { uid, ! was, eventTime }; else if (tapped.uid != uid || ! std::exchange(tapped.on, false) || eventTime - tapped.at < 0.35) return; p->setValueNotifyingHost(v > 0 && ! was ? 1.0f : 0.0f); return; }      // kurz tippen schaltet um, gehalten gilt es nur so lange
        for (auto& m : mapping) if (m.uid == uid && m.mode != midi::Hold && m.mode != midi::Knob) n = p->getValue() > 0.5f ? 0.0f : 1.0f; if (uid == 0) n = p->getValue() > 0.5f ? 0.0f : 1.0f; p->setValueNotifyingHost(n > 0.5f ? 1.0f : 0.0f); } else p->setValueNotifyingHost(jlimit(0.0f, 1.0f, v)); };
    float lo = 0, hi = 1; int mode = midi::Press; String goTo; for (auto& m : mapping) if (m.uid == uid) { lo = m.lo; hi = m.hi; mode = m.mode; goTo = m.preset; }
    RangedAudioParameter* target = nullptr;
    if (t > 0 && t <= NumGlobals) target = pg[t - 1]; else if (t >= midi::MixTarget && t < midi::MixTarget + NumVals - MixBase) target = pv[MixBase + t - midi::MixTarget];
    else if (t >= midi::GroupTarget) { int nth = (t - midi::GroupTarget) % 20; const int cat = (t - midi::GroupTarget) / 20; for (auto& l : current.lane) for (int s : l) if (info(current.slot[s].type).cat == cat && nth-- == 0) target = pv[onOf(s)]; }
    else if (t >= midi::BlockTarget) { const int c = t - midi::BlockTarget; int nth = c / 1000; const int ty = (c % 1000) / 20, k = (c % 1000) % 20; for (auto& l : current.lane) for (int s : l) if (current.slot[s].type == ty && nth-- == 0) target = pv[onOf(s) + k]; }
    if (target)
    {
        dirty = dirty || t >= midi::MixTarget || (ownBoost && ownKnob(t - 1)); if (target->isBoolean()) { drive(target); return; }
        if (mode == midi::Relative) v = jlimit(0.0f, 1.0f, target->getValue() + v); else if (mode == midi::Knob || mode == midi::Every || mode == midi::Hold) v = lo + (hi - lo) * v; else if (uid != 0) v = std::abs(target->getValue() - hi) < 0.01f ? lo : hi;   // Taster springt zwischen zwei Werten
        const float was = target->getValue(); target->setValueNotifyingHost(jlimit(0.0f, 1.0f, v)); if (target == pg[GMorphTo] && std::abs(target->getValue() - was) > 0.01f && rg[GMorphAuto]->load() > 0.5f) morph(int(rg[GMorphTo]->load())); return;
    }
    if (morphAction(t, v, false)) return;
    switch (t)
    {
        case action::SetNext: sets.next(1); break; case action::SetPrev: sets.next(-1); break; case action::SetSongNext: sets.song(1); break; case action::SetSongPrev: sets.song(-1); break; case action::SetStart: sets.start(); break; case action::SetByValue: sets.go(roundToInt(v * 127)); break;
        case action::PresetPrev: if (sets.follows()) sets.next(-1); else stepPreset(-1); break; case action::PresetNext: if (sets.follows()) sets.next(1); else stepPreset(1); break; case action::BankPrev: stepBank(-1); break; case action::BankNext: stepBank(1); break; case action::FavPrev: stepFavourite(-1); break; case action::FavNext: stepFavourite(1); break;
        case action::PresetLast: if (previous.existsAsFile()) loadPreset(File(previous)); break; case action::PresetByValue: { const auto fs = bankFiles(bank); const int i = roundToInt(v * 127); if (isPositiveAndBelow(i, fs.size())) loadPreset(fs[i]); break; }
        case action::PresetGoto: { const auto f = library::presets().getChildFile(goTo); if (goTo.isNotEmpty() && f.existsAsFile()) loadPreset(f); break; } case action::Undo: undo(); break; case action::CompareSwitch: if (finder.active() && showFinder) finder.flip(); else compareTo(1 - jmax(0, comparing())); break; case action::FinderTake: if (showFinder) finder.take(); break; case action::TransToggle: setTranspose(transpose() ? 0 : lastShift); break; case action::TransDown: setTranspose(transpose() - 1); break; case action::TransUp: setTranspose(transpose() + 1); break;
        case action::Tap: tap(Time::getMillisecondCounterHiRes() * 0.001); break; case action::Tuner: engine.tuning = ! engine.tuning; break; case action::Mute: engine.muted = ! engine.muted; break; case action::LiveToggle: showLive = ! showLive; break;
        case action::LoopSave: loops.save(library::loops()); break; case action::LoopLoad: if (L.state == Looper::Empty) loops.load(LoopFiles::newest(library::loops())); break;   // ein Tritt ersetzt nie einen vorhandenen Loop
        case action::MetroToggle: practice.setMetronome(! practice.metronomeOn()); break; case action::TrackToggle: practice.toggle(); break; case action::TrackRestart: practice.restart(); break;
        case action::SongPlay: songs.toggle(); break;
        case action::NeckToggle: showNeck = ! showNeck; break; case action::NeckNext: neck.step(1); break;
        case action::VideoRecord: if (video && video->isOpen()) video->toggle(); else videoWish = video != nullptr; break;      // der erste Druck oeffnet die Seite
        case action::TuneToggle: toggleTune(); break;
        case action::MidiOut: if (keyboardPossible()) { keyboard.setOn(! keyboard.isOn()); keyboard.save(); } break;
        case action::DrumToggle: practice.setDrums(! practice.drumsOn()); break; case action::DrumNext: practice.nextGroove(1); break; case action::DrumPrev: practice.nextGroove(-1); break; case action::DrumFill: practice.fill(); break;
        case action::RawRecord: studio.toggleRecord(); break; case action::RawPlay: studio.togglePlay(); break; case action::RawKeep: studio.keep(); break; case action::GuitarNext: guitars.step(1); break; case action::GuitarVariant: guitars.stepVariant(1); break; case action::GuitarSound: guitars.stepSound(1); break;
        case action::Boost: setGlobal(GBoost, boostOn() ? 0.0f : 1.0f); break;
        case action::ScenePrev: setScene((active + NumScenes - 1) % NumScenes); break; case action::SceneNext: setScene((active + 1) % NumScenes); break; case action::SceneByValue: setScene(roundToInt(v * 127)); break;
        default: if (const int c = loopCommand(t)) L.cmd = c; else if (t >= action::Scene1 && t <= action::Scene4) setScene(t - action::Scene1); else if (t >= action::Scene5 && t <= action::Scene8) setScene(4 + t - action::Scene5); break;
    }
}

// ---- MIDI
String GlutkernProcessor::targetKey(int t)
{
    if (midi::isAction(t)) return actions[t - action::PresetPrev].key; if (t > 0 && t <= NumGlobals) return globalIds[t - 1]; if (t >= midi::MixTarget && t < midi::MixTarget + NumVals - MixBase) return mixIds[t - midi::MixTarget];
    if (t >= midi::GroupTarget) return "gruppe" + String((t - midi::GroupTarget) / 20) + "~" + String((t - midi::GroupTarget) % 20);
    if (t >= midi::BlockTarget) { const int c = t - midi::BlockTarget, ty = (c % 1000) / 20; if (ty < NumTypes) return String(info(ty).id) + "#" + String(c / 1000) + "." + String((c % 1000) % 20); } return {};
}
int GlutkernProcessor::targetFromKey(const String& k)
{
    for (size_t i = 0; i < std::size(actions); ++i) if (k == actions[i].key) return action::PresetPrev + (int) i; for (int i = 0; i < NumGlobals; ++i) if (k == globalIds[i]) return i + 1; for (int i = 0; i < NumVals - MixBase; ++i) if (k == mixIds[i]) return midi::MixTarget + i;
    if (k.startsWith("gruppe")) return midi::groupTarget(jlimit(0, 7, k.substring(6).getIntValue()), jlimit(0, 15, k.fromFirstOccurrenceOf("~", false, false).getIntValue()));
    if (k.containsChar('#')) { const int ty = typeFromId(k.upToFirstOccurrenceOf("#", false, false)); if (ty >= 0) return midi::blockTarget(ty, jlimit(0, 8, k.fromFirstOccurrenceOf("#", false, false).getIntValue()), jlimit(0, NumKnobs, k.fromFirstOccurrenceOf(".", false, false).getIntValue())); }
    static const std::pair<const char*, int> old[] { { "drv_on", midi::blockTarget(TDrive, 0, 0) }, { "drv_amt", midi::blockTarget(TDrive, 0, 1) }, { "gate_on", midi::blockTarget(TGate, 0, 0) }, { "gate_thr", midi::blockTarget(TGate, 0, 1) }, { "amp_on", midi::blockTarget(TNam, 0, 0) }, { "amp_gain", midi::blockTarget(TNam, 0, 1) }, { "amp2_on", midi::blockTarget(TNam, 1, 0) }, { "cab_on", midi::blockTarget(TCab, 0, 0) }, { "eq_on", midi::blockTarget(TEq, 0, 0) }, { "dly_on", midi::blockTarget(TDelay, 0, 0) }, { "dly_mix", midi::blockTarget(TDelay, 0, 5) }, { "dly_time", midi::blockTarget(TDelay, 0, 1) }, { "dly_fb", midi::blockTarget(TDelay, 0, 3) }, { "hall_on", midi::blockTarget(TReverb, 0, 0) }, { "hall_mix", midi::blockTarget(TReverb, 0, 4) } };
    for (auto& o : old) if (k == o.first) return o.second; return 0;
}
String GlutkernProcessor::targetName(int t) const
{
    if (midi::isAction(t)) return T(actions[t - action::PresetPrev].name); if (t > 0 && t <= NumGlobals) return T(globalNames[t - 1]); if (t >= midi::MixTarget && t < midi::MixTarget + NumVals - MixBase) return T(mixNames[t - midi::MixTarget]);
    if (t >= midi::GroupTarget) { static const char* g[] { "Dynamik-Effekt", "Verzerrer", "Amp", "Box", "Klangfarben-Effekt", "Modulations-Effekt", "Tonhöhen-Effekt", "Raum-Effekt" }; const int c = t - midi::GroupTarget, n = c % 20; return T(g[jlimit(0, 7, c / 20)]) + " " + String(n + 1) + T(" an/aus"); }
    if (t >= midi::BlockTarget) { const int c = t - midi::BlockTarget, nth = c / 1000, ty = (c % 1000) / 20, k = (c % 1000) % 20; if (ty < NumTypes && k <= (int) info(ty).k.size()) return T(info(ty).name) + (nth ? " " + String(nth + 1) : "") + (k == 0 ? T(" an/aus") : ": " + T(info(ty).k[size_t(k - 1)].name)); } return U8("–");
}
void GlutkernProcessor::learn(int t, bool own) { learnOwn = own && ownKey().isNotEmpty(); learnTarget = t; }
const midi::Map* GlutkernProcessor::mapOf(int t) const { const auto k = ownKey(); const midi::Map* best = nullptr; for (auto& m : mapping) if (m.target == t && (m.only.isEmpty() || m.only == k) && (best == nullptr || m.only.isNotEmpty())) best = &m; return best; }
String GlutkernProcessor::shares(const midi::Map& m) const { StringArray a; const auto k = ownKey(); for (auto& x : mapping) if (x.uid != m.uid && x.kind == m.kind && x.num == m.num && x.target != 0 && (x.chan == 0 || m.chan == 0 || x.chan == m.chan) && x.only == m.only && (x.only.isEmpty() || x.only == k) && ! (m.mode != x.mode && (m.mode == midi::Short || m.mode == midi::Long) && (x.mode == midi::Short || x.mode == midi::Long))) a.addIfNotAlreadyThere(targetName(x.target)); return a.joinIntoString(", "); }
bool GlutkernProcessor::momentary(int t) { if (t < midi::BlockTarget || t >= midi::GroupTarget) return false; const int c = (t - midi::BlockTarget) % 1000; return c == TGlitch * 20 || c == TKill * 20; }
void GlutkernProcessor::assign(int t, int kind, int num, int mode, bool own)
{
    midi::Map m; m.target = t; m.kind = kind; m.num = num; if (own) m.only = ownKey(); const bool knob = ! midi::isAction(t) && ! midi::isSwitch(t) && ! (t > 0 && t <= NumGlobals && pg[t - 1]->isBoolean());
    m.mode = mode >= 0 ? mode : knob ? midi::Knob : t == action::PresetByValue || t == action::SceneByValue || t == action::MorphToByValue || t == action::SetByValue ? midi::Every : t == action::Boost || momentary(t) ? midi::TapHold : midi::Press;
    auto l = mapping; std::erase_if(l, [&](auto& x) { return x.target == t && x.only == m.only && t != action::PresetGoto; }); l.push_back(m); setMaps(l);
}
int GlutkernProcessor::groupForSlot(int s) const { const int ty = current.slot[s].type; if (ty < 0) return 0; int nth = 0; for (auto& l : current.lane) for (int x : l) { if (x == s) return midi::groupTarget(info(ty).cat, jmin(15, nth)); if (info(current.slot[x].type).cat == info(ty).cat) ++nth; } return 0; }
int GlutkernProcessor::switchTarget(int s) const { const int a = targetForValue(onOf(s)), g = groupForSlot(s); return mapOf(a) == nullptr && mapOf(g) != nullptr ? g : a; }
void GlutkernProcessor::presetMoved(const File& from, const File& to) { history::moved(from, to); if (other.t.isValid() && other.t["datei"].toString() == from.getFullPathName()) { other.t.setProperty("datei", to.getFullPathName(), nullptr); other.t.setProperty("name", to.getFileNameWithoutExtension(), nullptr); } const auto a = library::inPresets(from), b = library::inPresets(to); auto l = mapping; bool any = false; for (auto& m : l) { if (m.preset == a) { m.preset = b; any = true; } if (m.only == a) { m.only = b; any = true; } } if (any) setMaps(l); Setlists::presetMoved(a, b); Songs::presetMoved(a, b); songs.reread(); sets.refresh(); }
String GlutkernProcessor::mapText(int t) const { if (auto* m = mapOf(t)) return (m->kind == midi::CC ? "CC " : m->kind == midi::PC ? "PC " : "Note ") + String(m->num); return {}; }
void GlutkernProcessor::clearTarget(int t) { auto l = mapping; const auto* cur = mapOf(t); const int uid = cur ? cur->uid : 0; std::erase_if(l, [uid](auto& m) { return m.uid == uid; }); setMaps(l); }
void GlutkernProcessor::setMaps(std::vector<midi::Map> l) { if ((int) l.size() > midi::Table::Max) l.resize(midi::Table::Max); for (auto& m : l) if (m.uid == 0) m.uid = nextUid++; mapping = std::move(l); publish(); saveMidi(); }
void GlutkernProcessor::publish() { const int k = 1 - table; auto& t = tables[k]; t.n = 0; publishedFor = ownKey(); const auto own = [&](const midi::Map& m) { return m.only.isNotEmpty() && m.only == publishedFor; }; const auto beaten = [&](const midi::Map& m) { for (auto& x : mapping) if (own(x) && x.kind == m.kind && x.num == m.num && (x.chan == 0 || m.chan == 0 || x.chan == m.chan)) return true; return false; }; for (auto& m : mapping) if (own(m) || (m.only.isEmpty() && ! beaten(m))) t.m[t.n++] = { m.kind, m.num, m.chan, m.mode, m.target, m.uid }; pcAudio = pcDirect; table = k; }   // zwei Tabellen im Wechsel: der Audio-Thread liest nie eine halbfertige
void GlutkernProcessor::loadMidi()
{
    mapping.clear(); const auto add = [&](int cc, int t) { midi::Map m; m.num = cc; m.target = t; m.uid = nextUid++; const bool knob = ! midi::isAction(t) && ! midi::isSwitch(t); if (knob) m.mode = midi::Knob; mapping.push_back(m); };
    if (auto x = parseXML(library::root().getChildFile("midi.xml")))
    {
        pcDirect = x->getBoolAttribute("pc_direkt", true);
        for (auto* e : x->getChildIterator()) { if (e->hasAttribute("cc")) { if (const int t = targetFromKey(e->getStringAttribute("ziel"))) add(e->getIntAttribute("cc"), t); continue; }
            midi::Map m; m.kind = jlimit(0, 2, e->getIntAttribute("art")); m.num = jlimit(0, 127, e->getIntAttribute("nr")); m.chan = jlimit(0, 16, e->getIntAttribute("kanal")); m.mode = jlimit(0, midi::NumModes - 1, e->getIntAttribute("modus")); m.target = targetFromKey(e->getStringAttribute("ziel")); m.lo = float(e->getDoubleAttribute("von", 0)); m.hi = float(e->getDoubleAttribute("bis", 1)); m.preset = e->getStringAttribute("preset"); m.only = e->getStringAttribute("nur"); m.uid = nextUid++; mapping.push_back(m); }
    }
    else { add(2, action::PresetPrev); add(3, action::PresetNext); add(31, action::Tap); add(47, action::Tuner); add(49, action::Mute); }   // wie bisher am Fussschalter
    publish();
}
void GlutkernProcessor::saveMidi()
{
    XmlElement x("MIDI"); x.setAttribute("format", 3); x.setAttribute("pc_direkt", pcDirect); for (auto& m : mapping) { auto* e = x.createNewChildElement("Zuordnung"); e->setAttribute("art", m.kind); e->setAttribute("nr", m.num); e->setAttribute("kanal", m.chan); e->setAttribute("modus", m.mode); e->setAttribute("ziel", targetKey(m.target)); e->setAttribute("von", m.lo); e->setAttribute("bis", m.hi); if (m.preset.isNotEmpty()) e->setAttribute("preset", m.preset); if (m.only.isNotEmpty()) e->setAttribute("nur", m.only); }
    library::root().createDirectory(); x.writeTo(library::root().getChildFile("midi.xml")); pcAudio = pcDirect;
}
void GlutkernProcessor::push(int type, int a, float v, double t, int uid) { int i, n, j, m; fifo.prepareToWrite(1, i, n, j, m); if (n > 0) { events[i] = { type, a, v, t, uid }; fifo.finishedWrite(1); } }
int GlutkernProcessor::loopCommand(int t)
{
    switch (t)
    {
        case action::LoopMain: return Looper::Main; case action::LoopStop: return Looper::Stop; case action::LoopUndo: return Looper::Undo; case action::LoopClear: return Looper::Clear; case action::LoopRedo: return Looper::Redo;
        case action::LoopHalf: return Looper::Half; case action::LoopReverse: return Looper::Reverse; case action::LoopFade: return Looper::Fade; case action::LoopEnd: return Looper::End; case action::LoopArm: return Looper::Arm; default: return Looper::None;
    }
}
void GlutkernProcessor::fire(const midi::Lite& m, float v, double t)
{
    // Szenen und Looper schalten sofort im Audio-Thread, alles andere folgt innerhalb weniger Millisekunden.
    if (m.target >= action::Scene1 && m.target <= action::Scene4) { active = m.target - action::Scene1; rideCancel = true; } else if (m.target >= action::Scene5 && m.target <= action::Scene8) { active = 4 + m.target - action::Scene5; rideCancel = true; }
    else if (const int c = loopCommand(m.target)) engine.looper.cmd = c;
    else if (! morphAction(m.target, v, true)) push(EvTarget, m.target, v, t, m.uid);
}
void GlutkernProcessor::handleMidi(const MidiBuffer& mb, int n)
{
    const int ti = table; const auto& T = tables[ti]; if (ti != seenTable) { seenTable = ti; for (int i = 0; i < T.n; ++i) { Edge x; for (auto& e : edge) if (e.uid == T.m[i].uid && e.uid != 0) x = e; x.uid = T.m[i].uid; edgeNew[i] = x; } for (int i = 0; i < midi::Table::Max; ++i) edge[i] = i < T.n ? edgeNew[i] : Edge(); }   // ein gerade gedrueckter Schalter uebersteht den Presetwechsel
    const float still = probe.quiet; const bool test = still > 0; if (test) { float was = still; probe.quiet.compare_exchange_strong(was, jmax(0.0f, still - float(n / sr))); }      // Auftritts-Check: Tritte nur zeigen. Wird die Seite genau jetzt geschlossen, gilt deren Null
    for (const auto it : mb)
    {
        const auto m = it.getMessage(); int kind, num, v; if (m.isController()) { kind = midi::CC; num = m.getControllerNumber(); v = m.getControllerValue(); } else if (m.isProgramChange()) { kind = midi::PC; num = m.getProgramChangeNumber(); v = 127; } else if (m.isNoteOnOrOff()) { kind = midi::Note; num = m.getNoteNumber(); v = m.isNoteOn() ? jmax(64, (int) m.getVelocity()) : 0; } else continue;
        const double t = clock + it.samplePosition / sr; mKind = kind; mNum = num; mChan = m.getChannel(); mVal = v; ++mCount; if (test) probe.heard({ kind, num, m.getChannel(), v, 0 });
        if (v > 0 && ! test) if (const int g = learnTarget.exchange(0)) { push(EvLearn, kind << 16 | num, float(g), t, 0); continue; }
        bool hit = false;
        for (int i = 0; i < T.n; ++i)
        {
            const auto& q = T.m[i]; if (q.kind != kind || q.num != num || (q.chan != 0 && q.chan != m.getChannel())) continue; hit = true; auto& e = edge[i]; if (test && (v >= 64 || e.last < 64 || q.mode == midi::Every || q.mode == midi::Knob || q.mode == midi::Relative)) continue;      // ein schon vorher gehaltener Schalter darf noch loslassen
            // Manche Fussschalter senden nur 127 und nie 0: eine Wiederholung nach kurzer Pause zaehlt deshalb als neuer Druck.
            const bool down = v >= 64, press = down && (e.last < 64 || kind == midi::PC || t - e.at > 0.12), release = ! down && e.last >= 64; const double since = t - e.at; if (press) { e.at = t; e.held = true; e.longDone = false; } e.last = v; const float f = float(v) / 127;
            switch (q.mode)
            {
                case midi::Press: if (press) fire(q, f, t); break; case midi::Release: if (release) fire(q, 1, t); break; case midi::Every: fire(q, f, t); break;
                case midi::TapHold: if (press) fire(q, 1, t); else if (release && (q.target == action::Boost || midi::isSwitch(q.target))) fire(q, 0, t); break;
                case midi::Hold: if (press) fire(q, 1, t); else if (release) fire(q, 0, t); break; case midi::Knob: fire(q, f, t); break;
                case midi::Relative: { const int d = v == 64 ? 0 : v < 64 ? v : v - 128; if (d != 0) push(EvTarget, q.target, float(d) / 127, t, q.uid); break; }
                case midi::Short: if (release && since < 0.5) fire(q, 1, t); break; default: break;
            }
            if (! down) e.held = false;
        }
        if (kind == midi::PC && ! hit && pcAudio && ! test) push(EvProgram, num, 0, t, 0);
    }
    for (int i = 0; i < T.n; ++i) if (T.m[i].mode == midi::Long && edge[i].held && ! edge[i].longDone && clock + n / sr - edge[i].at >= 0.5) { edge[i].longDone = true; fire(T.m[i], 1, clock); }
}

LoopClock GlutkernProcessor::loopClock() const { auto& L = engine.looper; const int s = L.state; return { s == Looper::Playing || s == Looper::Overdub, s == Looper::Recording, L.lenA, L.posA, L.half, L.reverse }; }
// Kommt eine Messung waehrend des Spielens an, geht die Lautstaerke sanft auf den neuen Wert statt zu springen. Szene, Preset und Morph wechseln weiter sofort.
float GlutkernProcessor::easeTrim(float tr, int n)
{
    auto& e = ease; const bool same = e.gen == gen && e.scene == active && ! ride.on && rg[GMorph]->load() <= 0; if (! same) e.left = 0; else if (tr != e.last) { e.left += e.last - tr; e.step = std::abs(e.left) / float(sr * 0.8); }
    e.gen = gen; e.scene = active; e.last = tr; if (e.left == 0) return tr; const float d = e.step * float(n); e.left = std::abs(e.left) <= d ? 0.0f : e.left - std::copysign(d, e.left); return tr + e.left;
}
void GlutkernProcessor::rideCues(int n)      // wie fire: die Szene gilt sofort, Regler und Anzeige folgen in syncScene
{
    const auto d = cues.step(practice.cueAt(n), gen); if (d.scene >= 0) { active = d.scene; rideCancel = true; } if (d.boost >= 0) cueBoost = d.boost;
}
void GlutkernProcessor::processBlock(AudioBuffer<float>& buf, MidiBuffer& mb)
{
    ScopedNoDenormals nd; const auto t0 = Time::getHighResolutionTicks(); const int n = buf.getNumSamples(), nIn = getTotalNumInputChannels(); if (buf.getNumChannels() < 2 || ! prepared) return;
    ++remote.alive; handleMidi(mb, n); clock += n / sr; if (n == 0) return;
    const int sp = int(rg[GScene]->load()); if (sp != lastSceneParam) { if (lastSceneParam >= 0) active = sp; lastSceneParam = sp; }
    rideCues(n); double bpm = rg[GTempo]->load(); bool host = false; if (rg[GHostSync]->load() > 0.5f) if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) if (const auto b = pos->getBpm()) if (*b > 1) { bpm = *b; host = true; } bpmNow = float(bpm); hostTempo = host;
    auto* l = buf.getWritePointer(0); auto* r = buf.getWritePointer(1); const int ch = nIn < 2 ? 0 : int(rg[GInCh]->load()); const bool ears = probe.listen; if (ears) { if (ch != 1) Probe::top(probe.in, l, n); if (ch != 0) Probe::top(probe.in, r, n); } studio.capture(l, nIn < 2 ? nullptr : r, ch, n); if (ch == 1) std::swap_ranges(l, l + n, r); else if (ch == 2) for (int i = 0; i < n; ++i) l[i] = 0.5f * (l[i] + r[i]); guitars.capture(l, n); coach.listen(l, n, ! engine.tuning && ! engine.muted && ! studio.player.playing()); studio.replace(l, n, isNonRealtime()); const bool mic = nIn >= 2 && ch < 2; micFree = mic;       // der andere Eingang bleibt rechts liegen
    engine.maySleep = rg[GSleep]->load() > 0.5f; engine.denoiseOn = rg[GDenoise]->load() > 0.5f; engine.gateOn = rg[GGate]->load() > 0.5f; engine.gateThr = rg[GGateThr]->load(); engine.gateRel = rg[GGateRel]->load(); { const auto t = tune(); const bool rest = tuneRest; engine.semis = rg[GTranspose]->load() + float(rest ? 0 : t.all()); engine.lowDrop = rest ? 0 : t.low(); engine.lowLimit = t.limit; engine.lowChords = t.chords; } engine.tuneMute = rg[GTunerMute]->load() > 0.5f;
    const int amp = ampMode, outs = getTotalNumOutputChannels(); const bool four = outs >= 4 && buf.getNumChannels() >= 4, two = (amp == AmpSides || (amp == AmpPair && four)) && n <= (int) ampL.size(); const float ampDb = two ? ampLevel->convertFrom0to1(ampLevel->getValue()) : 0.0f;
    rideBegin();
    engine.looper.snap = rg[GLoopSnap]->load() > 0.5f; engine.looper.fadeSecs = rg[GLoopFadeTime]->load(); engine.looper.threshold = db(rg[GLoopThr]->load());
    engine.looper.barLen = practice.loopBar(); engine.looper.toBar = practice.untilBar();      // laeuft das Schlagzeug, setzt der Looper auf der Eins ein
    const bool moving = moves.count > 0; const int step = moving ? jmin(block, 128) : block; int now = 0;      // bewegte Regler sollen auch bei grossen Puffern nicht stufig klingen
    const auto fill = [&, bpm](Graph& g)
    {
        mover.play.listen(engine.di.data(), now);
        if (g.mixSerial != gen) return;         // Werte gehoeren schon zum naechsten Sound: der alte behaelt seine
        float v[NumVals], tr; mixed(v, tr); if (moving) moveKnobs(v, now, bpm); BoostSet solo; const int cb = cueBoost; solo.on = cb >= 0 ? cb > 0 : rg[GBoost]->load() > 0.5f; for (int i = 0; i < NumBoost; ++i) solo.v[i] = rg[GBoostDb + i]->load();
        std::atomic_thread_fence(std::memory_order_acquire); if (g.mixSerial != gen) return; std::copy(v, v + NumVals, g.v); g.trimDb = outTrim(easeTrim(tr, now), v[SceneLvl]); g.boost = solo; g.bpm = bpm;
    };
    double at = 0, perSample = 0; if (practice.clicking()) { const double u = 4.0 / practice.unit(), len = practice.click.lengthNow(); if (len > 0) { at = practice.click.totalBeats() * u; perSample = u / len; } }      // Glitch, Slicer und Co. liegen auf dem Schlag von Metronom, Schlagzeug oder DAW
    else if (host) if (const auto pos = getPlayHead()->getPosition()) if (pos->getIsPlaying()) if (const auto q = pos->getPpqPosition()) { at = *q; perSample = bpm / 60 / sr; }
    for (int i = 0; i < n; i += step) { now = jmin(step, n - i); rideStep(now); engine.beat = at + i * perSample; engine.beatStep = perSample; engine.process(l + i, r + i, now, rg[GInGain]->load(), rg[GOutGain]->load(), rg[GLoopLvl]->load(), bpm, fill, mic, two ? ampL.data() + i : nullptr, two ? ampR.data() + i : nullptr, ampDb); rideEnd(); keyboard.listen(engine.di.data(), now, keyboardResting()); }   // Hosts duerfen groessere Bloecke schicken
    if (ears) { Probe::top(probe.chain, l, n); Probe::top(probe.chain, r, n); if (two) { Probe::top(probe.chain, ampL.data(), n); Probe::top(probe.chain, ampR.data(), n); } }
    practice.process(l, r, n, bpm, rg[GHostSync]->load() > 0.5f, getPlayHead(), loopClock()); coach.after(practice.click, practice.clicking(), practice.unit(), n);      // nach Kette, Looper und Ausgangsregler
    match.mix(l, r, n);
    if (video && video->tap.armed()) { int64 host = 0; if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) if (const auto t = pos->getHostTimeNs()) host = (int64) *t; video->tap.push(l, r, n, sr, host, video->clock()); }      // vor dem zweiten Ausgang, also immer in Stereo und mit Box
    if (four) for (int c = 2; c < outs; ++c) { if (two && amp == AmpPair && c < 4) buf.copyFrom(c, 0, c == 2 ? ampL.data() : ampR.data(), n); else buf.clear(c, 0, n); }
    if (two && amp == AmpSides) for (int i = 0; i < n; ++i) { l[i] = 0.5f * (l[i] + r[i]); r[i] = 0.5f * (ampL[(size_t) i] + ampR[(size_t) i]); }
    if (ears) { Probe::top(probe.out, l, n); Probe::top(probe.out, r, n); probe.samples += n; }
    load = load * 0.95f + 0.05f * float(Time::highResolutionTicksToSeconds(Time::getHighResolutionTicks() - t0) * sr / n);
}

// ---- Speichern und Laden
void GlutkernProcessor::getStateInformation(MemoryBlock& mb)
{
    auto t = held.isValid() ? held.createCopy() : patch().toTree(); ValueTree g("Global"); for (int i = 0; i < NumGlobals; ++i) g.setProperty(globalIds[i], ownBoost && ownKnob(i) ? allBoost[i - GBoostDb] : rg[i]->load(), nullptr); g.setProperty("preset", presetFile.getFullPathName(), nullptr); g.setProperty("bank", bank, nullptr); g.setProperty("dirty", held.isValid() ? bool(held["geaendert"]) : dirty, nullptr); if (sets.running()) { g.setProperty("setliste", sets.name(), nullptr); g.setProperty("setplatz", sets.index(), nullptr); } if (songs.name().isNotEmpty()) g.setProperty("song", songs.name(), nullptr); g.setProperty("gitarre", guitars.activeId, nullptr); g.setProperty("gitarre_stellung", guitars.mask * 10 + guitars.variant, nullptr); t.appendChild(g, nullptr); if (auto x = t.createXml()) copyXmlToBinary(*x, mb);
}
void GlutkernProcessor::setStateInformation(const void* d, int n)
{
    auto x = getXmlFromBinary(d, n); if (! x) return; auto t = ValueTree::fromXml(*x); if (! t.hasType("Glutkern")) return; fresh = false; held = {}; heard = File(); foundOn = false; heldScene = -1; ++abShot; refDue = false; abSide = -1; other = {}; takeBoost({}); auto p = Patch::fromTree(t);
    if (const auto g = t.getChildWithName("Global"); g.isValid()) { for (int i = 0; i < NumGlobals; ++i) if (i != GScene && g.hasProperty(globalIds[i])) put(pg[i], g[globalIds[i]]); if (wrapperType == wrapperType_Standalone) put(pg[GBoost], 0); presetFile = File::isAbsolutePath(g["preset"].toString()) ? File(g["preset"].toString()) : File(); bank = g["bank"].toString(); recallGuitar(g); }
    else for (int i : { (int) GInCh, (int) GInGain, (int) GOutGain, (int) GQuality, (int) GAutoLvl, (int) GLoopLvl }) { const auto c = t.getChildWithProperty("id", globalIds[i]); if (c.isValid()) put(pg[i], c["value"]); }
    presetName = p.name; home = -1; stash.clear(); past.clear(); future.clear(); if (wrapperType == wrapperType_Standalone) settle(p); apply(p, false);      // in der DAW bleibt ein fertiges Projekt so laut, wie es war
    dirty = t.getChildWithName("Global")["dirty"]; if (! offlineOnly) sets.recall(t.getChildWithName("Global")["setliste"].toString(), t.getChildWithName("Global")["setplatz"]); if (! offlineOnly) songs.recall(t.getChildWithName("Global")["song"].toString());
}
void GlutkernProcessor::recallGuitar(const ValueTree& g) { if (! g.hasProperty("gitarre")) return; guitars.use(g["gitarre"].toString(), false); if (const int s = g.getProperty("gitarre_stellung", -1); s >= 0) guitars.useSound(s / 10 & 7, s % 10); }      // Projekt und Take merken sich ihre Gitarre
StringArray GlutkernProcessor::banks() const { StringArray r; for (const auto& d : library::presets().findChildFiles(File::findDirectories, false)) r.add(d.getFileName()); r.sortNatural(); if (! library::presets().findChildFiles(File::findFiles, false, "*.glut").isEmpty()) r.insert(0, {}); return r; }
Array<File> GlutkernProcessor::bankFiles(const String& b) const
{
    const auto dir = b.isEmpty() ? library::presets() : library::presets().getChildFile(b); auto f = dir.findChildFiles(File::findFiles, false, "*.glut"); StringArray order; order.addLines(orderFile(dir).loadFileAsString()); std::vector<std::pair<int, File>> v; for (auto& x : f) { const int i = order.indexOf(x.getFileNameWithoutExtension()); v.emplace_back(i < 0 ? 100000 : i, x); }
    std::sort(v.begin(), v.end(), [](auto& a, auto& c) { return a.first != c.first ? a.first < c.first : a.second.getFileName().compareNatural(c.second.getFileName()) < 0; }); Array<File> r; for (auto& x : v) r.add(x.second); return r;
}
void GlutkernProcessor::saveOrder(const String& b, const Array<File>& f) { StringArray n; for (auto& x : f) n.add(x.getFileNameWithoutExtension()); orderFile(b.isEmpty() ? library::presets() : library::presets().getChildFile(b)).replaceWithText(n.joinIntoString("\n")); }
void GlutkernProcessor::savePreset(const File& f)
{
    history::keep(f); adoptHeard(); f.getParentDirectory().createDirectory(); presetName = f.getFileNameWithoutExtension(); if (auto x = patch().toTree().createXml()) if (x->writeTo(f)) { presetFile = f; bank = f.getParentDirectory() == library::presets() ? String() : f.getParentDirectory().getFileName(); dirty = false; sets.forget(); history::keep(f); scanLevels(1000); if (other.t.isValid() && other.t["datei"].toString() == f.getFullPathName()) other.t.setProperty("geaendert", true, nullptr); }
}
bool GlutkernProcessor::loadPreset(const File& src, int scene)
{
    const File f = src.isDirectory() ? src.getChildFile("data.json") : src; Patch p; bool foreign = false; if (auto x = parseXML(f)) { const auto t = ValueTree::fromXml(*x); if (! t.hasType("Glutkern")) return false; p = Patch::fromTree(t); p.name = f.getFileNameWithoutExtension(); } else if (bias::convert(f, p)) foreign = true; else return false;
    if (isPositiveAndBelow(scene, NumScenes) && p.valid[scene]) p.scene = scene;      // gleich in der gewuenschten Szene starten
    fresh = false; stopHearing(); if (! foreign) history::keep(f); stash.clear(); remember(); if (presetFile != File() && presetFile != f) previous = presetFile; notes = p.skipped; presetName = p.name; presetFile = foreign ? File() : f; if (f.isAChildOf(library::presets())) bank = f.getParentDirectory() == library::presets() ? String() : f.getParentDirectory().getFileName();
    ++gen; if (p.bpm > 0) put(pg[GTempo], float(jlimit(40.0, 240.0, p.bpm))); put(pg[GMorph], 0); home = -1; settle(p); dropBoost = true; apply(p, false); dirty = foreign; return true;      // gen zuerst: der noch klingende Sound behaelt sein Tempo
}
void GlutkernProcessor::libraryRestored(bool midiToo, bool settingsToo, bool practiceToo, const StringArray& fresh)
{
    favs.clear(); favs.addLines(library::root().getChildFile("favoriten.txt").loadFileAsString()); favs.removeEmptyStrings(); if (midiToo) { loadMidi(); if (onMaps) onMaps(); } if (settingsToo) { settings::loadLanguage(); neck.load(); engine.hum.on = settings::get("brummen", "an") != "aus"; stringChoice = settings::get("stimmung"); sets.follow = settings::get("setlist_schalter", "1") != "0"; if (video) video->reread(); if (mouth) mouth->reread(); if (keyboardPossible()) keyboard.reread(); updateHostDisplay(); } if (practiceToo) practice.reread();
    { const auto id = settingsToo ? settings::get("gitarre") : guitars.activeId; const int m = guitars.mask, v = guitars.variant; const bool same = id == guitars.activeId; if (! guitars.session) guitars.load(); guitars.use(id, false); if (same) guitars.useSound(m, v); }
    ++boardsRead; coach.reread(settingsToo); sets.forget(); sets.refresh(); songs.reread(); sets.songsChanged(); ++songs.revision; scanLevels(1000); if (fresh.contains(presetFile.getFullPathName()) && ! dirty && ! held.isValid() && comparing() < 0) loadPreset(File(presetFile), active);      // ein geaendertes, ungesichertes Preset bleibt, wie es gerade klingt
}
void GlutkernProcessor::newPreset() { stopHearing(); home = -1; stash.clear(); remember(); presetFile = File(); presetName = {}; notes = 0; auto p = Patch::standard(); const auto fs = library::audioFiles(library::models(), "*.nam"); if (! fs.isEmpty()) for (auto& s : p.chain.slot) if (s.type == TNam) s.file = fs[0].getFullPathName(); dropBoost = true; apply(p, false); dirty = true; }
void GlutkernProcessor::stepPreset(int d) { const auto fs = bankFiles(bank); if (fs.isEmpty()) return; const int i = fs.indexOf(presetFile); loadPreset(fs[i < 0 ? (d > 0 ? 0 : fs.size() - 1) : (i + d + fs.size()) % fs.size()]); }
void GlutkernProcessor::stepBank(int d) { const auto b = banks(); if (b.isEmpty()) return; const int i = jmax(0, b.indexOf(bank)); for (int k = 1; k <= b.size(); ++k) { const auto fs = bankFiles(b[(i + d * k + b.size() * k) % b.size()]); if (! fs.isEmpty()) { loadPreset(fs[0]); return; } } }
bool GlutkernProcessor::isFavourite(const File& f) const { return favs.contains(library::inPresets(f)); }
void GlutkernProcessor::setFavourite(const File& f, bool on) { const auto r = library::inPresets(f); if (on) favs.addIfNotAlreadyThere(r); else favs.removeString(r); library::root().createDirectory(); library::root().getChildFile("favoriten.txt").replaceWithText(favs.joinIntoString("\n")); }
Array<File> GlutkernProcessor::favourites() const { Array<File> r; for (auto& x : favs) { const auto f = library::presets().getChildFile(x); if (f.existsAsFile()) r.add(f); } return r; }
void GlutkernProcessor::stepFavourite(int d) { const auto fs = favourites(); if (fs.isEmpty()) return; const int i = fs.indexOf(presetFile); loadPreset(fs[i < 0 ? (d > 0 ? 0 : fs.size() - 1) : (i + d + fs.size()) % fs.size()]); }

GlutkernProcessor::ImportResult GlutkernProcessor::importBias(const std::function<bool(float)>& progress, bool refresh)
{
    ImportResult r; const auto items = bias::scan(); std::map<String, StringArray> order; std::vector<bias::Item> todo; for (auto& i : items) { const auto f = bias::target(i); order[f.getParentDirectory().getFullPathName()].add(f.getFileNameWithoutExtension()); if (f.existsAsFile() && ! refresh) ++r.kept; else todo.push_back(i); }   // vorhandene, evtl. bearbeitete Presets bleiben
    std::atomic<int> next { 0 }, done { 0 }, wr { 0 }, bad { 0 }, part { 0 }, kept { 0 }; std::atomic<bool> stop { false }; std::mutex conv; std::vector<std::thread> ts; const double rate = sr;
    for (int k = 0; k < 4; ++k) ts.emplace_back([&] { for (int i; ! stop && (i = next++) < (int) todo.size(); ++done) { Patch p; bool ok; { const std::lock_guard<std::mutex> g(conv); ok = bias::convert(todo[(size_t) i].source, p); if (const auto have = bias::target(todo[(size_t) i]); ok && have.existsAsFile() && ! bias::untouched(have)) { ++kept; continue; } } if (! ok || ! measure(p, 1, rate, false, 0, [&] { return stop.load(); })) { ++bad; continue; } p.haveTrims = p.even = true; const auto f = bias::target(todo[(size_t) i]); f.getParentDirectory().createDirectory(); p.name = f.getFileNameWithoutExtension(); auto tr = p.toTree(); tr.setProperty("herkunft", bias::mark(tr), nullptr); auto x = tr.createXml(); history::keep(f); if (x && x->writeTo(f)) { ++wr; if (p.skipped) ++part; } else ++bad; } });
    while (done < (int) todo.size() && ! stop) { if (! progress(todo.empty() ? 1.0f : float(done) / float(todo.size()))) stop = true; Thread::sleep(30); } for (auto& t : ts) t.join();
    for (auto& [d, n] : order) if (File(d).isDirectory() && ! orderFile(File(d)).existsAsFile()) orderFile(File(d)).replaceWithText(n.joinIntoString("\n")); r.written = wr; r.kept += kept; r.failed = bad; r.partial = part; return r;
}
int GlutkernProcessor::importBiasMidi()
{
    const auto j = JSON::parse(bias::root().getChildFile("midi.json")); std::map<String, String> where; for (auto& i : bias::scan()) where[i.uuid] = library::inPresets(bias::target(i)); auto l = mapping; int n = 0;
    const std::pair<const char*, int> known[] { { "preset.preset-", action::PresetPrev }, { "preset.preset+", action::PresetNext }, { "utility.tap_bpm", action::Tap }, { "utility.tuner", action::Tuner }, { "master.mute", action::Mute }, { "bank.bank-", action::BankPrev }, { "bank.bank+", action::BankNext }, { "preset.bank-", action::BankPrev }, { "preset.bank+", action::BankNext } };
    if (auto* cs = j["channels"].getArray()) for (int c = 0; c < cs->size(); ++c) for (int kind : { (int) midi::CC, (int) midi::PC }) if (auto* o = (*cs)[c][kind == midi::CC ? "control_number" : "program_change"].getDynamicObject()) for (auto& e : o->getProperties()) if (auto* v = e.value.getArray()) for (auto& x : *v)
    {
        midi::Map m; m.kind = kind; m.num = e.name.toString().getIntValue(); m.chan = c; if (x.isObject()) { const auto w = where.find(x["preset_id"].toString()); if (w == where.end()) continue; m.target = action::PresetGoto; m.preset = w->second; } else for (auto& k : known) if (x.toString() == k.first) m.target = k.second; if (m.target == 0) continue;
        std::erase_if(l, [&](auto& y) { return y.kind == m.kind && y.num == m.num && (y.chan == m.chan || m.chan == 0); }); l.push_back(m); ++n;
    }
    if (n) setMaps(l); return n;
}

AudioProcessorEditor* GlutkernProcessor::createEditor() { return new GlutkernEditor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GlutkernProcessor(); }

// ---- Alle Saiten auf einmal stimmen
std::vector<int> GlutkernProcessor::stringTuning()
{
    std::vector<int> n; for (auto& t : StringArray::fromTokens(stringChoice, " ", {})) if (const int m = t.getIntValue(); m >= 20 && m <= 90) n.push_back(m);
    if (n.empty()) { if (auto* g = guitars.active()) n = g->tuning; else n = { 40, 45, 50, 55, 59, 64 }; } return n;
}
void GlutkernProcessor::chooseStrings(const String& notes) { stringChoice = notes; settings::set("stimmung", notes); strings.use(stringTuning()); }
void GlutkernProcessor::tickStrings() { if (! engine.tuning) { if (strings.strummed) strings.reset(); return; } strings.use(stringTuning()); strings.tick(engine.tuner); }
