#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Saiten.h"
#include "Pegel.h"
#include "LoopFiles.h"
#include "Remote.h"
#include "Handy.h"
#include "Midi.h"
#include "Bias.h"
#include "Uebung.h"
#include "Raw.h"
#include "Setlist.h"
#include "Song.h"
#include "Board.h"
#include "TonSitzung.h"
#include "Finder.h"
#include "Tone3000.h"
#include "Griffbrett.h"
#include "Sicherung.h"
#include "Coach.h"
#include "Video.h"
#include "Mund.h"
#include "MidiAusgabe.h"

// Ordner fuer Modelle, Cabs, Presets und MIDI-Belegung: ~/Music/Glutkern
namespace library
{
void setRoot(const juce::File&);        // nur fuer Tests
juce::File root();
juce::File models();
juce::File cabs();
juce::File tones();                      // Klangprofile vom Tone-Match
juce::File folderOf(int type);           // wo die Dateien eines Bausteins liegen
juce::File presets();
juce::File loops();
juce::File import(const juce::File& source, const juce::File& destDir); // kopiert, verschiebt nie
juce::File resolve(const juce::String& storedPath, const juce::File& dir);
juce::String inPresets(const juce::File&);   // Pfad unter Presets, auch unter Windows mit /: Setlists, Songs und Favoriten passen so auf beide Systeme
juce::File named(const juce::String& path);  // nur fuer den Namen: nimmt Pfade von Mac und Windows, ganze und solche unter einem Ordner
juce::Array<juce::File> audioFiles(const juce::File& dir, const juce::String& pattern);
juce::String prettyName(const juce::File&);
}
namespace settings { juce::String get(const juce::String& key, const juce::String& def = {}); void set(const juce::String& key, const juce::String& value); void loadLanguage(); }   // einstellungen.xml, gilt fuer App und Plugins
// Globale Regler: gehoeren zum Interface und zur Buehne, nicht zum Preset
enum Global { GInCh, GInGain, GOutGain, GQuality, GScene, GAutoLvl, GLoopLvl, GMorph, GMorphTo, GTempo, GHostSync, GSleep, GGate, GGateThr, GGateRel, GDenoise, GTranspose, GTunerMute, GMorphTime, GMorphAuto, GLoopFadeTime, GLoopThr, GLoopSnap, GBoost, GBoostDb, GBoostMid, GBoostBass, GBoostPlace, GBoostHall, GBoostFade, NumGlobals };      // GBoostDb bis GBoostFade in der Reihenfolge von gk::BoostKnob

