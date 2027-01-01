#include "Auftritt.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif
using namespace juce;
using namespace gk;

namespace auftritt
{
String fill(const String& t, std::initializer_list<String> parts) { String r; const std::vector<String> v(parts); for (auto c = t.getCharPointer(); ! c.isEmpty(); ++c) { if (*c == '%' && c[1] >= '1' && c[1] < juce_wchar('1' + (int) v.size())) { ++c; r << v[size_t(*c - '1')]; } else r << String::charToString(*c); } return r; }
static String quoted(const String& s) { return String(CharPointer_UTF8("„")) + s + String(CharPointer_UTF8("“")); }
static String dB(float g) { return String(roundToInt(Decibels::gainToDecibels(g, -99.0f))) + " dB"; }

// ---- Geraete
bool isDeck(const String& n) { return n.removeCharacters(" -_").containsIgnoreCase("streamdeck"); }
bool isFoot(const String& n) { return ! isDeck(n) && ! n.startsWith("IAC") && ! n.startsWithIgnoreCase("Network") && ! n.startsWithIgnoreCase("Netzwerk"); }      // Verbindungen zwischen Programmen sind kein Fussschalter
Device device(GlutkernProcessor& p)
{
    Device d; d.deck = p.remote.connected; d.rate = p.getSampleRate(); d.buffer = p.getBlockSize();
   #if JucePlugin_Build_Standalone
    if (auto* h = StandalonePluginHolder::getInstance())
    {
        auto& m = h->deviceManager; d.app = true; d.muted = h->muteInput; const auto s = m.getAudioDeviceSetup(); d.in = s.inputDeviceName; d.out = s.outputDeviceName;
        if (auto* a = m.getCurrentAudioDevice(); a != nullptr && a->isOpen())
        {
            d.open = true; d.rate = a->getCurrentSampleRate(); d.buffer = a->getCurrentBufferSizeSamples(); d.ins = a->getActiveInputChannels().countNumberOfSetBits(); d.outs = a->getActiveOutputChannels().countNumberOfSetBits(); d.dropouts = m.getXRunCount();
            if (d.rate > 0) d.ms = (a->getInputLatencyInSamples() + a->getOutputLatencyInSamples() + p.getLatencySamples()) / d.rate * 1000; d.builtIn = d.ins > 0 && builtIn(d.in, true); d.builtOut = d.outs > 0 && builtIn(d.out, false);
        }
        for (auto& q : MidiInput::getAvailableDevices()) d.ports.push_back({ q.name, true, m.isMidiInputDeviceEnabled(q.identifier) });
        if (const auto x = m.createStateXml()) for (auto* e : x->getChildWithTagNameIterator("MIDIINPUT")) { const auto n = e->getStringAttribute("name"); if (std::none_of(d.ports.begin(), d.ports.end(), [&](auto& q) { return q.name == n; })) d.ports.push_back({ n, false, true }); }      // gemerkt, aber gerade nicht da. Kennungen wechseln, deshalb zaehlt der Name
    }
   #endif
    return d;
}
void settings()
{
   #if JucePlugin_Build_Standalone
    if (auto* h = StandalonePluginHolder::getInstance()) h->showAudioSettingsDialog();
   #endif
}
bool Ear::listen(bool want)
{
    if (want == on) return on;
   #if JucePlugin_Build_Standalone
    if (auto* h = StandalonePluginHolder::getInstance()) { if (want) h->deviceManager.addMidiInputDeviceCallback({}, this); else h->deviceManager.removeMidiInputDeviceCallback({}, this); on = want; }
   #endif
    if (! want) on = false; const ScopedLock l(lock); list.clear(); return on;
}
bool decode(const MidiMessage& m, midi::Last& r)
{
    if (m.isController()) r = { midi::CC, m.getControllerNumber(), m.getChannel(), m.getControllerValue(), 0 }; else if (m.isProgramChange()) r = { midi::PC, m.getProgramChangeNumber(), m.getChannel(), 127, 0 }; else if (m.isNoteOnOrOff()) r = { midi::Note, m.getNoteNumber(), m.getChannel(), m.isNoteOn() ? jmax(64, (int) m.getVelocity()) : 0, 0 }; else return false; return true;
}
void Ear::handleIncomingMidiMessage(MidiInput* from, const MidiMessage& m) { Heard h; if (! decode(m, h.m)) return; if (from != nullptr) h.device = from->getName(); const ScopedLock l(lock); if (list.size() < 256) list.push_back(h); }
std::vector<Ear::Heard> Ear::take() { const ScopedLock l(lock); return std::exchange(list, {}); }

Line judgeInterface(const Device& d, int fresh)
{
    Line r; r.grade = Good; const auto worse = [&](Grade g, const String& s) { r.grade = jmax(r.grade, g); r.more.add(s); }; const auto khz = String(d.rate / 1000, std::abs(d.rate / 1000 - std::round(d.rate / 1000)) < 0.01 ? 0 : 1);
    if (! d.app)
    {
        r.grade = Open; r.text = T("Im Plugin bestimmt die DAW das Interface. Prüfe Gerät und Latenz dort."); if (d.rate > 0) r.text << " " << fill(T("Glutkern bekommt %1 kHz, Puffer %2."), { khz, String(d.buffer) }); if (! d.running) { r.grade = Hint; r.more.add(T("Gerade kommt kein Audio aus der DAW.")); } return r;
    }
    if (! d.open) { r.grade = Bad; r.text = T("Kein Audiogerät offen. Schließ das Interface an und wähle es in den Audio-Einstellungen."); return r; }
    r.text = fill(T("%1, %2 kHz, Puffer %3, Latenz etwa %4 ms. Eingänge: %5, Ausgänge: %6."), { d.in == d.out || d.in.isEmpty() ? d.out : d.out.isEmpty() ? d.in : d.in + " / " + d.out, khz, String(d.buffer), String(d.ms, 1), String(d.ins), String(d.outs) });
    if (d.ins == 0) worse(Bad, T("Kein Eingang offen, die Gitarre kommt nicht an.")); else if (d.muted) worse(Bad, T("Der Eingang ist in den Audio-Einstellungen stummgeschaltet."));
    if (d.outs == 0) worse(Bad, T("Kein Ausgang offen, es ist nichts zu hören.")); if (! d.running) worse(Bad, T("Das Gerät ist offen, liefert aber gerade kein Audio."));
    if (d.builtIn) worse(Hint, T("Als Eingang ist das eingebaute Mikrofon des Macs gewählt.")); if (d.builtOut) worse(Hint, T("Als Ausgang ist der eingebaute des Macs gewählt."));
    if (d.ms > 20) worse(Hint, T("Die Latenz ist beim Spielen spürbar. Ein kleinerer Puffer hilft."));
    if (fresh > 0) worse(Hint, fill(T("Aussetzer während dieser Prüfung: %1. Ein größerer Puffer hilft."), { String(fresh) })); else if (d.dropouts > 0) r.more.add(fill(T("Aussetzer, seit das Gerät offen ist: %1. Während dieser Prüfung keine."), { String(d.dropouts) }));
    return r;
}
static StringArray portsOf(const Device& d, bool (*which)(const String&), bool there, bool on) { StringArray r; for (auto& q : d.ports) if (which(q.name) && q.there == there && q.on == on) r.addIfNotAlreadyThere(q.name); return r; }
Line judgeFeet(const Device& d, int maps, Pressed got)
{
    Line r; r.grade = Good; const auto count = maps > 0 ? fill(T("Belegungen: %1."), { String(maps) }) : T("Es ist keine einzige Funktion belegt."); const auto worse = [&](Grade g) { r.grade = jmax(r.grade, g); };
    if (! d.app) { if (! got.any) worse(Open); r.text = (got.any ? T("Ein Tritt kam an.") : T("Im Plugin kommt MIDI aus der DAW. Ob der Fußschalter ankommt, zeigt nur ein Tritt.")) + " " + count; }
    else
    {
        const auto on = portsOf(d, isFoot, true, true), off = portsOf(d, isFoot, true, false), lost = portsOf(d, isFoot, false, true); const Grade g = on.isEmpty() ? Bad : Hint; StringArray s;
        if (! on.isEmpty()) s.add(fill(T("Verbunden und aktiv: %1."), { on.joinIntoString(", ") }));
        if (! lost.isEmpty()) { worse(g); s.add(fill(T("Eingerichtet, aber nicht verbunden: %1."), { lost.joinIntoString(", ") })); } if (! off.isEmpty()) { worse(g); s.add(fill(T("Verbunden, aber in den Audio-Einstellungen nicht eingeschaltet: %1."), { off.joinIntoString(", ") })); }
        if (s.isEmpty()) { worse(Hint); s.add(T("Kein Fußschalter verbunden.")); } s.add(count); if (got.any) s.add(T("Ein Tritt kam an.")); r.text = s.joinIntoString(" ");
    }
    if (maps == 0) worse(Bad); if (got.unknown) worse(Hint); return r;
}
Line judgeDeck(const Device& d, Pressed got)
{
    Line r; StringArray s; const bool on = ! portsOf(d, isDeck, true, true).isEmpty(), off = ! on && ! portsOf(d, isDeck, true, false).isEmpty(); if (! d.deck && ! on && ! off && ! got.any && d.app) { r.grade = Hint; r.text = T("Kein Signal vom Stream Deck. Läuft die Stream-Deck-App?"); return r; }
    s.add(d.deck ? T("Glutkern-Plugin im Stream Deck: verbunden.") : T("Glutkern-Plugin im Stream Deck: nicht verbunden.")); if (d.app) s.add(on ? T("MIDI-Weg: offen.") : off ? T("MIDI-Weg: da, aber in den Audio-Einstellungen nicht eingeschaltet.") : T("MIDI-Weg: keiner."));
    s.add(got.any || got.unknown ? T("Ein Tastendruck kam an.") : T("Ob das Gerät selbst angeschlossen ist, zeigt nur ein Tastendruck.")); r.text = s.joinIntoString(" ");
    r.grade = off || got.unknown ? Hint : ! got.any ? Open : d.deck ? Good : Hint; return r;
}
String meaning(const GlutkernProcessor& p, int kind, int num, int chan)
{
    const auto own = p.ownKey(); const auto maps = p.maps(); const auto hits = [&](const midi::Map& m) { return m.kind == kind && m.num == num && (m.chan == 0 || m.chan == chan) && m.target != 0; }; bool mine = false; for (auto& m : maps) mine = mine || (hits(m) && m.only.isNotEmpty() && m.only == own);      // wie publish(): was nur fuer dieses Preset gilt, geht vor
    StringArray r; for (auto& m : maps) if (hits(m) && (mine ? m.only == own && m.only.isNotEmpty() : m.only.isEmpty())) r.addIfNotAlreadyThere(p.targetName(m.target) + (m.target == action::PresetGoto && m.preset.isNotEmpty() ? ": " + File::createFileWithoutCheckingPath("/" + m.preset).getFileNameWithoutExtension() : String()));
    if (r.isEmpty() && kind == midi::PC && p.pcDirect) return fill(T("Preset %1 der Bank"), { String(num + 1) }); return r.joinIntoString(", ");
}

// ---- Setlist
namespace
{
struct Reader      // jede Datei nur einmal oeffnen, auch wenn sie in vielen Schritten vorkommt
{
    std::map<String, String> seen; AudioFormatManager formats; double rate; bool eco; int models = 0, cabs = 0, tracks = 0;
    Reader(double r, bool e) : rate(r > 0 ? r : 48000), eco(e) { formats.registerBasicFormats(); }
    template <typename F> String once(const File& f, int& count, F&& test) { const auto k = f.getFullPathName(); if (const auto i = seen.find(k); i != seen.end()) return i->second; const auto r = test(); if (r.isEmpty()) ++count; return seen[k] = r; }
    static String say(const char* what, const File& f) { return T(what) + " " + f.getFileName(); }
    String model(const File& f) { return once(f, models, [&]() -> String { if (! f.existsAsFile()) return say("Modell fehlt:", f); try { Amp::load(f, rate, 512, eco); return {}; } catch (const std::exception&) { return say("Modell nicht lesbar:", f); } }); }      // wirklich laden: nur so faellt ein kaputtes Modell auf
    String impulse(const File& f) { return once(f, cabs, [&]() -> String { if (! f.existsAsFile()) return say("Box fehlt:", f); const std::unique_ptr<AudioFormatReader> in(formats.createReaderFor(f)); AudioBuffer<float> b(1, 64); return in && in->lengthInSamples > 1 && in->read(&b, 0, 64, 0, true, false) ? String() : say("Impuls nicht lesbar:", f); }); }
    String profile(const File& f) { int n = 0; return once(f, n, [&]() -> String { return ! f.existsAsFile() ? say("Klangprofil fehlt:", f) : ToneProfile::load(f).valid ? String() : say("Klangprofil nicht lesbar:", f); }); }
    String track(const File& f) { return once(f, tracks, [&]() -> String { if (! f.existsAsFile()) return say("Backing-Track fehlt:", f); const std::unique_ptr<AudioFormatReader> in(formats.createReaderFor(f)); AudioBuffer<float> b(2, 256); if (! in || in->lengthInSamples <= 0 || in->sampleRate < 1000 || ! in->read(&b, 0, 256, 0, true, true)) return say("Backing-Track nicht lesbar:", f); return double(in->lengthInSamples) / in->sampleRate > Practice::MaxMinutes * 60.0 + 1 ? say("Backing-Track länger als 30 Minuten:", f) : String(); }); }
};
struct Sound { bool there = false, valid = false; std::unique_ptr<Patch> patch; };
}
Scan scan(GlutkernProcessor& p, const String& name, const std::function<bool()>& stop)
{
    Scan r; auto& s = r.set; if (name.isEmpty()) { s.grade = Hint; s.text = Setlists::names().isEmpty() ? T("Es gibt noch keine Setlist.") : T("Keine Setlist gewählt."); return r; }
    std::vector<Setlists::Step> steps; const auto f = Setlists::fileOf(name); if (! f.existsAsFile() || ! Setlists::read(f, steps)) { s.grade = Bad; s.text = fill(T("Die Setlist %1 fehlt oder ist nicht lesbar."), { quoted(name) }); return r; }
    if (steps.empty()) { s.grade = Bad; s.text = fill(T("Die Setlist %1 ist leer."), { quoted(name) }); return r; }
    Reader files(p.getSampleRate(), p.globalNow(GQuality) > 0.5f); std::map<String, Sound> sounds; std::vector<Loud> loud; int bad = 0, hints = 0; s.grade = Good;
    for (int i = 0; i < (int) steps.size(); ++i)
    {
        if (stop()) return r; const auto& e = steps[(size_t) i]; const auto preset = File::createFileWithoutCheckingPath("/" + e.preset).getFileNameWithoutExtension(), title = e.title.isNotEmpty() ? e.title : e.song.isNotEmpty() ? e.song : preset;
        const auto tell = [&](Grade g, const String& what) { s.grade = jmax(s.grade, g); ++(g == Bad ? bad : hints); s.more.add(fill(T("Schritt %1"), { String(i + 1) }) + (title.isNotEmpty() ? " " + quoted(title) : String()) + ": " + what); };
        std::vector<Cue> cues; if (e.lost) tell(Bad, T(Songs::fileOf(e.song).existsAsFile() ? "Song nicht lesbar:" : "Song fehlt:") + " " + e.song); else if (e.song.isNotEmpty()) { Songs::Song q; if (! Songs::read(Songs::fileOf(e.song), q)) tell(Bad, T("Song nicht lesbar:") + " " + e.song); else if (q.track != File()) { if (q.autoCue && ! (e.own && e.part)) cues = q.cues; if (const auto w = files.track(q.track); w.isNotEmpty()) tell(Bad, w); } }
        auto& k = sounds[e.preset]; if (! k.patch) { k.patch = std::make_unique<Patch>(); const auto pf = library::presets().getChildFile(e.preset); k.there = e.preset.isNotEmpty() && pf.existsAsFile(); if (const auto x = k.there ? parseXML(pf) : nullptr) if (const auto t = ValueTree::fromXml(*x); t.hasType("Glutkern")) { *k.patch = Patch::fromTree(t); k.valid = true; } }
        if (! k.valid) { tell(Bad, k.there ? T("Preset nicht lesbar:") + " " + preset : T("Preset fehlt:") + " " + preset); continue; }
        const auto& q = *k.patch; const int c = q.valid[e.scene] ? e.scene : q.scene; if (c != e.scene) tell(Bad, T("Diese Szene gibt es im Preset nicht mehr")); for (auto& w : cues) if (! w.boost() && ! q.valid[w.what]) { tell(Bad, T("Ein Wechsel führt zu einer Szene, die es im Preset nicht mehr gibt")); break; }
        for (auto& l : q.chain.lane) for (int b : l)
        {
            const auto& z = q.chain.slot[b]; if (z.type != TNam && z.type != TCab && z.type != TMatch) continue; const Grade g = q.v[c][onOf(b)] > 0.5f ? Bad : Hint;      // in dieser Szene aus: faellt erst beim Einschalten auf
            for (auto* path : { &z.file, &z.file2 }) { if (path->isEmpty() || stop()) continue; const auto d = library::resolve(*path, library::folderOf(z.type)); if (const auto w = z.type == TNam ? files.model(d) : z.type == TCab ? files.impulse(d) : files.profile(d); w.isNotEmpty()) tell(g, w + (g == Hint ? " " + T("(in dieser Szene aus)") : String())); }
        }
        Loud v; v.step = i + 1; v.name = title; v.known = p.knownLevel(q, c, v.db); loud.push_back(v);
    }
    if (stop()) return r; s.text = fill(T("%1 gelesen. Schritte: %2, Presets: %3, Modelle: %4, Boxen: %5, Tracks: %6."), { quoted(name), String((int) steps.size()), String((int) std::count_if(sounds.begin(), sounds.end(), [](auto& x) { return x.second.valid; })), String(files.models), String(files.cabs), String(files.tracks) }) + " " + (bad > 0 ? fill(T("Fehler: %1."), { String(bad) }) : hints > 0 ? T("Alles Nötige ist da.") : T("Alles ist da."));
    r.loud = judgeLoudness(loud, p.globalNow(GAutoLvl) > 0.5f); return r;
}
Line judgeLoudness(const std::vector<Loud>& l, bool measuring)
{
    Line r; r.grade = Good; std::vector<float> v; for (auto& x : l) if (x.known) v.push_back(x.db); const int miss = int(l.size() - v.size()); if (miss > 0) { r.grade = Hint; r.more.add(fill(T(measuring ? "Schritte ohne Messwert von Auto-Pegel: %1. Glutkern misst sie im Hintergrund." : "Schritte ohne Messwert von Auto-Pegel: %1. Auto-Pegel ist aus, ihre Lautstärke bleibt ungeprüft."), { String(miss) })); } if (v.size() < 2) return r;
    std::sort(v.begin(), v.end()); const float mid = v[v.size() / 2]; bool any = false; for (auto& x : l) if (x.known && std::abs(x.db - mid) > 3) { any = true; r.grade = Hint; r.more.add(fill(T(x.db > mid ? "Schritt %1 %2 ist %3 dB lauter als die Mitte der Setlist." : "Schritt %1 %2 ist %3 dB leiser als die Mitte der Setlist."), { String(x.step), quoted(x.name), String(std::abs(x.db - mid), 1) })); }
    if (! any && miss == 0) r.text = T("Die Setlist ist gleichmäßig laut."); return r;
}

// ---- Pegel
void Meter::feed(double t, float i, float chain, float o)
{
    nowIn = i; nowOut = o; if (done()) return; waited += t; if (i > db(Quiet)) heard += t; in = jmax(in, i); out = jmax(out, o);
    const float a = chain <= 0.89f ? chain : 0.89f + 0.11f * std::atanh(jmin(0.9999f, (chain - 0.89f) / 0.11f)); over = jmax(over, a);      // vor den Begrenzer in Engine::process zurueckgerechnet; am Ende seiner Kennlinie nur noch ungefaehr
}
Line Meter::line(bool silent) const
{
    Line r; if (! done()) { r.text = T("Spiel ein paar Sekunden, so kräftig wie auf der Bühne."); return r; } r.grade = Good; if (heard < 0.3) { r.grade = Hint; r.text = T("Kein Signal am Eingang gehört. Prüfe Kabel, Lautstärke der Gitarre und den gewählten Eingang."); return r; }
    const auto say = [&](Grade g, const String& s) { r.grade = jmax(r.grade, g); r.text << (r.text.isEmpty() ? "" : " ") << s; }; const auto top = dB(in); const float x = Decibels::gainToDecibels(in);
    if (x >= Clip) say(Bad, T("Eingang übersteuert. Dreh den Gain am Interface zurück.")); else if (x >= High) say(Hint, fill(T("Eingang knapp vor dem Übersteuern, Spitze %1. Dreh den Gain am Interface etwas zurück."), { top })); else if (x < Low) say(Hint, fill(T("Eingang zu leise, Spitze %1. Dreh den Gain am Interface auf."), { top })); else say(Good, fill(T("Eingang gut, Spitze %1."), { top }));
    if (silent) { say(Hint, T("Glutkern ist gerade stummgeschaltet, der Ausgang ist deshalb nicht geprüft.")); return r; } const float o = Decibels::gainToDecibels(over);
    if (out > 1.0f) say(Bad, T("Ausgang übersteuert. Dreh Ausgang, Track oder Drums leiser.")); else if (o > Hard) say(Bad, T("Ausgang viel zu laut, der Begrenzer greift stark ein. Dreh den Ausgang leiser.")); else if (o > 0) say(Hint, T("Der Begrenzer am Ausgang greift bei lauten Stellen ein.")); else if (out < db(-60)) say(Bad, T("Am Ausgang kommt nichts an.")); else say(Good, fill(T("Ausgang gut, Spitze %1."), { dB(out) }));
    return r;
}

Line join(const Line& a, const Line& b) { Line r(a); if (a.grade == Busy) return r; r.grade = jmax(a.grade, b.grade); if (b.text.isNotEmpty()) r.text << " " << b.text; r.more.addArray(b.more); return r; }
Line verdict(const Line* l, int n)
{
    int c[5] {}; for (int i = 0; i < n; ++i) ++c[l[i].grade]; Line r; StringArray s; if (c[Bad]) s.add(fill(T("Probleme: %1"), { String(c[Bad]) })); if (c[Hint]) s.add(fill(T("Hinweise: %1"), { String(c[Hint]) })); if (c[Open]) s.add(fill(T("Nicht prüfbar: %1"), { String(c[Open]) })); if (c[Busy]) s.add(fill(T("Läuft noch: %1"), { String(c[Busy]) })); r.more = s;
    if (c[Bad]) { r.grade = Bad; r.text = T("Noch nicht bereit"); } else if (c[Busy]) { r.grade = Busy; r.text = T("Prüfung läuft"); } else if (c[Hint]) { r.grade = Hint; r.text = T("Spielbar, mit Hinweisen"); } else if (c[Open]) { r.grade = Open; r.text = T("Bisher alles gut, noch nicht alles geprüft"); } else { r.grade = Good; r.text = T("Bereit für den Auftritt"); } return r;
}
}
