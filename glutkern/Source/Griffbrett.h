// Griffbrett: Tonleitern, Akkorde, Lagen und Griffe fuer jede Stimmung. Nur Rechnung und Einstellungen, gezeichnet wird in GriffbrettView.
#pragma once
#include <juce_core/juce_core.h>

class GlutkernProcessor;

namespace griffbrett
{
struct Tone { int semi, step, acc; };                  // Abstand zum Grundton in Halbtoenen, Stufe ab 0, Vorzeichen
struct Kind { const char* name; const char* tones; };  // Stufen wie "1 b3 5"
const std::vector<Kind>& scales(); const std::vector<Kind>& chords();      // name eines Akkords ist das Anhaengsel: "" ist Dur, "m7" Moll mit Septime
juce::String chordLabel(int chord);                    // Anhaengsel und, wo es keines gibt, "Dur"
std::vector<Tone> tonesOf(const char*); juce::String degree(const Tone&);

// Notennamen passend zur Tonart: F-Dur bekommt Bb und nicht A#
struct Spelling { int letter = 0, acc = 0; juce::String name(const Tone&) const; juce::String root() const { return name({ 0, 0, 0 }); } };
Spelling spell(int root, const std::vector<Tone>&);

struct Triad { int root, chord; juce::String name; };  // chord: Nummer in chords()
std::vector<Triad> triads(int root, int scale);        // Dreiklaenge der Tonleiter. Pentatonik und Blues nehmen die ihrer Dur- oder Molltonleiter

struct Shape { std::vector<int> fret; int low = 0, high = 0; };       // Bund je Saite von tief nach hoch, -1: nicht spielen. low, high: gegriffene Buende
std::vector<Shape> shapes(const std::vector<int>& tuning, int frets, int root, int chord);      // spielbare Griffe mit dem Grundton im Bass, vom Sattel zum Korpus
struct Place { int from, to; };
std::vector<Place> places(const std::vector<int>& tuning, int frets, int root, int scale, int above = 0, int limit = 99);      // Lagen: je Leiterton auf der tiefsten Saite eine

// Was gezeigt wird. Liegt in einstellungen.xml, unabhaengig von Preset und DAW-Projekt.
class State
{
public:
    explicit State(GlutkernProcessor& pr) : p(pr) { load(); } void load();       // load: auch nach dem Zurueckholen einer Sicherung
    int root = 9, scale = 0, chord = 1, pick = -1, at = -1; bool chordMode = false, degrees = false, listen = true, left = false; std::vector<int> own; int loads = 0;     // pick: hervorgehobener Dreiklang. at: Lage oder Griff, -1 das ganze Griffbrett. own: selbst gewaehlte Stimmung, leer: die des Gitarren-Profils
    std::vector<int> tuning() const; int frets() const; int shift() const; int extra(int str, int fret) const; bool tuned() const; std::vector<int> sounding() const;       // extra: virtuelles Tuning, einzelne Toene der tiefen Saite nur bis zu dessen Bund. sounding: leere Saiten samt beidem. tuning: wie gestimmt. shift: Transponieren in Halbtoenen, die Namen zeigen den klingenden Ton
    int count() const; void step(int by); void changed();                        // step: naechste Lage oder naechster Griff, hinter dem letzten kommt wieder das ganze Brett
private:
    GlutkernProcessor& p;
};
}