class GlutkernProcessor : public juce::AudioProcessor, private juce::Timer,
                          private juce::AudioProcessorValueTreeState::Listener, private juce::AudioProcessorListener
{
public:
    static constexpr int NumScenes = gk::NumScenes;
    explicit GlutkernProcessor(bool offline = false);                        // offline: unsichtbare Instanz fuer den Raw-Export
    ~GlutkernProcessor() override;

    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Glutkern"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- Zweiter Ausgang ohne Boxensimulation, siehe Ausgang.h. Gehoert zum Interface, nicht zum Preset, und ist kein Host-Parameter.
    enum { AmpOff, AmpSides, AmpPair };                 // AmpSides: links mit Box, rechts ohne, beides mono. AmpPair: Ausgaenge 3 und 4
    bool ampPossible() const { return ampForTest || (wrapperType == wrapperType_Standalone && ! offlineOnly); } bool ampForTest = false;
    void setAmpOut(int mode, bool remember = true); int ampOut() const { return ampMode; } std::unique_ptr<juce::RangedAudioParameter> ampLevel;

    // ---- Video-Aufnahme, siehe Video.h. Nur in der App: im Plugin fehlt der Kamerateil, video bleibt leer.
    void enableVideo() { if (! video && kamera::system() != nullptr) { video = std::make_unique<video::Recorder>(*this); mouth = std::make_unique<mund::Auge>(); engine.mouth = &mouth->form; } } std::unique_ptr<video::Recorder> video; std::unique_ptr<mund::Auge> mouth; void followMouth(); bool mouthAsked() const; int mouthTick = 0, mouthIdle = 0; bool videoWish = false;      // videoWish: die Oberflaeche soll die Seite oeffnen

    // ---- Gitarre als MIDI-Keyboard, siehe MidiAusgabe.h. Nur in der App: eine DAW hat eigene Wege fuer MIDI, und zwei Anschluesse gleichen Namens verwirren
    midiout::Keyboard keyboard; bool keyboardPossible() const { return keyboardForTest || (wrapperType == wrapperType_Standalone && ! offlineOnly); } bool keyboardForTest = false; bool keyboardResting() const { return engine.tuning && engine.tuneMute; }      // wie der Klang: ein offener Tuner haelt nur dann still, wenn er auch stumm schaltet
    int keyboardTick = 0;

    // ---- Kette (nur Nachrichten-Thread)
    const gk::Chain& chain() const { return current; }
    int addBlock(int type, int lane, int index, const juce::File& = {});   // Platznummer oder -1, wenn alle 16 belegt sind
    void removeBlock(int slot);
    void moveBlock(int slot, int lane, int index);
    int duplicateBlock(int slot);
    Board boardOf(const std::vector<int>& slots); std::vector<int> insertBoard(const Board&, int lane, int index, int* lost = nullptr); int boardsRead = 0;      // Pedalboards, siehe Board.h. boardsRead zaehlt hoch, wenn eine Sicherung sie zurueckgebracht hat
    void changeType(int slot, int type);
    void setFile(int slot, const juce::File&); void setFile2(int slot, const juce::File&); void swapFiles(int slot);      // 2: zweites NAM-Modell, zwischen beiden blendet der sechste Regler
    t3k::Service& tones(); void openTones(); void setTonesKey(const juce::String&); void fetchTone(int slot, bool second, const t3k::Model&); std::unique_ptr<t3k::Service> toneService;      // TONE3000, entsteht erst beim Oeffnen der Seite
    bool setSplit(bool);                      // false: zu wenig freie Plaetze, um Amp und Box zu kopieren
    void resetBlock(int slot);
    juce::File blockFile(int slot) const; juce::File blockFile2(int slot) const;
    juce::String blockError(int slot) const;
    float blockLevel(int slot) const;
    bool mouthShape(int slot, float& open, float& wide) const;      // Talkbox: wie der Mund gerade steht
    void synthFeel(int slot, int from, int to);      // Klang aus der Liste gewaehlt: Anschwellen, Ausklang und Gleiten passend stellen, aber nur, wo der Spieler nichts verstellt hat
    bool sustainState(int slot, float& held, float& howl) const;      // Endlos-Sustain: wie viel vom Ton gehalten ist und wie weit das Feedback, je 0 bis 1
    static bool momentary(int target);  // Schalter, den man auch nur kurz halten will
    int synthKeys(int slot) const;      // Synth-Gitarre: klingende Toene, Bit 0 = C
    bool harmonyNotes(int slot, int& heard, int& one, int& two) const;      // Harmonizer: gespielter Ton und Stimmen als MIDI-Nummern, -1 = keiner
    std::atomic<bool> micFree { true };                             // zweiter Eingang steht fuer eine Stimme bereit
    bool measuring() const { return trimsDue; }        // Lautheit der letzten Aenderung noch nicht gemessen
    juce::RangedAudioParameter* value(int v) const { return pv[v]; }        // gk::Val, onOf(), knobOf()
    juce::RangedAudioParameter* global(int g) const { return pg[g]; }
    float valueNow(int v) const { return rv[v]->load(); }
    float globalNow(int g) const { return rg[g]->load(); }
    void setValue(int v, float real);  void setGlobal(int g, float real);
    static const char* globalId(int g); static juce::String valueId(int v);
    bool busy() const { return built != gen; }
    juce::uint32 structure() const { return revision; }                      // aendert sich bei jedem Umbau der Kette

    void remember(); void undo(); void redo(); bool canUndo() const { return ! past.empty(); } bool canRedo() const { return ! future.empty(); }
    bool dirty = false;

    // ---- Presets: Unterordner sind Baenke
    juce::StringArray banks() const;
    juce::Array<juce::File> bankFiles(const juce::String& bank) const;       // in gespeicherter Reihenfolge
    void saveOrder(const juce::String& bank, const juce::Array<juce::File>&);
    void savePreset(const juce::File&);
    bool loadPreset(const juce::File&, int scene = -1);                                      // eigenes Format oder BIAS X
    void newPreset();
    void stepPreset(int); void stepBank(int); void stepFavourite(int);
    bool isFavourite(const juce::File&) const; void setFavourite(const juce::File&, bool);
    juce::Array<juce::File> favourites() const;
    juce::File presetFile; juce::String presetName, bank; int notes = 0;    // notes: nicht uebertragbare BIAS-Bausteine
    struct ImportResult { int written = 0, kept = 0, failed = 0, partial = 0; };
    ImportResult importBias(const std::function<bool(float)>& progress, bool refresh = false);     // darf im Hintergrund laufen
    int importBiasMidi();

    Setlists sets { *this };                                                // Setlist fuer Auftritte
    Songs songs { *this };                                                  // Preset, Tempo, Track, Drums und Notizen zusammen

    Backups backups { *this }; void libraryRestored(bool midi, bool settings, bool practice, const juce::StringArray& presets);      // Automatische Sicherung. libraryRestored: Dateien der Bibliothek sind neu, alles Gemerkte nachlesen

    // ---- Verlauf und A/B-Vergleich (Verlauf.cpp)
    bool hear(const juce::File& version); void stopHearing(); juce::File hearing() const { return heard; } gk::Patch ownPatch();      // Probehoeren: der eigene Stand bleibt unberuehrt. Sichern macht aus dem Gehoerten das Preset
    void compareStart(); void compareTo(int side); void compareEnd(int side); void compareCopy();      // compareCopy: die klingende Seite auf die andere uebertragen
    int comparing() const { return abSide; } bool compareEven() const { return abEven; } void setCompareEven(bool e) { abEven = e; } bool compareBusy() const { return refDue || trimsDue; }     // comparing: -1 aus, 0 A, 1 B

    // ---- Sound-Finder: wie Probehoeren, nur mit einem Klang aus dem Speicher statt aus einer Datei
    void hearFound(gk::Patch, float ref); bool finding() const { return foundOn; } void keepFound();      // ref: Ausgleich des eigenen Sounds, damit es auch ohne Auto-Pegel gleich laut bleibt
    bool measureFor(gk::Patch& q, juce::uint32 mask, const std::function<bool()>& stop) const { return measure(q, mask, sr, rg[GQuality]->load() > 0.5f, rg[GInGain]->load(), stop); }

    // ---- Szenen
    void setScene(int); int scene() const { return active; } bool sceneUsed(int s) const { return sceneValid[s] || s == shown; }
    void renameScene(int, const juce::String&); juce::String sceneName(int s) const { return names[s].isEmpty() ? juce::String(s + 1) : names[s]; } void copyScene(int from, int to); void clearScene(int);
    // Morph-Fahrt: blendet in GMorphTime Sekunden zu einer Szene und macht sie am Ende zur aktiven. Gerechnet wird sie im Audio-Thread.
    enum { MorphStart = 100, MorphReturn }; void morph(int what = MorphStart) { rideAsk = what; }      // 0..7: zu dieser Szene, MorphStart: zum Morph-Ziel, MorphReturn: hin und zurueck
    int morphingTo() const { return rideTo; } float morphPos() const { return ridePos; }               // -1: gerade keine Fahrt

    // ---- Solo-Boost: gilt fuer alle Presets oder hat in einem Preset eigene Werte
    bool boostOwn() const { return ownBoost; } void setBoostOwn(bool); bool boostOn() const { return rg[GBoost]->load() > 0.5f; } enum BoostKey { KeyMouse, KeyMidi, KeyPhone, KeyDeck, NumKeys };
    void boostKey(int from, bool down, double seconds);                     // kurz tippen schaltet um, gehalten gilt er nur so lange
    gk::CueRider cues; std::atomic<int> cueBoost { -1 }; void rideCues(int n);      // Wechsel aus dem Song. cueBoost: gilt sofort, bis der Nachrichten-Thread den Schalter nachgestellt hat
    void boostKey(int from, bool down) { boostKey(from, down, juce::Time::getMillisecondCounterHiRes() * 0.001); }
    // ---- Virtuelles Tuning (Stimmung.h): gehoert zum Preset. Ruht, wenn die Gitarre laut Profil nicht in E-Standard gestimmt ist, sonst wuerde doppelt verschoben.
    gk::Tune tune() const { gk::Tune t; t.mode = tuneMode; t.limit = tuneLimit; t.chords = tuneChords; return t; } void setTune(gk::Tune); bool tuneResting() const { return tuneRest; } void toggleTune();
    static int playedNote(int string) { static const int n[] { 40, 45, 50, 55, 59, 64 }; return n[string]; } int soundingNote(int string) const { const auto t = tune(); return playedNote(string) + transpose() + (tuneRest ? 0 : t.all() + (string == 0 ? t.low() : 0)); }
    // ---- Bewegte Regler (Bewegung.h). Die Stellung des Reglers bleibt, wo sie ist, deshalb vertragen sie sich mit MIDI, Host, Szenen und Morph.
    gk::Move move(int i) const { return moves.get(i); } bool movable(int v) const; int moveCount() const { return moves.count; } int moveOf(int v) const; void setMove(int i, gk::Move); int addMove(int v, int source); void removeMove(int i);      // moveOf, addMove: Nummer oder -1
    float movedTo(int v) const; juce::Range<float> moveReach(int v) const; void touched();      // movedTo: wo der Regler gerade klingt oder -1. moveReach: wie weit er um seine Stellung wandert, beides als Anteil am Reglerweg. touched: vor einer Aenderung, fuer Rueckgaengig
    bool showFinder = false;           // die Seite Sound-Finder ist offen, dann schaltet A/B zwischen ihren beiden Seiten
    int moveWish = -1;                  // die Oberflaeche soll die Seite mit dieser Bewegung zeigen

    // ---- Bedienung und MIDI
    void perform(int target, float value = 1, int uid = 0);
    juce::String targetName(int target) const; static juce::String targetKey(int); static int targetFromKey(const juce::String&);
    std::vector<midi::Map> maps() const { return mapping; } void setMaps(std::vector<midi::Map>);
    void learn(int target, bool own = false); int learningTarget() const { return learnTarget; } juce::String mapText(int target) const; void clearTarget(int target);
    const midi::Map* mapOf(int target) const; void assign(int target, int kind, int num, int mode = -1, bool own = false); juce::String shares(const midi::Map&) const;   // shares: was derselbe Schalter sonst noch ausloest
    int groupForSlot(int slot) const; int switchTarget(int slot) const; juce::String ownKey() const { return presetFile.isAChildOf(library::presets()) ? library::inPresets(presetFile) : juce::String(); } void presetMoved(const juce::File& from, const juce::File& to);
    bool showLooper = false, showLive = false;         // showLive: Live-Ansicht, siehe LiveView.h
    bool showNeck = false; griffbrett::State neck { *this };      // Griffbrett an der Stelle der Kette, siehe GriffbrettView.h
    Practice practice; bool showPractice = false; gk::LoopClock loopClock() const;      // Metronom, Schlagzeug und Backing-Track, unabhaengig vom Preset
    int targetForValue(int v) const;
    midi::Last lastMidi() const { return { mKind, mNum, mChan, mVal, mCount }; }
    // ---- Auftritts-Check (Auftritt.h): hoert nur zu. Alles laeuft von selbst aus, wenn die Seite verschwindet.
    struct Probe
    {
        std::atomic<float> quiet { 0 }; juce::AbstractFifo fifo { 64 }; midi::Last seen[64] {};                      // quiet: so viele Sekunden loesen MIDI-Nachrichten nichts aus und landen nur in seen
        std::atomic<bool> listen { false }; std::atomic<int> samples { 0 }; std::atomic<float> in { 0 }, chain { 0 }, out { 0 };      // Spitzen: am Interface, hinter der Kette, mit Track und Drums
        void heard(const midi::Last& m) { int a, n, b, k; fifo.prepareToWrite(1, a, n, b, k); if (n > 0) { seen[a] = m; fifo.finishedWrite(1); } }
        static void top(std::atomic<float>& x, const float* p, int n) { x = std::max(x.load(), gk::Block::peakOf(p, n)); }
    } probe;
    bool knownLevel(const gk::Patch&, int scene, float& db);      // wie laut die Szene gegen das Ziel von Auto-Pegel ankommt, nur aus vorhandenen Messwerten
    bool pcDirect = true; void saveMidi(); std::function<void()> onMaps;

   #ifdef GK_TESTS
    bool autoScan = false; gk::Patch patch0() { return patch(); }      // der klingende Sound, auch beim Probehoeren
    void trimForTest(float to) { auto x = patch(); x.trim[active] = to; x.haveTrims = true; apply(x, true); }
   #else
    bool autoScan = true;
   #endif
    int measureLibrary(const std::function<bool()>& stop);      // misst fehlende Presets, liefert die Zahl der neuen Werte oder -1, wenn schon jemand misst
    void measureNow(juce::uint32 sceneMask); float trimOf(int s) const { return trims[s]; }
    void update() { timerCallback(); }  void waitBuilt();                    // Tests ohne laufende Nachrichtenschleife
    juce::String status() const; double tempo() const { return bpmNow; } bool tempoFromHost() const { return hostTempo; } void setTempo(double bpm); void setTranspose(int); int transpose() const { return juce::roundToInt(globalNow(GTranspose)); }

    juce::AudioProcessorValueTreeState apvts;
    gk::StringTuner strings; juce::String stringChoice; std::vector<int> stringTuning(); void chooseStrings(const juce::String& notes); void tickStrings();      // alle Saiten auf einmal stimmen, nur Oberflaeche. stringChoice: MIDI-Noten der Leersaiten, leer = wie das aktive Gitarren-Profil
    gk::Engine engine; std::atomic<float> load { 0 }; LoopFiles loops { engine.looper }; Remote remote { engine.looper, loops, engine.tuner, engine.tuning };
    Handy handy { *this };                                                   // Fernbedienung im Handy-Browser
    ToneMatch match { *this }; SoundFinder finder { *this }; std::shared_ptr<gk::Block> blockAt(int slot) const { const juce::ScopedLock l(liveLock); return live[slot]; }
    gitarre::Rack guitars { *this }; raw::Studio studio { *this }; coach::Coach coach { *this }; void restoreTake(const juce::ValueTree&); void recallGuitar(const juce::ValueTree&); const bool offlineOnly;

private:
    juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override; void showRemote(); int remoteTick = 0;
    void parameterChanged(const juce::String&, float) override;
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int) override;
    void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int) override;
    static void put(juce::RangedAudioParameter*, float real); bool hadLoop = true;

    gk::Patch patch(); void apply(const gk::Patch&, bool reuse); void edited(); void rebuild(bool reuse);
    void build(int wanted, const gk::Chain&, std::array<float, gk::NumVals>, bool reuse, bool now);
    void storeScene(int); void syncScene(); void tap(double seconds); void applyGlobals(const juce::ValueTree&);
    void loadMidi(); void publish(); void handleMidi(const juce::MidiBuffer&, int n); void fire(const midi::Lite&, float v, double t); static int loopCommand(int target);
    void push(int type, int a, float v, double t, int uid);
    void requestMeasure(juce::uint32 mask);
    // Gleich laute Presets (Pegel.cpp)
    pegel::Buch levels; std::atomic<bool> trimsEven { false }; juce::uint32 scanAt = 0; std::atomic<int> scanId { 0 }; int fillTrims(gk::Patch&, juce::uint32 mask); void settle(gk::Patch&); void scanLevels(int ms); void pollScan();
    struct Scanner : juce::Thread { GlutkernProcessor& p; explicit Scanner(GlutkernProcessor& o) : Thread("Glutkern Pegel"), p(o) {} void run() override; } scanner { *this };
    bool morphAction(int target, float v, bool audio); void aimAt(int s, bool audio); void rideBegin(); void rideStep(int n); void rideEnd(); void blendTo(float* v, float& tr, float w, int to) const; void mixed(float* v, float& tr) const; void moveKnobs(float* v, int n, double bpm);
    static bool measure(gk::Patch&, juce::uint32 mask, double sr, bool eco, float inDb, const std::function<bool()>& stop);
    juce::uint32 validScenes() const { juce::uint32 m = 1u << active.load(); for (int i = 0; i < NumScenes; ++i) if (sceneValid[i]) m |= 1u << i; return m; }

    std::atomic<float>* rv[gk::NumVals] {}; juce::RangedAudioParameter* pv[gk::NumVals] {}; std::atomic<float>* rg[NumGlobals] {}; juce::RangedAudioParameter* pg[NumGlobals] {};
    std::atomic<int> types[gk::NumSlots]; double sr = 48000; int block = 512; bool prepared = false, fresh = true;

    gk::Chain current; juce::uint32 revision = 0; std::shared_ptr<gk::Block> live[gk::NumSlots], twins[gk::NumSlots]; std::atomic<int> ampMode { AmpOff }; std::vector<float> ampL, ampR; float ampSaved = 0; int ampTick = 0; bool liveReusable = true;
    mutable juce::CriticalSection liveLock; juce::CriticalSection buildLock; std::atomic<int> gen { 1 }, built { 0 }, newLatency { 0 }; std::atomic<bool> reloadWanted { false };
    std::vector<juce::ValueTree> past, future; juce::ValueTree snapshot(); void restore(const juce::ValueTree&); double lastRemember = 0;

    std::atomic<float> sceneVal[NumScenes][gk::NumVals] {}; std::atomic<bool> sceneValid[NumScenes] {}; std::atomic<float> trims[NumScenes] {}; juce::String names[NumScenes];
    std::atomic<int> active { 0 }, shown { 0 }, shotId { 0 }; std::atomic<bool> trimsDue { false }; int lastSceneParam = -1; std::atomic<float> bpmNow { 120 }; std::atomic<bool> hostTempo { false };
    struct Ride { bool on = false; int from = 0, to = 0; float pos = 0, trim = 0, base[gk::NumVals] {}; } ride;      // nur Audio-Thread
    std::atomic<int> rideAsk { -1 }, rideTo { -1 }, aim { 1 }, home { -1 }; std::atomic<float> ridePos { 0 }; std::atomic<bool> rideCancel { false }, dialDown { false };   // aim: Morph-Ziel, dem Parameter voraus. home: Szene, aus der zuletzt gefahren wurde. dialDown: Morph-Regler gilt als 0, bis der Nachrichten-Thread ihn zurueckgestellt hat

    bool ownBoost = false, dropBoost = false; float allBoost[gk::NumBoost] {}; struct Pressed { bool on = false; double at = 0; } pressed[NumKeys]; void takeBoost(const gk::Patch&); void boostMidi(const float v, double t, int uid); static bool ownKnob(int g) { return g >= GBoostDb && g <= GBoostFade; }      // allBoost: die allgemeinen Werte, solange ein Preset eigene hat
    std::atomic<int> tuneMode { 0 }, tuneLimit { gk::Tune::Unique }; std::atomic<bool> tuneChords { true }, tuneRest { false }; int lastTune = 1; juce::uint32 limitMoved = 0; void putTune(const gk::Tune&); void checkGuitar();
    gk::MoveTable moves; gk::Mover mover;
    double eventTime = 0; struct Tapped { int uid = 0; bool on = false; double at = 0; } tapped;
    std::vector<midi::Map> mapping; midi::Table tables[2]; std::atomic<int> table { 0 }; int seenTable = 0; struct Edge { int last = 0; double at = -10; bool held = false, longDone = false; int uid = 0; } edge[midi::Table::Max], edgeNew[midi::Table::Max];
    std::atomic<int> learnTarget { 0 }, mKind { -1 }, mNum { 0 }, mChan { 0 }, mVal { 0 }, mCount { 0 }; std::atomic<bool> pcAudio { true }, learnOwn { false }; juce::String publishedFor; int nextUid = 1;
    enum { EvTarget, EvProgram, EvLearn, EvAim }; struct Ev { int type, a; float v; double t; int uid; }; juce::AbstractFifo fifo { 512 }; Ev events[512] {};
    double clock = 0, lastTap = -10; juce::Array<double> taps; juce::File previous; int lastShift = -1; struct Stash { gk::Chain::Slot slot; float v[gk::NumScenes][gk::PerSlot]; }; std::vector<Stash> stash; /* zuletzt ausgeschalteter Weg B */ juce::StringArray favs;
    void swapIn(gk::Patch); void adoptHeard(); juce::ValueTree held; juce::File heard; std::atomic<bool> foundOn { false }; std::atomic<float> foundRef { 0 }; int heldScene = -1;       // held: eigener Stand, solange eine alte Fassung klingt
    struct Side { juce::ValueTree t; std::vector<juce::ValueTree> past, future; } other; std::atomic<int> abSide { -1 }, abShot { 0 }; std::atomic<bool> abEven { true }, refDue { false }; std::atomic<float> refLvl[NumScenes] {}, refTrim[NumScenes] {};
    void setReference(const gk::Patch&); float outTrim(float trim, float sceneLevel) const; struct Ease { int gen = -1, scene = -1; float last = 0, left = 0, step = 0; } ease; float easeTrim(float trim, int n);      // nur Audio-Thread
    struct ToneGoal { int slot = -1; bool second = false; juce::File preset; juce::String name; } toneGoal; void tonesArrived();
    juce::ThreadPool pool { 1 }, meter { 1 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GlutkernProcessor)
};
