// Gitarren-Profile: Ausstattung, Einmessung am Instrument und der Ausgleich, mit dem jede Gitarre bei den Presets ankommt wie die Bezugsgitarre.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Dsp.h"
#include <map>

class GlutkernProcessor;

namespace gitarre
{
enum Pickup { None, Single, P90, MiniHum, Humbucker, ActiveHum, NumPickups };
enum Variant { Normal, Split, Parallel, Phase, Boost, Piezo, NumVariants };                 // was sich an einer Schalterstellung umschalten laesst
enum Kind { Silence, Hard, Open, High, Chug, Power, Soft, NumKinds };                       // was gespielt wird
enum Place { Neck, Middle, Bridge };                                                        // Bit in Sound::mask
constexpr int Bands = 23, Filters = 5, MaxStrings = 8, MaxPositions = 6;                     // Terzbaender ab 63 Hz
const char* pickupName(int); const char* variantName(int);
double bandHz(int);
juce::String noteName(int midi);

struct Take { bool ok = false; float level = -100, peak = -100; std::array<float, Bands> sp {}; };   // level: laute Stellen (90. Perzentil), alles in dBFS am Eingang
struct Sound
{
    int mask = 0, variant = Normal; bool want = true; Take t[NumKinds]; std::vector<float> strings; float noise = -100, hum = 0; bool clipped = false; juce::String made;   // made: Ausstattung zur Zeit der Messung. hum: 50 oder 60, wenn Netzbrummen ueberwiegt
    bool measured() const { for (int k = Hard; k < NumKinds; ++k) if (t[k].ok) return true; return false; }
    void clear() { for (auto& x : t) x = {}; strings.clear(); noise = -100; hum = 0; clipped = false; made.clear(); }
};
struct Guitar
{
    juce::String id, name, note, group, label; std::vector<int> tuning { 40, 45, 50, 55, 59, 64 }; int frets = 22, pickup[3] { Humbucker, None, Humbucker }; bool split = false, parallel = false, phase = false, boost = false, piezo = false;
    int volumes = 1, tones = 1; std::vector<int> positions { 4, 5, 1 }; std::vector<Sound> sounds, parked; float eq = 1; bool even = false;      // group: gemeinsame Kennung aller Varianten eines Instruments, leer beim ersten Profil. label: Name der Variante. parked: Messungen zu Stellungen, die es gerade nicht gibt. eq: Anteil des Klangausgleichs. even: Schalterstellungen gleich laut
    static Guitar fresh(const juce::String& name); juce::String family() const { return group.isEmpty() ? id : group; } juce::String variantText() const; bool sameBuild(const Guitar&) const; void takeBuild(const Guitar&);     // Ausstattung gilt fuer alle Varianten, Stimmung, Saiten und Messung je Variante
    void sync();                                                   // Klangliste an die Ausstattung anpassen, Messungen bleiben erhalten
    void defaultPositions();                                       // uebliche Schalterstellungen fuer die Bestueckung
    juce::String build(const Sound&) const; bool stale(const Sound& s) const { return s.measured() && s.made != build(s); }
    bool usable(const Sound& s) const { return s.measured() && ! stale(s); } bool measured() const { for (auto& s : sounds) if (usable(s)) return true; return false; }
    juce::String placeText(int mask) const, soundText(const Sound&) const, controlsText() const;
    float noiseFloor() const;
    std::unique_ptr<juce::XmlElement> toXml() const; static bool fromXml(const juce::XmlElement&, Guitar&);
};
struct Tuning { const char* name; std::vector<int> notes; };
const std::vector<Tuning>& tunings();                              // alle Saitenzahlen
juce::String tuningName(const std::vector<int>&);

// ---- Auswertung
Take analyse(const std::vector<float>&, double sr, const Take* silence);
float humOf(const std::vector<float>&, double sr);
struct Fix { float gain = 0; std::array<float, Filters> eq {}; bool limited = false; int pairs = 0; bool none() const { if (gain != 0) return false; for (float x : eq) if (x != 0) return false; return true; } };
void design(gk::Biquad&, int filter, double sr, float dB);
double response(const Fix&, double hz);                            // Klangausgleich in dB, ohne gain
Fix correct(const Guitar& now, const Guitar& ref, int sound);       // sound < 0: Mittel ueber alle Schalterstellungen

// ---- Ausgleich im Audio-Thread. Ohne Korrektur bleibt das Signal bitgenau.
struct Equaliser
{
    std::atomic<float> want[Filters + 1] {}; float now[Filters + 1] {}, lin = 1; gk::Biquad q[Filters]; double sr = 48000;
    void prepare(double s) { sr = s; for (int i = 0; i <= Filters; ++i) now[i] = want[i]; for (int i = 0; i < Filters; ++i) { q[i].reset(); design(q[i], i, sr, now[i]); } lin = gk::db(now[Filters]); }
    void set(const Fix& f) { for (int i = 0; i < Filters; ++i) want[i] = f.eq[(size_t) i]; want[Filters] = f.gain; }
    void process(float* x, int n);
};

// ---- Gefuehrte Messung: laeuft im Nachrichten-Thread, bekommt die rohe Gitarre
struct Column { std::vector<int> fret; int note = -1; bool mute = false; };         // fret je Saite von tief nach hoch, -1: nicht spielen. note: erwartete Tonhoehe
struct Step { int sound = 0, kind = Silence; bool change = false; std::vector<Column> cols; };
std::vector<Column> columns(const Guitar&, int kind, bool full);
std::vector<Step> plan(const Guitar&, const std::vector<int>& sounds);

class Session
{
public:
    Session(Guitar g, const std::vector<int>& sounds, double sampleRate);
    void feed(const float*, int); void next(); void repeat(); void back();
    const Step& step() const { return steps[(size_t) at]; } bool done() const { return finished; } float progress() const;
    int minutesLeft() const; double rate() const { return sr; }
    Guitar guitar; std::vector<Step> steps; int at = 0, col = 0; bool finished = false; juce::String hint; bool warning = false; float level = -100, silence = 0;      // level: Eingang in dBFS, silence: Fortschritt der Ruhemessung 0..1
    float heard = -1; int saved = 0;                               // heard: zuletzt erkannter Ton (MIDI, mit Nachkomma). saved: zaehlt fertige Schalterstellungen
private:
    void enter(int); void finish(); void tick50(); void tick10(); void notes(); void say(const juce::String& s, bool w) { hint = s; warning = w; }
    double sr; gk::Tuner tuner; std::vector<float> audio; int n10 = 0, n50 = 0, match = 0, miss = 0, off = 0, offNote = -1, tail = -1, retries = 0; double e10 = 0, d10 = 0, e50 = 0; float lastX = 0; float pk = 0, floorDb = -75, low = 1; std::vector<float> env, bite, fr, best; int since = 1000;
};

// ---- Verwaltung: Profile auf der Platte, aktive Gitarre, Aufnahmeweg
class Rack
{
public:
    explicit Rack(GlutkernProcessor& pr) : p(pr) {}
    static juce::File folder(); void load(); bool save(Guitar&); bool remove(const juce::String& id);
    Guitar* find(const juce::String& id); Guitar* active() { return find(activeId); } Guitar* reference(); bool isReference(const juce::String& id) { auto* r = reference(); return r != nullptr && r->id == id; } void setReference(const juce::String& id);
    std::vector<Guitar*> family(const juce::String& id); std::vector<Guitar*> ordered(); juce::String fullName(const Guitar&); juce::String addVariant(const juce::String& from, const std::vector<int>& tuning, const juce::String& label = {}); bool join(const juce::String& id, const juce::String& to); void detach(const juce::String& id); void rename(const juce::String& id, const juce::String& name); void share(const Guitar&);
    void use(const juce::String& id, bool remember = true); void useSound(int mask, int variant); void stepVariant(int d); void step(int); void stepSound(int); int soundIndex(); void apply();
    void prepare(double s) { rate = s; } void capture(const float*, int) noexcept; void poll();
    bool start(const juce::String& id); void stop(); void hold(bool);     // hold: Messung ruht, solange die Seite zu ist
    float gateThreshold(Guitar&);
    std::vector<Guitar> all; juce::String activeId; int mask = 0, variant = -1; Fix fix; std::unique_ptr<Session> session; int changes = 0;    // variant < 0: Mittel ueber alle Schalterstellungen
private:
    bool write(Guitar&); std::map<juce::String, juce::String> last; GlutkernProcessor& p; double rate = 48000; std::atomic<bool> listen { false }; juce::AbstractFifo fifo { 1 << 18 }; std::vector<float> ring; int seen = 0;
};
}
