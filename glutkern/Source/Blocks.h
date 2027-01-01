// Alle Bausteine der freien Signalkette. Ein Block kennt nur sein Signal und seine Reglerwerte.
#pragma once
#include "Voices.h"
#include "FuzzVoices.h"
#include "TonMatch.h"
#include "Sprachen.h"
#include <map>
#include <mutex>

#include "Synth.h"

namespace gk
{
constexpr int NumSlots = 16, NumKnobs = 12, NamBlend = 5;
enum Type { TGate, TComp, TBoost, TDrive, TDist, TFuzz, TTube, TNam, TCab, TEq, TGraphic, TWah, TChorus, TFlanger, TPhaser, TTrem, TRotary, TPitch, TRing, TDelay, TReverb, TVolume, TTalk, THarm, TFreeze, TMatch, TPoly, TSynth, TSustain, TGlitch, TSlice, TKill, TFilt, TSwell, TCrush, TTape, TCloud, NumTypes };
enum Category { CatDynamics, CatDrive, CatAmp, CatCab, CatTone, CatMod, CatPitch, CatSpace, NumCats };

struct Spec
{
    const char* name; float lo, hi, def; const char* unit = ""; float centre = 0; const char* choices = nullptr; const float* at = nullptr;      // at: eigene Stellung (0..1) je Auswahl, damit eine Liste wachsen kann, ohne dass gespeicherte Stellungen etwas anderes bedeuten
    juce::NormalisableRange<float> range() const { juce::NormalisableRange<float> r(lo, hi); if (centre > lo && centre < hi) r.setSkewForCentre(centre); return r; }
    juce::StringArray list() const { return juce::StringArray::fromTokens(juce::String(juce::CharPointer_UTF8(choices ? choices : "")), "|", ""); }
    juce::StringArray shownList() const { auto l = list(); for (auto& x : l) x = T(x); return l; }
    int count() const { int n = 1; for (auto* c = choices; c && *c; ++c) n += *c == '|'; return n; }
    int nearest(float n) const { int b = 0; for (int i = 1; i < count(); ++i) if (std::abs(at[i] - n) < std::abs(at[b] - n)) b = i; return b; }
    float value(float n) const { return at ? float(nearest(n)) : choices ? float(juce::roundToInt(n * float(count() - 1))) : range().convertFrom0to1(juce::jlimit(0.0f, 1.0f, n)); }
    float norm(float v) const { return at ? at[juce::jlimit(0, count() - 1, juce::roundToInt(v))] : choices ? (count() > 1 ? juce::jlimit(0.0f, 1.0f, v / float(count() - 1)) : 0.0f) : range().convertTo0to1(juce::jlimit(lo, hi, v)); }
    juce::String text(float n) const
    {
        const float v = value(n); if (choices) return shownList()[(int) v];
        const float a = std::abs(v); const auto u = T(unit); const int dec = a >= 100 || hi - lo > 150 ? 0 : 1;
        return (a < 0.05f ? juce::String("0") : juce::String(v, dec)) + (u.isEmpty() ? "" : " " + u);
    }
};
// Regler, die es frueher nicht gab, zaehlen in Kennungen nur mit, wenn sie etwas veraendern: so bleiben gemessene Pegel und Vergleiche alter Presets gueltig
struct Info { const char* id; const char* name; Category cat; const char* what; std::vector<Spec> k; };

#define GK_GRID "1/4|1/8|1/8T|1/16|1/16T|1/32"
#define GK_STEPS "Oktave tiefer|Septime tiefer|Sexte tiefer|Quinte tiefer|Quarte tiefer|Terz tiefer|Einklang|Terz höher|Quarte höher|Quinte höher|Sexte höher|Septime höher|Oktave höher"
// Flaeche, Orgel und Streicher bleiben auf 0, 0,5 und 1, wo sie in allen Presets, DAW-Projekten und MIDI-Zuordnungen stehen. Neue Klaenge kommen dazwischen, neue Eintraege nur hinten anhaengen.
inline constexpr float synthAt[] { 0, 0.5f, 1, 0.05f, 0.10f, 0.15f, 0.20f, 0.25f, 0.30f, 0.35f, 0.40f, 0.45f };
inline const Info& info(int t)
{
    static const std::vector<Info> all {
        { "gate", "Gate", CatDynamics, "Schneidet Rauschen in Spielpausen ab", { { "Schwelle", -90, -20, -62, "dB" }, { "Ausklang", 10, 600, 90, "ms", 120 }, { "Misst", 0, 1, 0, "", 0, "Gitarre|Hier" } } },
        { "comp", "Kompressor", CatDynamics, "Mehr Sustain, gleichmäßiger Anschlag", { { "Kompression", 0, 10, 4 }, { "Attack", 1, 80, 12, "ms", 15 }, { "Release", 40, 800, 180, "ms", 200 }, { "Anteil", 0, 100, 100, "%" }, { "Pegel", -30, 36, 0, "dB" }, { "Art", 0, 1, 0, "", 0, "Einfach|Genau" }, { "Schwelle", -70, 0, -24, "dB" }, { "Verhältnis", 1, 20, 4, ": 1", 4 } } },
        { "boost", "Boost", CatDrive, "Sauberer Schub vor oder nach dem Amp", { { "Boost", -30, 30, 6, "dB" }, { "Bass", -12, 12, 0, "dB" }, { "Höhen", -12, 12, 0, "dB" }, { "Art", 0, 1, 0, "", 0, "Neutral|Treble Booster" } } },
        { "drive", "Overdrive", CatDrive, "Weiche Zerre, strafft den Bass", { { "Drive", 0, 10, 3 }, { "Ton", 0, 10, 6 }, { "Pegel", -18, 18, 0, "dB" }, { "Charakter", 0, 6, 3, "", 0, "Straff|Warm|Offen|TS9|Klon|OCD|Tube Driver" } } },
        { "dist", "Distortion", CatDrive, "Harte Zerre mit eigenem EQ", { { "Gain", 0, 10, 5 }, { "Bass", -12, 12, 0, "dB" }, { "Mitten", -12, 12, 0, "dB" }, { "Höhen", -12, 12, 0, "dB" }, { "Pegel", -18, 18, 0, "dB" }, { "Charakter", 0, 2, 1, "", 0, "Klassisch|DS-1|Metal" } } },
        { "fuzz", "Fuzz", CatDrive, "Breites, singendes Fuzz", { { "Fuzz", 0, 10, 6 }, { "Ton", 0, 10, 5 }, { "Pegel", -18, 18, 0, "dB" }, { "Oktave", 0, 1, 0, "", 0, "Aus|An" }, { "Charakter", 0, 3, 1, "", 0, "Klassisch|Big Muff|Rund|Factory" }, { "Modell", 0, 5, 0, "", 0, "Aus|Typ 1|Typ 2|Typ 3|Typ 4|Typ 5" }, { "Direkt", 0, 100, 0, "%" }, { "Bass", 0, 10, 5 } } },
        { "tube", "Röhrenamp", CatAmp, "Eigener Amp, läuft ganz ohne Modell-Datei", { { "Gain", 0, 10, 5 }, { "Bass", 0, 10, 5 }, { "Mitten", 0, 10, 5 }, { "Höhen", 0, 10, 5 }, { "Präsenz", 0, 10, 5 }, { "Master", 0, 10, 5 }, { "Charakter", 0, 44, 12, "", 0, "Klar|Glanz|Britisch|Boutique|Modern|Bass|Akustik|" GK_AMP_NAMES }, { "Pegel", -20, 20, 0, "dB" } } },
        { "nam", "NAM-Amp", CatAmp, "Aufnahme eines echten Amps (.nam)", { { "Gain", -20, 20, 0, "dB" }, { "Bass", -12, 12, 0, "dB" }, { "Mitten", -12, 12, 0, "dB" }, { "Höhen", -12, 12, 0, "dB" }, { "Pegel", -20, 20, 0, "dB" }, { "Überblendung", 0, 100, 0, "%" } } },
        { "cab", "Box", CatCab, "Eingebaute Box oder eigener Impuls (.wav)", { { "Bauart", 0, 31, 23, "", 0, "1x12 offen|2x12 hell|4x12 warm|4x12 modern|8x10 Bass|Akustik|" GK_BOX_NAMES }, { "Mikrofon", 0, 10, 5 }, { "Low Cut", 20, 400, 70, "Hz", 90 }, { "High Cut", 2000, 20000, 12000, "Hz", 8000 }, { "Pegel", -20, 20, 0, "dB" } } },
        { "eq", "EQ", CatTone, "Vier Bänder mit Low und High Cut", { { "Low Cut", 20, 400, 60, "Hz", 90 }, { "Bass", -12, 12, 0, "dB" }, { "Mitten", -12, 12, 0, "dB" }, { "Mitten Hz", 200, 4000, 750, "Hz", 800 }, { "Höhen", -12, 12, 0, "dB" }, { "High Cut", 2000, 20000, 14000, "Hz", 8000 }, { "Pegel", -18, 18, 0, "dB" } } },
        { "geq", "Grafik-EQ", CatTone, "Sieben feste Bänder", { { "100", -12, 12, 0, "dB" }, { "200", -12, 12, 0, "dB" }, { "400", -12, 12, 0, "dB" }, { "800", -12, 12, 0, "dB" }, { "1,6k", -12, 12, 0, "dB" }, { "3,2k", -12, 12, 0, "dB" }, { "6,4k", -12, 12, 0, "dB" }, { "Pegel", -18, 18, 0, "dB" } } },
        { "wah", "Wah", CatTone, "Auto-Wah, Pedal oder von selbst wandernd", { { "Stellung", 0, 100, 50, "%" }, { "Resonanz", 1, 10, 5.5f }, { "Modus", 0, 3, 1, "", 0, "Pedal|Auto|LFO|Auto abwärts" }, { "Empfindl.", 0, 10, 6 }, { "Rate", 0.1f, 10, 2.5f, "Hz", 2 }, { "Anteil", 0, 100, 100, "%" }, { "Klang", 0, 12, 3, "", 0, "Rund|Cry|Tief|Klassisch|Mittig|Hell|Weit|Voll|Band|Glocke|Funk|Funk Band|Sanft" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "chorus", "Chorus", CatMod, "Schwebung und Breite", { { "Rate", 0.05f, 8, 0.8f, "Hz", 1 }, { "Tiefe", 0, 100, 40, "%" }, { "Anteil", 0, 100, 45, "%" }, { "Breite", 0, 100, 100, "%" }, { "Modus", 0, 3, 0, "", 0, "Chorus|Vibrato|Analog|Dimension" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "flanger", "Flanger", CatMod, "Düsenklang mit Rückkopplung", { { "Rate", 0.03f, 6, 0.3f, "Hz", 0.6f }, { "Tiefe", 0, 100, 60, "%" }, { "Rückk.", -90, 90, 45, "%" }, { "Anteil", 0, 100, 50, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "phaser", "Phaser", CatMod, "Wandernde Kerben, auch Vibe", { { "Rate", 0.05f, 8, 0.6f, "Hz", 1 }, { "Tiefe", 0, 100, 70, "%" }, { "Rückk.", 0, 90, 25, "%" }, { "Anteil", 0, 100, 50, "%" }, { "Stufen", 0, 3, 0, "", 0, "4|6|8|Vibe" }, { "Pegel", -30, 30, 0, "dB" }, { "Klang", 0, 7, 0, "", 0, "Eigener|Zehnfach|Zehnfach hoch|Vierfach|Resonant 6|Resonant 12|Resonant 6 schnell|Resonant 12 schnell" }, { "Lage", 0, 100, 50, "%" } } },
        { "trem", "Tremolo", CatMod, "Pulsierende Lautstärke", { { "Rate", 0.3f, 15, 4.5f, "Hz", 4 }, { "Tiefe", 0, 100, 55, "%" }, { "Form", 0, 1, 0, "", 0, "Weich|Hart" }, { "Bewegung", 0, 1, 0, "", 0, "Mitte|Links-rechts" }, { "Takt", 0, 4, 0, "", 0, "Frei|1/4|1/8|1/8T|1/16" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "rotary", "Rotor", CatMod, "Drehlautsprecher mit Hochlauf", { { "Drehzahl", 0, 1, 0, "", 0, "Langsam|Schnell" }, { "Tiefe", 0, 100, 60, "%" }, { "Anteil", 0, 100, 100, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "pitch", "Pitch", CatPitch, "Oktaver, Whammy und Harmonien", { { "Stimme 1", -24, 24, -12, "HT" }, { "Pegel 1", 0, 100, 60, "%" }, { "Stimme 2", -24, 24, 12, "HT" }, { "Pegel 2", 0, 100, 0, "%" }, { "Original", 0, 100, 100, "%" }, { "Pedal", 0, 100, 100, "%" }, { "Pegel", -30, 30, 0, "dB" }, { "Dämpfung", 0, 100, 0, "%" } } },
        { "ring", "Ringmodulator", CatPitch, "Glockig und metallisch", { { "Frequenz", 20, 3000, 320, "Hz", 400 }, { "Anteil", 0, 100, 40, "%" }, { "Schwebung", 0, 100, 0, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "delay", "Delay", CatSpace, "Echos, auch im Songtempo", { { "Zeit", 20, 2000, 380, "ms", 400 }, { "Takt", 0, 13, 0, "", 0, "Frei|1/2|1/4|1/8 punkt.|1/4T|1/8|1/16|1/1|1/4 punkt.|1/2T|1/8T|1/16 punkt.|1/16T|1/32" }, { "Echos", 0, 95, 35, "%" }, { "Ton", 0, 10, 5 }, { "Anteil", 0, 100, 25, "%" }, { "Art", 0, 4, 0, "", 0, "Pingpong|Mitte|Bandecho|Rückwärts|Eimerkette" }, { "Leiern", 0, 100, 0, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "reverb", "Hall", CatSpace, "Vom kleinen Raum bis Schimmer", { { "Länge", 0.3f, 10, 1.8f, "s", 2 }, { "Dämpfung", 0, 100, 30, "%" }, { "Vorlauf", 0, 200, 10, "ms", 40 }, { "Anteil", 0, 100, 20, "%" }, { "Art", 0, 4, 1, "", 0, "Raum|Halle|Platte|Feder|Schimmer" }, { "Low Cut", 40, 800, 160, "Hz", 200 }, { "Pegel", -30, 30, 0, "dB" } } },
        { "volume", "Volume", CatDynamics, "Lautstärkepedal mit Panorama", { { "Pedal", 0, 100, 100, "%" }, { "Panorama", -100, 100, 0, "%" } } },
        { "talk", "Talkbox", CatTone, "Lässt die Gitarre sprechen: nach Anschlag, im Takt, mit Stimme oder Mund vor der Kamera", { { "Mund", 0, 100, 100, "%" }, { "Steuerung", 0, 5, 1, "", 0, "Pedal|Anschlag|Dynamik|Tempo|Mikrofon|Kamera" }, { "Wortlänge", 0, 11, 1, "", 0, "Kurz|Mittel|Lang|1/16|1/8T|1/8|1/8 punkt.|1/4T|1/4|1/4 punkt.|1/2|1/1" }, { "Größe", 0, 10, 5 }, { "Treiber", 0, 10, 5 }, { "Anteil", 0, 100, 100, "%" }, { "Wort", 0, 24, 0, "", 0, "Wah|Wow|Yeah|Ya|Wi|Ai|Au|Oi|Yow|Wow-Wow|Mama|A-E-I-O-U|Plappern|Hey|Oh|Uh|No|Nana|Lala|Wap|Yeow|Folge: Uh-Wah|Folge: Wah-Wow-Yeah|Folge: Arena|Folge: Hey-Oh-Yeah-No" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "harm", "Harmonizer", CatPitch, "Zweite und dritte Stimme passend zur Tonart, für einzelne Töne", { { "Grundton", 0, 11, 4, "", 0, "C|C#|D|D#|E|F|F#|G|G#|A|A#|H" }, { "Tonleiter", 0, 7, 0, "", 0, "Moll|Dur|Harmonisch Moll|Dorisch|Phrygisch|Lydisch|Mixolydisch|Phrygisch Dur" }, { "Stimme 1", 0, 12, 7, "", 0, GK_STEPS }, { "Pegel 1", 0, 100, 100, "%" }, { "Stimme 2", 0, 12, 5, "", 0, GK_STEPS }, { "Pegel 2", 0, 100, 0, "%" }, { "Original", 0, 100, 100, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "freeze", "Freeze", CatSpace, "Hält den Akkord fest, während du darüber spielst", { { "Lautstärke", 0, 200, 80, "%" }, { "Einblenden", 0.01f, 4, 0.2f, "s", 0.5f }, { "Ausklang", 0.05f, 12, 1.5f, "s", 1.5f }, { "Ton", 0, 10, 5 }, { "Bewegung", 0, 100, 30, "%" }, { "Auslöser", 0, 1, 0, "", 0, "Beim Einschalten|Jeder Anschlag" }, { "Gitarre", 0, 100, 100, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "match", "Tone-Match", CatTone, "Gleicht deinen Klang an eine Aufnahme an", { { "Stärke", 0, 100, 100, "%" }, { "Ab", 40, 500, 80, "Hz", 120 }, { "Bis", 2000, 16000, 10000, "Hz", 6000 }, { "Grenze", 1, 20, 15, "dB" }, { "Feinheit", 0, 10, 7 }, { "Pegel", -30, 30, 0, "dB" } } },
        { "poly", "Poly-Oktaver", CatPitch, "Orgelartige Oktaven, auch für ganze Akkorde", { { "2 Oktaven tiefer", -40, 30, -40, "dB" }, { "Oktave tiefer", -40, 30, -6, "dB" }, { "Oktave höher", -40, 30, -12, "dB" }, { "2 Oktaven höher", -40, 30, -40, "dB" }, { "Original", -40, 30, 0, "dB" }, { "Attack", 0, 10, 0 }, { "Verstimmung", 0, 10, 0 }, { "Filter", 300, 12000, 3000, "Hz", 2000 } } },
        { "synth", "Synth-Gitarre", CatPitch, "Synthesizer, Bläser, Klavier und mehr folgen deinem Spiel", { { "Klang", 0, 11, 0, "", 0, "Fläche|Orgel|Streicher|Solo-Synth|Solo-Rechteck|Bläsersatz|Trompete|Saxofon|Flöte|Klavier|E-Piano|Glocken", synthAt }, { "Synth", 0, 200, 80, "%" }, { "Gitarre", 0, 100, 100, "%" }, { "Anschwellen", 0.005f, 4, 0.15f, "s", 0.5f }, { "Ausklang", 0.05f, 12, 0.8f, "s", 1.5f }, { "Helligkeit", 0, 10, 5 }, { "Pegel", -30, 30, 0, "dB" }, { "Gleiten", 0, 500, 40, "ms", 80 }, { "Anschlag", -10, 10, 0 }, { "Resonanz", 0, 10, 0 }, { "Vibrato", 0, 10, 0 }, { "Oktave", 0, 4, 2, "", 0, "2 tiefer|1 tiefer|Normal|1 höher|2 höher" } } },
        { "sustain", "Endlos-Sustain", CatDynamics, "Gehaltene Töne klingen weiter und kippen auf Wunsch ins Feedback, am besten vor dem Amp", { { "Sustain", 0, 100, 100, "%" }, { "Einsatz", 0.05f, 2, 0.3f, "s", 0.5f }, { "Feedback", 0, 100, 50, "%" }, { "Kippt nach", 0.3f, 12, 3, "s", 3 }, { "Kippt in", 0, 4, 0, "", 0, "Von selbst|Grundton|Oktave|Quinte|2 Oktaven" }, { "Ausklang", 0.03f, 4, 0.15f, "s", 0.5f }, { "Pegel", -30, 30, 0, "dB" } } },
        { "glitch", "Glitch", CatMod, "Zerhackt, wiederholt und dreht dein Spiel im Takt um", { { "Art", 0, 5, 0, "", 0, "Gemischt|Stottern|Rückwärts|Zerhackt|Halbes Tempo|Bandstopp" }, { "Raster", 0, 5, 1, "", 0, GK_GRID }, { "Dauer", 0, 4, 1, "", 0, "1/8|1/4|1/2|1/1|Durchgehend" }, { "Häufigkeit", 0, 100, 75, "%" }, { "Tonhöhe", -12, 12, 0, "HT" }, { "Anteil", 0, 100, 100, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "slicer", "Slicer", CatMod, "Zerschneidet gehaltene Akkorde in einen Rhythmus", { { "Muster", 0, 9, 3, "", 0, "Gerade|Offbeat|Galopp|Tresillo|Clave|Synkopen|Dreierkette|Funk|Blöcke|Gewürfelt" }, { "Takt", 0, 5, 3, "", 0, GK_GRID }, { "Länge", 5, 100, 70, "%" }, { "Tiefe", 0, 100, 100, "%" }, { "Kante", 0.5f, 60, 4, "ms", 8 }, { "Links-rechts", 0, 100, 0, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "kill", "Killswitch", CatDynamics, "Macht die Gitarre stumm oder lässt sie im Takt stottern", { { "Takt", 0, 6, 0, "", 0, "Ganz stumm|" GK_GRID }, { "Länge", 10, 90, 50, "%" }, { "Kante", 0.5f, 30, 1.5f, "ms", 5 } } },
        { "filt", "Filterfolge", CatMod, "Filter, der im Takt von Stufe zu Stufe springt", { { "Folge", 0, 5, 3, "", 0, "Aufwärts|Abwärts|Auf und ab|Sprünge|Acid|Gewürfelt" }, { "Takt", 0, 5, 1, "", 0, GK_GRID }, { "Ab", 80, 2000, 300, "Hz", 400 }, { "Weite", 0, 6, 3.5f, "Okt" }, { "Resonanz", 0, 10, 6 }, { "Gleiten", 0, 100, 15, "%" }, { "Anteil", 0, 100, 100, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "swell", "Auto-Swell", CatDynamics, "Blendet jeden Anschlag weich ein, fast wie eine Geige", { { "Anschwellen", 0.03f, 3, 0.35f, "s", 0.5f }, { "Empfindl.", 0, 10, 5 }, { "Pegel", -30, 30, 0, "dB" } } },
        { "crush", "Bitcrusher", CatDrive, "Kaputt und digital wie eine alte Spielkonsole", { { "Bits", 1.5f, 16, 5, "", 6 }, { "Abtastrate", 400, 24000, 7000, "Hz", 5000 }, { "Eingang", 0, 36, 14, "dB" }, { "Ton", 0, 10, 8 }, { "Anteil", 0, 100, 100, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "tape", "Tonband", CatMod, "Leiert, rauscht und dumpft wie eine alte Kassette", { { "Leiern", 0, 100, 45, "%" }, { "Flattern", 0, 100, 35, "%" }, { "Sättigung", 0, 10, 4 }, { "Rauschen", 0, 100, 20, "%" }, { "Alter", 0, 10, 5 }, { "Anteil", 0, 100, 100, "%" }, { "Pegel", -30, 30, 0, "dB" } } },
        { "cloud", "Wolke", CatSpace, "Zerlegt dein Spiel in Klangkörner, die als Fläche schweben", { { "Körner", 30, 600, 180, "ms", 180 }, { "Dichte", 0, 10, 6 }, { "Streuung", 0.03f, 4, 0.8f, "s", 0.8f }, { "Tonhöhe", 0, 4, 0, "", 0, "Wie gespielt|Oktave höher|Oktave tiefer|Oktaven gemischt|Mit Quinten" }, { "Rückwärts", 0, 100, 20, "%" }, { "Echos", 0, 90, 40, "%" }, { "Anteil", 0, 100, 60, "%" }, { "Pegel", -30, 30, 0, "dB" } } } };
    static_assert(std::size(synthAt) == SynthGuitar::NumSounds && NumKnobs == SyOctave + 1);
    return all[(size_t) juce::jlimit(0, NumTypes - 1, t)];
}
// Effekte, deren letzter Regler ein reiner Ausgangspegel ist, den Block::run anwendet
inline int trimKnob(int t) { switch (t) { case TWah: return 7; case TChorus: return 5; case TFlanger: return 4; case TPhaser: return 5; case TTrem: return 5; case TRotary: return 3; case TPitch: return 6; case TRing: return 3; case TDelay: return 7; case TReverb: return 6; case TTalk: case THarm: return 7; case TFreeze: return 7; case TMatch: return 5; case TSynth: case TSustain: return 6; case TGlitch: case TSlice: case TTape: return 6; case TFilt: case TCloud: return 7; case TSwell: return 2; case TCrush: return 5; default: return -1; } }
inline int firstNew(int t) { return t == TSynth ? 7 : 8; }
inline bool lateKnob(int t, int k, float n) { const auto& q = info(t).k; return k >= firstNew(t) && k < (int) q.size() && std::abs(n - (t == TSynth && k == 7 ? 0.0f : q[(size_t) k].norm(q[(size_t) k].def))) > 0.0005f; }
inline bool startsOff(int t) { return t == TFreeze || t == TKill; }      // wirken erst auf Tritt
inline bool playsQuiet(int t) { return t == TGate || t == TVolume || t == TKill || t == TSwell || t == TSlice || t == TGlitch; }      // nehmen absichtlich Lautstaerke weg: der Auto-Pegel soll das nicht ausgleichen
inline int typeFromId(const juce::String& s) { for (int i = 0; i < NumTypes; ++i) if (s == info(i).id) return i; return -1; }

struct Ctx { const float* di = nullptr; double bpm = 120; bool sleep = true; const float* mic = nullptr; bool after = false; const struct MouthCam* cam = nullptr; double beat = 0, beatStep = 0; };   // mic: der andere Eingang, wenn er frei ist. after: alter Sound nach einem Presetwechsel, es kommt nur noch der Nachklang. beat: Stelle im Takt am Blockanfang in Vierteln, beatStep: Viertel je Sample, 0 = es laeuft kein Takt mit

struct Block
{
    const int type; juce::File file, file2; juce::String error; double sr = 48000; int max = 512, latency = 0; const int serial;
    std::atomic<float> meter { 0 }; bool eco = false;
    // Laufzustand, gehoert dem Audio-Thread
    juce::SmoothedValue<float> mix; std::vector<float> dl, dr; float trimNow = 1; int quietIn = 0, quietOut = 0; bool running = false, first = true, awake = false;
    explicit Block(int t) : type(t), serial(next()) {}
    virtual ~Block() = default;
    static int next() { static std::atomic<int> n { 1 }; return n++; }
    void setup(double s, int m) { sr = s; max = m; mix.reset(sr, 0.012); dl.assign((size_t) m, 0); dr.assign((size_t) m, 0); first = true; prepare(); reset(); }
    virtual void prepare() = 0; virtual void reset() = 0;
    virtual bool mono() const { return false; }     // verlangt Mono am Eingang
    virtual bool makesStereo() const { return false; }
    virtual bool alwaysAwake(const float*) const { return false; }
    bool heavy() const { const int c = info(type).cat; return c == CatAmp || c == CatDrive || c == CatPitch; }      // kostet viel
    virtual void idle(const float*, const float*, int, const Ctx&) {}      // ausgeschaltet oder schlafend: hoert nur zu
    virtual bool tail() const { return false; }     // klingt nach dem Ausschalten aus
    // p: echte Reglerwerte. st: rechter Kanal gueltig. in: Eingangsanteil bei Tail-Effekten.
    virtual void process(float* l, float* r, int n, bool st, const float* p, const Ctx&, juce::SmoothedValue<float>& in) = 0;

    static float peakOf(const float* d, int n) { const auto m = juce::FloatVectorOperations::findMinAndMax(d, n); return std::max(-m.getStart(), m.getEnd()); }
    void run(float* l, float* r, int n, bool& st, bool on, const float* norm, const Ctx& c)
    {
        if (first) { mix.setCurrentAndTargetValue(on ? 1.0f : 0.0f); running = on; first = false; }
        mix.setTargetValue(on ? 1.0f : 0.0f);
        const float pin = std::max(peakOf(l, n), st ? peakOf(r, n) : 0.0f); awake = false; quietIn = pin < 1.0e-6f ? std::min(quietIn + n, 1 << 28) : 0;
        if (! on && ! mix.isSmoothing() && ! (tail() && running)) { running = false; meter = 0; idle(l, st ? r : nullptr, n, c); return; }
        if (on && ! running) { reset(); running = true; quietOut = 0; trimNow = -1; }
        float p[NumKnobs]; const auto& k = info(type).k; for (size_t i = 0; i < k.size(); ++i) p[i] = k[i].value(norm[i]);
        const int tk = trimKnob(type); const auto trim = [&](float want, float from) { if (tk < 0) return; if (trimNow < 0) trimNow = from; if (want == 1 && trimNow == 1) return; const float g0 = trimNow, k = std::min(1.0f, float(n) / float(sr * 0.012)); trimNow += (want - trimNow) * k; if (std::abs(trimNow - want) < 1e-4f) trimNow = want; for (int i = 0; i < n; ++i) { const float g = g0 + (trimNow - g0) * float(i + 1) / float(n); l[i] *= g; if (st) r[i] *= g; } };
        if (tail())
        {
            if (c.sleep && ! c.after && quietIn > sr * 0.5 && quietOut > sr * 1.6) { mix.skip(n); if (! on) running = false; meter = 0; idle(l, st ? r : nullptr, n, c); return; }
            if (! st) { std::copy(l, l + n, r); st = true; }
            std::copy(l, l + n, dl.begin()); std::copy(r, r + n, dr.begin());
            process(l, r, n, true, p, c, mix); float w = 0; for (int i = 0; i < n; ++i) w = std::max(w, std::max(std::abs(l[i] - dl[(size_t) i]), std::abs(r[i] - dr[(size_t) i])));
            quietOut = w < 1.0e-5f ? std::min(quietOut + n, 1 << 28) : 0; trim(on ? juce::Decibels::decibelsToGain(p[tk]) : 1.0f, 1.0f); meter = std::max(w, pin); return;
        }
        if (c.sleep && quietIn > sr * 0.5 && ! alwaysAwake(p)) { std::fill(l, l + n, 0.0f); if (st) std::fill(r, r + n, 0.0f); mix.skip(n); meter = 0; return; }   // schlaeft bei Stille
        awake = true; const bool blend = mix.isSmoothing(); if (blend) { std::copy(l, l + n, dl.begin()); std::copy(st ? r : l, (st ? r : l) + n, dr.begin()); }
        const bool was = st;
        if (mono() && st) { for (int i = 0; i < n; ++i) l[i] = 0.5f * (l[i] + r[i]); st = false; }
        if (makesStereo() && ! st) { std::copy(l, l + n, r); st = true; }
        process(l, r, n, st, p, c, mix); if (tk >= 0) { const float g = juce::Decibels::decibelsToGain(p[tk]); trim(g, g); }
        if (blend) { if (! st && was) { std::copy(l, l + n, r); st = true; } for (int i = 0; i < n; ++i) { const float w = mix.getNextValue(); l[i] = dl[(size_t) i] + w * (l[i] - dl[(size_t) i]); if (st) r[i] = dr[(size_t) i] + w * (r[i] - dr[(size_t) i]); } }
        meter = peakOf(l, n);
    }
};

// ---- kleine Helfer
struct Line
{
    std::vector<float> b; int w = 0, mask = 0;
    void size(int n) { const int s = juce::nextPowerOfTwo(n + 4); b.assign((size_t) s, 0); mask = s - 1; w = 0; }
    void clear() { std::fill(b.begin(), b.end(), 0.0f); }
    void push(float x) { b[(size_t) w] = x; w = (w + 1) & mask; }
    float at(float d) const { const int i = int(d); const float f = d - float(i); return b[size_t((w - 1 - i) & mask)] * (1 - f) + b[size_t((w - 2 - i) & mask)] * f; }
};
struct Osc { float ph = 0; float step(float hz, double sr) { ph += float(hz / sr); if (ph >= 1) ph -= 1; return ph; } static float sine(float p) { return std::sin(6.2831853f * p); } };
struct Glide { float v = 0; bool set = false; float to(float t, float k) { if (! set) { v = t; set = true; } v += (t - v) * k; return v; } };
struct Shaper   // weiche Kennlinie mit Stammfunktions-Glaettung gegen Aliasing
{
    double x1 = 0, F1 = 0; static double prim(double x) { const double a = std::abs(x); return a + std::log1p(std::exp(-2 * a)) - 0.6931471805599453; }
    void reset() { x1 = F1 = 0; }
    float tick(float in) { const double x = in, F = prim(x), d = x - x1, y = std::abs(d) > 1e-4 ? (F - F1) / d : std::tanh(0.5 * (x + x1)); x1 = x; F1 = F; return float(y); }
};
struct Over { static constexpr int X = 8; juce::dsp::Oversampling<float> os { 1, 3, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
    template <typename F> void run(float* d, int n, F&& f) { float* c[] { d }; juce::dsp::AudioBlock<float> b(c, 1, (size_t) n); auto u = os.processSamplesUp(b); f(u.getChannelPointer(0), (int) u.getNumSamples()); os.processSamplesDown(b); } };
struct Shifter  // Tonhoehe: ein Lesekopf, der phasenrichtig an die aehnlichste Stelle zurueckspringt (kein Flattern wie bei festem Raster)
{
    Line line; float d = 200, d2 = 0, fs = 48000; int left = 0, len = 1; void prepare(double sr) { fs = float(sr); line.size(int(sr * 0.08)); d = fs * 0.006f; left = 0; } void reset() { line.clear(); d = fs * 0.006f; left = 0; }
    float match(float from, float to) const
    {
        const int W = int(fs * 0.007f); float best = -1e9f, at = from; const int base = int(d);
        const auto rd = [&](int q) { return line.b[size_t((line.w - 1 - q) & line.mask)]; };
        for (int c = int(from); c < int(to); c += 2) { float x = 0, e = 1e-9f; for (int k = 0; k < W; k += 3) { const float a = rd(base + k), b = rd(c + k); x += a * b; e += b * b; } const float s = x * std::abs(x) / e; if (s > best) { best = s; at = float(c); } } return at + (d - float(base));
    }
    float tick(float x, float semis)
    {
        line.push(x); if (std::abs(semis) < 0.01f && left == 0) return line.at(d); const float r = std::exp2(semis / 12), v = 1 - r; d += v; const float lo = 4;
        if (left > 0) { d2 += v; const float q = float(left) / float(len), w = q * q * (3 - 2 * q); const float y = line.at(std::max(lo, d)) * w + line.at(std::max(lo, d2)) * (1 - w); if (--left == 0) d = d2; return y; }
        const int f = int(fs * 0.005f / std::max(1.0f, r - 1)); const float need = lo + float(f) * std::max(0.0f, r - 1) + 2;
        if (v < 0 && d < need) { d2 = match(d + fs * 0.013f, d + fs * 0.027f); left = len = f; }
        else if (v > 0 && d > fs * 0.034f) { d2 = match(lo + 2, lo + fs * 0.015f); left = len = f; }
        return line.at(std::max(lo, d));
    }
};
} // namespace gk
#include "Talkbox.h"
#include "Polyoktav.h"
#include "Factory.h"
#include "Harmonizer.h"
#include "Freeze.h"
#include "Sustain.h"
#include "Pedale.h"
namespace gk
{
#define GK_PROCESS void process(float* l, float* r, int n, bool st, const float* p, const Ctx& c, juce::SmoothedValue<float>& in) override
#define GK_UNUSED juce::ignoreUnused(l, r, n, st, p, c, in)

struct GateBlock : Block
{
    // Nach einem Presetwechsel bleibt das Gate stehen, wie es war: sonst schnitte es Hall und Delay davor ab.
    // Misst das Gate die Gitarre direkt, muss es auch bei stummem Eingang weiter zuhoeren, sonst oeffnet es nie wieder.
    bool alwaysAwake(const float* p) const override { return p[2] < 0.5f; }
    using Block::Block; Gate g; std::vector<float> env; void prepare() override { env.assign((size_t) max, 0); } void reset() override { g.prepare(sr); }
    GK_PROCESS { GK_UNUSED; if (c.after) std::fill(env.begin(), env.begin() + n, g.gain); else g.compute(p[2] < 0.5f && c.di ? c.di : l, env.data(), n, p[0], p[1]); juce::FloatVectorOperations::multiply(l, env.data(), n); if (st) juce::FloatVectorOperations::multiply(r, env.data(), n); }
};
struct CompBlock : Block
{
    using Block::Block; float env = 0, ms = 0; Glide out; void prepare() override {} void reset() override { env = ms = 0; }
    GK_PROCESS
    {
        GK_UNUSED;
        if (p[5] > 0.5f)   // Schwelle und Verhaeltnis direkt, Messung ueber den Effektivwert wie bei optischen und VCA-Kompressoren
        {
            const float s = 1 - 1 / p[7], up = 1 - std::exp(-1 / float(sr * p[1] * 0.001)), dn = 1 - std::exp(-1 / float(sr * p[2] * 0.001)), k = 1 - std::exp(-1 / float(sr * 0.006)), mk = db(p[4]), w = p[3] * 0.01f, knee = 6;
            for (int i = 0; i < n; ++i) { const float x = st ? std::max(l[i] * l[i], r[i] * r[i]) : l[i] * l[i]; ms += (x - ms) * k; const float d = 10 * std::log10(ms + 1e-12f) - p[6], o = d <= -knee / 2 ? 0 : d >= knee / 2 ? d : (d + knee / 2) * (d + knee / 2) / (2 * knee), want = o * s; env += (want - env) * (want > env ? up : dn); const float g = (1 - w + w * db(-env)) * out.to(mk, 0.002f); l[i] *= g; if (st) r[i] *= g; }
            return;
        }
        const float thr = -12 - 3.2f * p[0], ratio = 1 + p[0] * 0.9f, at = 1 - std::exp(-1 / float(sr * p[1] * 0.001)), re = 1 - std::exp(-1 / float(sr * p[2] * 0.001)), make = db(p[4] + p[0] * 1.6f), w = p[3] * 0.01f;
        for (int i = 0; i < n; ++i) { const float x = std::max(std::abs(l[i]), st ? std::abs(r[i]) : 0.0f), d = juce::Decibels::gainToDecibels(x + 1e-6f), over = std::max(0.0f, d - thr) * (1 - 1 / ratio); env += (over - env) * (over > env ? at : re); const float g = 1 - w + w * db(-env) ; const float m = out.to(make, 0.002f); l[i] *= g * m; if (st) r[i] *= g * m; }
    }
};
struct BoostBlock : Block
{
    using Block::Block; Biquad f[3][2]; Glide g; void prepare() override {} void reset() override { for (auto& a : f) for (auto& b : a) b.reset(); }
    GK_PROCESS
    {
        GK_UNUSED; float* d[] { l, r }; const float t = db(p[0]); const bool treble = p[3] > 0.5f;
        for (int k = 0; k < (st ? 2 : 1); ++k) { f[0][k].set(Biquad::LowShelf, sr, 95, 0.7, p[1]); f[1][k].set(Biquad::HighShelf, sr, 3700, 0.7, p[2]); f[0][k].run(d[k], n); f[1][k].run(d[k], n); if (treble) { f[2][k].set(Biquad::LowShelf, sr, 420, 0.42, -20); f[2][k].run(d[k], n); } }
        for (int i = 0; i < n; ++i) { const float a = g.to(t, 0.002f); l[i] *= a; if (st) r[i] *= a; }
    }
};
struct DriveBlock : Block
{
    using Block::Block; VoiceEngine ve; Drive d; Biquad body; bool mono() const override { return true; } void prepare() override { d.prepare(sr, max); ve.prepare(sr, max); } void reset() override { d.reset(); body.reset(); ve.reset(); }
    GK_PROCESS { GK_UNUSED; if (p[3] > 2.5f) { const float k[] { p[0] * 0.1f, 0.5f, 0.5f, p[1] * 0.1f, 0.5f, 0.5f }; ve.process(l, n, pedalVoices[juce::jlimit(0, 3, int(p[3]) - 3)], k, p[2]); return; } if (p[3] > 0.5f) { body.set(Biquad::LowShelf, sr, 240, 0.7, p[3] > 1.5f ? 7 : 4); body.run(l, n); } d.process(l, n, p[0], p[3] > 1.5f ? std::min(10.0f, p[1] + 2) : p[1], p[2]); }
};
struct DistBlock : Block
{
    using Block::Block; VoiceEngine ve; Over o; Shaper s[2]; Biquad hp, eq[3], lp; Glide g, v; bool mono() const override { return true; } void prepare() override { o.os.initProcessing((size_t) max); ve.prepare(sr, max); }
    void reset() override { ve.reset(); o.os.reset(); for (auto& x : s) x.reset(); hp.reset(); lp.reset(); for (auto& e : eq) e.reset(); }
    GK_PROCESS
    {
        GK_UNUSED; const auto q01 = [](float d) { return 0.5f + d / 24; };
        if (p[5] > 0.5f) { const bool ds = p[5] < 1.5f; const float k[] { p[0] * 0.1f, q01(p[1]), q01(p[2]), q01(p[3]), 0.5f, 0.5f }; ve.process(l, n, pedalVoices[ds ? 4 : 5], k, p[4]); if (ds) { eq[0].set(Biquad::LowShelf, sr, 150, 0.7, p[1]); eq[1].set(Biquad::Peak, sr, 700, 0.8, p[2]); eq[0].run(l, n); eq[1].run(l, n); } return; }
        hp.set(Biquad::LowCut, sr, 95, 0.7); hp.run(l, n); const float t = db(14 + 3.6f * p[0]);
        o.run(l, n, [&](float* u, int m) { for (int i = 0; i < m; ++i) u[i] = s[1].tick(2.6f * s[0].tick(u[i] * g.to(t, 0.0006f) + 0.08f)); });
        lp.set(Biquad::HighCut, sr, 7200, 0.6); lp.run(l, n); eq[0].set(Biquad::LowShelf, sr, 150, 0.7, p[1]); eq[1].set(Biquad::Peak, sr, 700, 0.8, p[2]); eq[2].set(Biquad::HighShelf, sr, 2800, 0.7, p[3]); for (auto& e : eq) e.run(l, n);
        const float q = db(p[4] - 13); hp2.set(Biquad::LowCut, sr, 25, 0.7); hp2.run(l, n); for (int i = 0; i < n; ++i) l[i] *= v.to(q, 0.002f);
    }
    Biquad hp2;
};
struct FuzzBlock : Block
{
    using Block::Block; VoiceEngine ve; Over o; Factory fac; Shaper s[2]; Biquad hp, lo, hi, dc; Glide g, v; bool mono() const override { return true; } void prepare() override { o.os.initProcessing((size_t) max); ve.prepare(sr, max); }
    void reset() override { ve.reset(); fac.reset(); o.os.reset(); for (auto& x : s) x.reset(); hp.reset(); lo.reset(); hi.reset(); dc.reset(); }
    GK_PROCESS
    {
        GK_UNUSED;
        if (p[5] > 0.5f)   // gemessene Typen; Direkt mischt das unverzerrte Signal dazu
        {
            float dry[256]; const float k[] { p[0] * 0.1f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f }, mix = p[6] * 0.01f, a = db(p[2]) * 0.594f * mix; const auto& V = fuzzVoices[juce::jlimit(0, 4, int(p[5] + 0.5f) - 1)];
            for (int at = 0; at < n; at += 256) { const int m = std::min(256, n - at); float* d = l + at; std::copy(d, d + m, dry); ve.process(d, m, V, k, p[2]); if (mix > 0) for (int i = 0; i < m; ++i) d[i] += a * dry[i]; } return;
        }
        if (p[4] > 2.5f)   // Factory: Direkt blendet hier ueber, Pegel wirkt nur auf das Fuzz
        {
            float dry[256]; const float w = p[6] * 0.01f, a = db(p[2] - 15.6f) * (1 - w);
            for (int at = 0; at < n; at += 256) { const int m = std::min(256, n - at); float* d = l + at; std::copy(d, d + m, dry); fac.process(d, m, sr, o, p[0] * 0.1f, p[1] * 0.1f, p[7] * 0.1f, a); if (w > 0) for (int i = 0; i < m; ++i) d[i] += w * dry[i]; } return;
        }
        if (p[4] > 0.5f) { if (p[3] > 0.5f) { o.run(l, n, [&](float* u, int m) { for (int i = 0; i < m; ++i) u[i] = std::abs(u[i]) * 1.5f; }); dc.set(Biquad::LowCut, sr, 40, 0.7); dc.run(l, n); } const float k[] { p[0] * 0.1f, 0.5f, 0.5f, p[1] * 0.1f, 0.5f, 0.5f }; ve.process(l, n, pedalVoices[juce::jlimit(6, 8, 5 + int(p[4]))], k, p[2]); return; }
        hp.set(Biquad::LowCut, sr, 45, 0.7); hp.run(l, n); const float t = db(22 + 3.8f * p[0]); const bool oct = p[3] > 0.5f; dc.set(Biquad::LowCut, sr, 30, 0.7);
        o.run(l, n, [&](float* u, int m) { for (int i = 0; i < m; ++i) { float x = u[i]; if (oct) x = std::abs(x) * 1.5f - 0.02f; u[i] = s[1].tick(3.0f * s[0].tick(x * g.to(t, 0.0006f) + 0.25f) - 0.4f); } });
        dc.run(l, n); lo.set(Biquad::HighCut, sr, 420, 0.6); hi.set(Biquad::LowCut, sr, 1100, 0.6); const float w = p[1] * 0.1f, q = db(p[2] - 12);   // Ton: blendet zwischen dunkel und hell, Mitten fallen dabei etwas ab
        for (int i = 0; i < n; ++i) { const float x = l[i]; l[i] = (lo.tick(x) * (1 - w) * 1.5f + hi.tick(x) * w * 1.5f + 0.15f * x) * v.to(q, 0.002f); }
    }
};
// Roehrenstufe: weiche Kennlinie, deren Arbeitspunkt unter Last wandert (Gitterstrom laedt den Koppelkondensator). Leises bleibt linear, Lautes drueckt und atmet.
struct Triode
{
    Shaper s; float b = 0; void reset() { s.reset(); b = 0; }
    float tick(float x, float bias, float up, float down) { const float e = std::max(0.0f, x - 0.7f) * 0.22f; b += (std::min(e, 0.7f) - b) * (e > b ? up : down); return s.tick(x + bias - b); }
};
struct TubeBlock : Block
{
    using Block::Block; VoiceEngine ve; Over o; Triode s[3]; Shaper pwr; Biquad in1, br, cp[3], t[6], out; Glide g, m, v; float sag = 0; bool mono() const override { return true; }
    void prepare() override { o.os.initProcessing((size_t) max); ve.prepare(sr, max); } void reset() override { ve.reset(); o.os.reset(); for (auto& x : s) x.reset(); pwr.reset(); in1.reset(); br.reset(); out.reset(); for (auto& b : cp) b.reset(); for (auto& b : t) b.reset(); sag = 0; }
    struct Old { float hp, bright, lo, hi, drive2, couple, bassF, midF, midDb, trebF, power; int stages; };
    GK_PROCESS
    {
        GK_UNUSED;
        if (p[6] > 6.5f) { float k[6]; for (int i = 0; i < 6; ++i) k[i] = p[i] * 0.1f; ve.process(l, n, ampVoices[juce::jlimit(0, NumAmpVoices - 1, int(p[6]) - 7)], k, p[7]); return; }
        static const Old voices[] { { 30, 3, -22, 24, 0, 40, 110, 520, -5, 2600, 0.5f, 1 }, { 35, 5, -20, 32, 1.6f, 50, 130, 900, -2, 3000, 0.8f, 2 }, { 60, 4, -14, 42, 2.4f, 90, 120, 750, 2, 2400, 1.0f, 2 }, { 40, 2, -16, 40, 2.0f, 65, 110, 640, 1, 2200, 0.9f, 2 },
            { 75, 2, -4, 56, 3.4f, 110, 100, 560, -4, 2700, 0.8f, 3 }, { 22, 0, -20, 28, 1.2f, 25, 80, 450, 0, 1900, 0.7f, 1 }, { 30, 4, -20, 8, 0, 30, 160, 800, -4, 4200, 0.2f, 1 } };
        const auto& V = voices[juce::jlimit(0, 6, int(p[6]))]; const double os = sr * Over::X; const float gd = db(V.lo + (V.hi - V.lo) * std::pow(p[0] * 0.1f, 0.8f)), pw = V.power * db(-8 + 2.0f * p[5]);
        in1.set(Biquad::LowCut, sr, V.hp, 0.7); br.set(Biquad::HighShelf, sr, 1800, 0.6, V.bright); in1.run(l, n); br.run(l, n);
        for (auto& c2 : cp) c2.set(Biquad::LowCut, os, V.couple, 0.6); cp[2].set(Biquad::LowCut, os, 25, 0.6);
        t[0].set(Biquad::LowShelf, os, V.bassF, 0.7, (p[1] - 5) * 2.4); t[1].set(Biquad::Peak, os, V.midF, 0.7, V.midDb + (p[2] - 5) * 2.2); t[2].set(Biquad::HighShelf, os, V.trebF, 0.7, (p[3] - 5) * 2.4); t[3].set(Biquad::HighShelf, os, 4200, 0.8, (p[4] - 5) * 1.6); t[4].set(Biquad::HighCut, os, 11000, 0.6); t[5].set(Biquad::Peak, os, 88, 0.9, 2.5);
        const float up = 1 - std::exp(-1.0f / float(os * 0.004)), down = 1 - std::exp(-1.0f / float(os * 0.055)), sa = 1 - std::exp(-1.0f / float(os * 0.030)), sr2 = 1 - std::exp(-1.0f / float(os * 0.180));
        o.run(l, n, [&](float* u, int k)
        {
            for (int i = 0; i < k; ++i)
            {
                float x = s[0].tick(u[i] * g.to(gd, 0.0006f), 0.1f, up, down); x = cp[0].tick(x);
                if (V.stages > 1) x = cp[1].tick(s[1].tick(x * V.drive2, -0.12f, up, down)); if (V.stages > 2) x = cp[2].tick(s[2].tick(x * 2.6f, 0.06f, up, down));
                x = t[2].tick(t[1].tick(t[0].tick(x))); const float a = std::abs(x); sag += (a - sag) * (a > sag ? sa : sr2);     // Netzteil: gibt beim Anschlag nach und erholt sich langsam
                x = pwr.tick(x * m.to(pw * 1.6f, 0.0006f) * (1 - 0.3f * std::min(1.0f, sag))); u[i] = t[5].tick(t[4].tick(t[3].tick(x)));
            }
        });
        out.set(Biquad::LowCut, sr, 20, 0.7); out.run(l, n); const float q = db(p[7] - 11 + (V.stages == 1 ? 5 : 0) - 0.7f * p[5]); for (int i = 0; i < n; ++i) l[i] *= v.to(q, 0.002f);
    }
};
} // namespace gk
#include "NamPaar.h"
namespace gk
{
struct NamBlock : Block
{
    using Block::Block; NamSide a, b; NamFade fade; Biquad eq[3]; Glide g, v; bool mono() const override { return true; }
    void prepare() override
    {
        a.clear(); b.clear(); latency = 0; error.clear(); a.dc.set(Biquad::LowCut, sr, 12, 0.7); b.dc = a.dc; if (file == juce::File()) return;
        if (! open(a, file)) return; latency = a.latency; if (file2 == juce::File() || ! open(b, file2)) return;
        try
        {
            static std::mutex mx; static std::map<juce::String, NamMatch> known; const auto key = NamSide::keyOf(file, eco) + "|" + NamSide::keyOf(file2, eco) + "|" + juce::String(sr); bool have = false; { std::lock_guard<std::mutex> q(mx); if (const auto it = known.find(key); it != known.end()) { fade.match = it->second; have = true; } }
            if (! have) { NamSide x, y; x.dc = y.dc = a.dc; x.load(file, sr, max, eco); y.load(file2, sr, max, eco); fade.match = NamMatch::measure(x, y, sr, max); std::lock_guard<std::mutex> q(mx); known[key] = fade.match; }
            a.setDelay(std::max(0, fade.match.shift)); b.setDelay(std::max(0, -fade.match.shift)); latency = a.latency + a.delay; fade.prepare(max);
        }
        catch (const std::exception& e) { b.clear(); error = T("Modell nicht lesbar: ") + juce::String(e.what()); }
    }
    bool open(NamSide& s, const juce::File& f)
    {
        if (! f.existsAsFile()) { error = T("Modell fehlt: ") + f.getFileName(); return false; }
        try { s.load(f, sr, max, eco); return true; } catch (const std::exception& e) { s.clear(); error = T("Modell nicht lesbar: ") + juce::String(e.what()); return false; }
    }
    void reset() override { a.reset(); b.reset(); fade.reset(); for (auto& e : eq) e.reset(); }
    GK_PROCESS
    {
        GK_UNUSED; const float in0 = db(p[0]), out0 = db(p[4]); for (int i = 0; i < n; ++i) l[i] *= g.to(in0, 0.002f);
        if (a.amp && b.amp) fade.process(a, b, l, n, sr, p[NamBlend] * 0.01f, p[0]); else if (a.amp) a.run(l, n, sr);
        eq[0].set(Biquad::LowShelf, sr, 140, 0.7, p[1]); eq[1].set(Biquad::Peak, sr, 700, 0.7, p[2]); eq[2].set(Biquad::HighShelf, sr, 2800, 0.7, p[3]); for (int k = 0; k < 3; ++k) if (p[k + 1] != 0) eq[k].run(l, n);
        for (int i = 0; i < n; ++i) l[i] *= v.to(out0, 0.002f);
    }
};
struct CabBlock : Block
{
    using Block::Block; std::unique_ptr<juce::dsp::Convolution> conv; Biquad f[8][2], cone[9][2]; PostFilter body[2]; Biquad tilt[2]; Glide v; bool impulse = false; int shape = -1;
    void prepare() override
    {
        conv.reset(); impulse = false; error.clear(); if (file == juce::File()) return; if (! file.existsAsFile()) { error = T("Box fehlt: ") + file.getFileName(); return; }
        conv = std::make_unique<juce::dsp::Convolution>(); conv->prepare({ sr, (juce::uint32) max, 2 }); conv->loadImpulseResponse(file, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::yes, 8192, juce::dsp::Convolution::Normalise::yes);
        std::vector<float> z((size_t) max * 2); float* c[] { z.data(), z.data() + max };        // der Impuls kommt asynchron: hier (nie im Audio-Thread) darauf warten
        for (int t = 0; t < 300 && conv->getCurrentIRSize() < 2; ++t) { juce::dsp::AudioBlock<float> b(c, 2, (size_t) max); conv->process(juce::dsp::ProcessContextReplacing<float>(b)); juce::Thread::sleep(4); }
        impulse = conv->getCurrentIRSize() > 1; if (! impulse) error = T("Impuls nicht lesbar: ") + file.getFileName(); std::fill(z.begin(), z.end(), 0.0f); for (int k = 0; k < 40; ++k) { juce::dsp::AudioBlock<float> b(c, 2, (size_t) max); conv->process(juce::dsp::ProcessContextReplacing<float>(b)); }
    }
    void reset() override { if (conv) conv->reset(); for (auto& a : f) for (auto& b : a) b.reset(); for (auto& a : cone) for (auto& b : a) b.reset(); for (auto& b : body) b.reset(); for (auto& b : tilt) b.reset(); shape = -1; }
    GK_PROCESS
    {
        GK_UNUSED; struct V { float hp, bump, bumpDb, dip, dipDb, pres, presDb, lp, g; };
static const V vs[] { { 58, 125, 3, 420, -3, 2700, 5, 5200, 3 }, { 54, 115, 3, 480, -4, 3000, 6, 5800, 3 }, { 48, 105, 5, 420, -3, 2300, 4, 4400, 3 }, { 50, 98, 6, 520, -5, 2900, 7, 5000, 3 }, { 30, 75, 5, 500, -3, 1900, 3, 3900, 2 }, { 45, 180, 2, 700, -4, 5200, 3, 11000, 1 } };
        // Eigenleben von Membran, Gehaeuse und Mikrofonabstand: unregelmaessige schmale Spitzen und Loecher, ohne die eine Box flach klingt.
        static const float modes[6][9][3] { { { 235, 2.5f, 3 }, { 610, -3, 4 }, { 980, 2, 5 }, { 1420, -3.5f, 5 }, { 1900, 2.5f, 6 }, { 2450, -3, 7 }, { 3300, 3, 6 }, { 4100, -5, 6 }, { 6100, 3, 4 } }, { { 210, 2, 3 }, { 540, -2.5f, 4 }, { 890, 2.5f, 5 }, { 1310, -3, 5 }, { 1750, 2, 6 }, { 2300, -3.5f, 7 }, { 3500, 3, 6 }, { 4500, -5, 6 }, { 6500, 3, 4 } },
            { { 190, 2, 3 }, { 330, -2.5f, 4 }, { 760, 2, 5 }, { 1180, -3, 5 }, { 1620, 2.5f, 6 }, { 2080, -3, 7 }, { 2750, 3, 6 }, { 3650, -5, 5 }, { 5200, 2.5f, 4 } }, { { 175, 2, 3 }, { 360, -3, 4 }, { 820, 2, 5 }, { 1250, -3, 5 }, { 1780, 2.5f, 6 }, { 2350, -3.5f, 7 }, { 3150, 3, 6 }, { 4050, -5.5f, 5 }, { 5600, 3, 4 } },
            { { 140, 2, 3 }, { 290, -2, 4 }, { 620, 2, 5 }, { 940, -3, 5 }, { 1350, 2, 6 }, { 1850, -3, 6 }, { 2500, 2.5f, 6 }, { 3200, -4, 5 }, { 4400, 2, 4 } }, { { 105, 2, 3 }, { 205, 2.5f, 5 }, { 410, -2, 5 }, { 780, 1.5f, 5 }, { 1400, -2, 5 }, { 2300, 1.5f, 5 }, { 3400, -2, 5 }, { 5200, 2, 4 }, { 8200, -2, 4 } } };
        float* d[] { l, r }; const int nc = st ? 2 : 1; const float mic = p[1] - 5; float g = p[4];
        if (impulse) { juce::dsp::AudioBlock<float> b(d, (size_t) nc, (size_t) n); conv->process(juce::dsp::ProcessContextReplacing<float>(b)); g += 12; for (int k = 0; k < nc; ++k) if (mic != 0) { f[5][k].set(Biquad::HighShelf, sr, 2400, 0.6, mic * 1.2); f[5][k].run(d[k], n); } }
        else if (p[0] > 5.5f)
        {
            const int at = juce::jlimit(0, NumBoxVoices - 1, int(p[0]) - 6); if (shape != at + 6) { shape = at + 6; for (auto& b : body) b.set(sr, boxVoices[at].post); }
            for (int k = 0; k < nc; ++k) { body[k].run(d[k], n); if (mic != 0) { tilt[k].set(Biquad::HighShelf, sr, 2400, 0.6, mic * 1.2); tilt[k].run(d[k], n); } }
        }
        else
        {
            const auto& q = vs[juce::jlimit(0, 5, int(p[0]))]; g += q.g;
            for (int k = 0; k < nc; ++k) { f[0][k].set(Biquad::LowCut, sr, q.hp, 0.9); f[1][k].set(Biquad::Peak, sr, q.bump, 1.1, q.bumpDb); f[2][k].set(Biquad::Peak, sr, q.dip, 0.9, q.dipDb); f[3][k].set(Biquad::Peak, sr, q.pres, 1.2, q.presDb + mic * 0.9); f[4][k].set(Biquad::HighCut, sr, q.lp * std::exp2(mic * 0.09), 0.85); f[5][k].set(Biquad::HighCut, sr, q.lp * 1.25 * std::exp2(mic * 0.09), 0.6); for (int j = 0; j < 6; ++j) f[j][k].run(d[k], n); }
            const int kind = juce::jlimit(0, 5, int(p[0])); if (kind != shape) { shape = kind; for (int j = 0; j < 9; ++j) for (int k = 0; k < 2; ++k) cone[j][k].set(Biquad::Peak, sr, modes[kind][j][0], modes[kind][j][2], modes[kind][j][1]); } for (int k = 0; k < nc; ++k) for (auto& c2 : cone) c2[k].run(d[k], n);
        }
        const float a = db(g); for (int k = 0; k < nc; ++k) { f[6][k].set(Biquad::LowCut, sr, p[2], 0.7); f[7][k].set(Biquad::HighCut, sr, p[3], 0.7); f[6][k].run(d[k], n); f[7][k].run(d[k], n); } for (int i = 0; i < n; ++i) { const float x = v.to(a, 0.002f); l[i] *= x; if (st) r[i] *= x; }
    }
};
struct EqBlock : Block
{
    using Block::Block; Eq e; bool was = false; Glide v; void prepare() override {} void reset() override { e.prepare(sr); was = false; }
    GK_PROCESS { GK_UNUSED; float* d[] { l, r }; const float q[] { p[1], p[2], p[3], p[4], p[0], p[5] }; if (st && ! was) e.copyLeftToRight(); was = st; e.process(d, st ? 2 : 1, n, q); const float a = db(p[6]); for (int i = 0; i < n; ++i) { const float x = v.to(a, 0.002f); l[i] *= x; if (st) r[i] *= x; } }
};
struct GraphicBlock : Block
{
    using Block::Block; Biquad f[7][2]; Glide v, s[7]; void prepare() override {} void reset() override { for (auto& a : f) for (auto& b : a) b.reset(); }
    GK_PROCESS { GK_UNUSED; float* d[] { l, r }; for (int k = 0; k < 7; ++k) { const float g = s[k].to(p[k], 0.3f); if (std::abs(g) < 0.02f) continue; for (int j = 0; j < (st ? 2 : 1); ++j) { f[k][j].set(Biquad::Peak, sr, 100 << k, 1.1, g); f[k][j].run(d[j], n); } } const float a = db(p[7]); for (int i = 0; i < n; ++i) { const float x = v.to(a, 0.002f); l[i] *= x; if (st) r[i] *= x; } }
};
struct WahBlock : Block
{
    using Block::Block; float a = 0, b = 0, env = 0, e1 = 0; Osc o; Glide pos; Biquad voice; int was = -1; bool mono() const override { return true; } void prepare() override {} void reset() override { a = b = env = e1 = 0; voice.reset(); was = -1; }
    // Bereich, Filterart (0 Tiefpass, 1 Band, 2 Glocke) und feste Klangspitze am oberen Ende. Gemessen am Verhalten der Vorbilder.
    struct Kind { float lo, hi; int art; float bell; };
    static const Kind& kind(int k) { static const Kind t[] { { 200, 985, 0, 11 }, { 320, 1254, 0, 11 }, { 440, 1630, 0, 11 }, { 590, 1849, 0, 10 }, { 402, 2300, 0, 0 }, { 200, 2478, 0, 0 }, { 320, 1254, 1, 0 }, { 320, 1254, 2, 0 }, { 100, 2770, 0, 0 }, { 100, 2770, 1, 0 } }; return t[juce::jlimit(0, 9, k)]; }
    // Huellkurvenfilter mit Lampe, gemessen am Vorbild: Pegel in dB bestimmt die Filterfrequenz geradlinig in Hz, 16,7 dB fuehren von Anschlag zu Anschlag.
    // Aufwaerts setzt die Oeffnung erst spaet und dann kraeftig ein. Stellung = Bereich (1200 bis 2800 Hz am oberen Rand), Rate = wie schnell es zurueckgeht.
    void funky(float* l, int n, const float* p, bool band, bool down)
    {
        static const float up[] { 0, 0.0246f, 0.0555f, 0.0614f, 0.087f, 0.1078f, 0.158f, 0.221f, 0.347f, 0.5585f, 0.8756f, 1 }, at[] { -60.1f, -52, -42, -40, -36, -34, -32, -30, -28, -26, -24, -23.3f };
        const float fs = float(sr), hi = 1200 * std::pow(2.3333f, p[0] * 0.01f), ka = 1 - std::exp(-1 / (fs * 0.035f)), kr = 1 - std::exp(-1 / (fs * 0.107f / std::max(0.1f, p[4]))), sens = p[3] * 0.1f, Q = (2 + (p[1] - 1) * 0.66667f) * (band ? 2.4f : 1.0f), kk = 1 / Q;
        for (int i = 0; i < n; ++i)
        {
            const float x = l[i], ax = std::abs(x); env += (ax - env) * (ax > env ? ka : kr);
            if ((cnt++ & 7) == 0)
            {
                const float L = 20 * std::log10(env + 1e-7f) - 2.75f; float t = 0;
                if (down) t = 1 - juce::jlimit(0.0f, 1.0f, (L + 31.3f + 18 * sens) / 16.75f); else { const float q = L + 18 * (sens - 0.5f); if (q >= at[11]) t = 1; else for (int j = 0; j < 11; ++j) if (q >= at[j] && q < at[j + 1]) t = up[j] + (up[j + 1] - up[j]) * (q - at[j]) / (at[j + 1] - at[j]); }
                gf = std::tan(3.14159265f * (100 + (hi - 100) * t) / fs);
            }
            const float h = 1 / (1 + gf * (gf + kk)), v1 = h * (a + gf * (x - b)), v2 = b + gf * v1; a = 2 * v1 - a; b = 2 * v2 - b; l[i] += p[5] * 0.01f * ((band ? 0.595f * (x + 9.7f * v1 * kk) : v2) - x);
        }
    }
    float gf = 0.01f; int cnt = 0;
    GK_PROCESS
    {
        GK_UNUSED; const float w = p[5] * 0.01f, k = 1 / p[1]; const int mode = int(p[2]), snd = int(p[6]);
        if (snd > 1)
        {
            // Auto: Die Huellkurve bestimmt die Stellung. Tempo ist im LFO die Geschwindigkeit, bei Auto wie schnell der Filter wieder zugeht.
            if ((snd == 10 || snd == 11) && (mode == 1 || mode == 3)) { funky(l, n, p, snd == 11, mode == 3); return; }
            const bool soft = snd == 12, funk = snd == 10 || snd == 11; const Kind& K = kind(snd - 2); const float fs = float(sr), at = 1 - std::exp(-1 / (fs * 0.012f)), re = 1 - std::exp(-1 / (fs * 0.0625f / std::max(0.1f, p[4]))), sm = 1 - std::exp(-1 / (fs * 0.012f)), gain = (funk ? 12.0f * db(27 * (p[3] * 0.1f - 0.6f)) : 22.0f * db(9.5f * (p[3] * 0.1f - 0.6f))), Q = 7 * std::exp2((p[1] - 5.5f) / 4.5f) * (funk ? 0.75f : 1.0f);
            if (was != snd) { was = snd; if (! soft && K.bell > 0) voice.set(Biquad::Peak, sr, K.hi, 1.5, K.bell); } const float oct = std::log2(K.hi / K.lo);
            for (int i = 0; i < n; ++i)
            {
                const float x = l[i], ax = std::abs(x); e1 += (ax - e1) * (ax > e1 ? at : re); env += (e1 - env) * sm; const float ph = o.step(p[4], sr);
                float t = mode == 0 ? p[0] * 0.01f : mode == 2 ? 0.5f + 0.5f * Osc::sine(ph) : std::min(1.0f, env * gain); if (mode == 3) t = 1 - t; if (mode == 2 && ! soft) t *= p[3] * 0.1f;
                if (soft)      // sanftes Wandern: Band neben dem trockenen Ton. Stellung = unterer Rand, Empfindlichkeit = Weite
                {
                    const float q0 = pos.to(t, 0.02f), f = 213 * std::exp2(1.21f * std::pow(p[0] * 0.01f, 0.75f)) + q0 * p[3] * 125, g = std::tan(3.14159265f * f / fs), kk = 1.96f / p[1], h = 1 / (1 + g * (g + kk)), v1 = h * (a + g * (x - b)), v2 = b + g * v1; a = 2 * v1 - a; b = 2 * v2 - b; l[i] += w * (v1 * kk * 2 - x); continue;
                }
                const float s = std::pow(pos.to(t, 0.006f), funk ? 1.0f : 1.4f), f = std::min(K.lo * std::exp2(oct * s), fs * 0.4f), g = std::tan(3.14159265f * f / fs);
                const float kk = K.art == 0 ? 1 / Q : K.art == 1 ? 1 / (Q * (0.96f - 0.5f * s)) : 1 / (Q * (1.45f - 1.2f * s)), h = 1 / (1 + g * (g + kk)), v1 = h * (a + g * (x - b)), v2 = b + g * v1; a = 2 * v1 - a; b = 2 * v2 - b;
                float y = K.art == 0 ? v2 * 0.87f : funk ? v1 * kk * 4 : K.art == 1 ? v1 * kk * db(20.4f - 8 * s) + 0.1f * x : x + v1 * kk * (db(20 - 8 * s) - 1); if (K.bell > 0) y = voice.tick(y); l[i] += w * (y - x);
            }
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            env += (std::abs(l[i]) - env) * (std::abs(l[i]) > env ? 0.01f : 0.0004f); const float ph = o.step(p[4], sr); const float t = mode == 0 ? p[0] * 0.01f : mode == 1 ? std::min(1.0f, env * p[3] * 1.4f + p[0] * 0.003f) : mode == 3 ? 1 - std::min(1.0f, env * p[3] * 1.4f + p[0] * 0.003f) : 0.5f + 0.5f * Osc::sine(ph) * p[3] * 0.1f;
            if (snd == 1)   // Spulen-Wah: schmale Spitze, die nach oben enger und lauter wird, darunter faellt alles steil ab
            {
                const float s = pos.to(t, 0.004f), f = 300 * std::exp2(2.317f * s), kk = 4.5f / (p[1] * (4.06f + 2.14f * s)), g = std::tan(3.14159265f * f / float(sr)), h = 1 / (1 + g * (g + kk)), v1 = h * (a + g * (l[i] - b)), v2 = b + g * v1; a = 2 * v1 - a; b = 2 * v2 - b;
                l[i] += w * (v1 * kk * db(19 + 2.6f * s) + v2 * db(-15.3f - 16 * s) - l[i]); continue;
            }
            const float f = 380 * std::exp2(pos.to(t, 0.004f) * 2.6f), g = std::tan(3.14159265f * f / float(sr)), h = 1 / (1 + g * (g + k)), v1 = h * (a + g * (l[i] - b)), v2 = b + g * v1; a = 2 * v1 - a; b = 2 * v2 - b;
            l[i] += w * ((v1 * k * 2.4f + v2 * 0.25f) - l[i]);
        }
    }
};
struct ChorusBlock : Block
{
    using Block::Block; Line d[2]; Osc o; bool makesStereo() const override { return true; } void prepare() override { for (auto& x : d) x.size(int(sr * 0.04)); } void reset() override { for (auto& x : d) x.clear(); }
    GK_PROCESS
    {
        GK_UNUSED; const int art = int(p[4]); const float ms = float(sr) * 0.001f, wd = p[3] * 0.0025f; const auto tri = [](float q) { q -= std::floor(q); return 4 * std::abs(q - 0.5f) - 1; };
        if (art == 3)        // zwei gegenlaeufige Stimmen: breit, ohne hoerbares Leiern
        {
            const float w = p[2] * 0.01f, dep = 3 * ms * p[1] * 0.01f; for (int i = 0; i < n; ++i) { const float ph = o.step(p[0], sr); d[0].push(l[i]); d[1].push(r[i]); const float a = dep * tri(ph), b = dep * tri(ph + wd); l[i] += w * (d[0].at(13 * ms + a) + d[0].at(13 * ms - a)); r[i] += w * (d[1].at(13 * ms + b) + d[1].at(13 * ms - b)); } return;
        }
        if (art == 2)        // Eimerkette: laengere Grundverzoegerung, dreieckig, leicht dunkel
        {
            const float w = p[2] * 0.01f, dep = 3 * ms * p[1] * 0.01f, a = 1 - std::exp(-6.2832f * 6500 / float(sr)); for (int i = 0; i < n; ++i) { const float ph = o.step(p[0], sr); d[0].push(l[i]); d[1].push(r[i]); lp[0] += a * (d[0].at(20.4f * ms + dep * tri(ph)) - lp[0]); lp[1] += a * (d[1].at(20.4f * ms + dep * tri(ph + wd)) - lp[1]); l[i] += w * lp[0]; r[i] += w * lp[1]; } return;
        }
        const bool vib = art == 1; const float w = vib ? 1 : p[2] * 0.01f, dry = vib ? 0 : 1 - 0.4f * w, dep = float(sr) * 0.0045f * p[1] * 0.01f, base = float(sr) * (vib ? 0.006f : 0.011f);
        for (int i = 0; i < n; ++i) { const float ph = o.step(p[0], sr); d[0].push(l[i]); d[1].push(r[i]); l[i] = dry * l[i] + w * d[0].at(base + dep * Osc::sine(ph)); r[i] = dry * r[i] + w * d[1].at(base + dep * Osc::sine(ph + wd)); }
    }
    float lp[2] {};
};
struct FlangerBlock : Block
{
    using Block::Block; Line d[2]; Osc o; float fb[2] {}; bool makesStereo() const override { return true; } void prepare() override { for (auto& x : d) x.size(int(sr * 0.012)); } void reset() override { for (auto& x : d) x.clear(); fb[0] = fb[1] = 0; }
    GK_PROCESS { GK_UNUSED; const float w = p[3] * 0.01f, dep = float(sr) * 0.007f * p[1] * p[1] * 0.0001f, k = p[2] * 0.01f; for (int i = 0; i < n; ++i) { const float ph = o.step(p[0], sr); float* x[] { &l[i], &r[i] }; for (int c2 = 0; c2 < 2; ++c2) { d[c2].push(*x[c2] + fb[c2] * k); const float y = d[c2].at(float(sr) * 0.0007f + dep * (0.5f + 0.5f * Osc::sine(ph + 0.12f * float(c2)))); fb[c2] = std::tanh(y); *x[c2] = *x[c2] * (1 - 0.5f * w) + y * w; } } }
};
struct PhaserBlock : Block
{
    using Block::Block; float z[2][8] {}, fb[2] {}; Biquad dim[2]; bool vibe = false; Osc o; bool makesStereo() const override { return true; } void prepare() override {} void reset() override { for (auto& a : z) std::fill(a, a + 8, 0.0f); for (auto& a : zz) std::fill(a, a + 12, 0.0f); fb[0] = fb[1] = 0; for (auto& d : dim) d.reset(); vibe = false; }
    // Eigene Klaenge ab 1, am Verhalten der Vorbilder gemessen: gleiche Allpass-Stufen, Rueckfuehrung um ein Sample verzoegert, Sinus wandert linear in Hz.
    // Tiefe = wie weit der untere Rand unter dem oberen liegt, Lage verschiebt beide um bis zu eine Oktave. "Schnell" laeuft mit 40facher Rate bis in den Hoerbereich.
    float zz[2][12] {}; Glide top, bot; int was = 0;
    void measured(float* l, float* r, int n, const float* p, int snd)
    {
        struct Kind { int stages; float hi; bool pure; }; static const Kind ks[] { { 10, 3746, false }, { 10, 9261, false }, { 4, 3800, false }, { 6, 4182, true }, { 12, 4182, true }, { 6, 4182, true }, { 12, 4182, true } }; const auto& K = ks[juce::jlimit(1, 7, snd) - 1];
        if (was != snd) { was = snd; for (auto& a : zz) std::fill(a, a + 12, 0.0f); fb[0] = fb[1] = 0; top.set = bot.set = false; }
        const float hi = std::min(K.hi * std::exp2((p[7] - 50) / 50), float(sr) * 0.42f), lo = std::max(30.0f, hi * (1 - 0.01f * p[1])), k = 0.01f * p[2], wet = 0.01f * p[3], dry = 1 - wet, hz = p[0] * (snd > 5 ? 40.0f : 1.0f), w0 = 3.14159265f / float(sr);
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f + 0.5f * Osc::sine(o.step(hz, sr)), b = bot.to(lo, 0.001f), f = b + (top.to(hi, 0.001f) - b) * x * (0.88f + 0.12f * x), t = std::tan(w0 * f), a = (t - 1) / (t + 1); float* d[] { &l[i], &r[i] };
            for (int c = 0; c < 2; ++c) { float y = *d[c] + fb[c] * k; for (int j = 0; j < K.stages; ++j) { const float q = a * y + zz[c][j]; zz[c][j] = y - a * q; y = q; } fb[c] = y; *d[c] = K.pure ? -y * wet * 2 : *d[c] * dry + y * wet; }
        }
    }
    // Vibe: vier Stufen, der bewegte Anteil verliert Hoehen wie bei den Fotozellen-Schaltungen
    GK_PROCESS { GK_UNUSED; if (p[6] > 0.5f) { measured(l, r, n, p, int(p[6])); return; } was = 0; const bool vb = p[4] > 2.5f; if (vb && ! vibe) for (auto& d : dim) d.set(Biquad::HighShelf, sr, 5200, 0.75, -12.5); vibe = vb; const int N = vb ? 4 : 4 + 2 * int(p[4]); const float w = p[3] * 0.01f, k = p[2] * 0.01f, dep = p[1] * 0.01f; for (int i = 0; i < n; ++i) { const float ph = o.step(p[0], sr); float* x[] { &l[i], &r[i] }; for (int c2 = 0; c2 < 2; ++c2) { const float f = 700 * std::exp2(1.9f * dep * Osc::sine(ph + 0.08f * float(c2))), t = std::tan(3.14159265f * f / float(sr)), a = (t - 1) / (t + 1); float y = *x[c2] + fb[c2] * k; for (int j = 0; j < N; ++j) { const float q = a * y + z[c2][j]; z[c2][j] = y - a * q; y = q; } fb[c2] = y; if (vb) y = dim[c2].tick(y); *x[c2] = *x[c2] * (1 - w) + y * w; } } }
};
struct TremBlock : Block
{
    using Block::Block; Osc o; Glide g[2]; bool makesStereo() const override { return true; } void prepare() override {} void reset() override {}
    GK_PROCESS { GK_UNUSED; static const float div[] { 0, 1, 2, 3, 4 }; const float hz = p[4] > 0.5f ? float(c.bpm / 60) * div[int(p[4])] : p[0], d = p[1] * 0.01f, off = p[3] > 0.5f ? 0.5f : 0.0f; for (int i = 0; i < n; ++i) { const float ph = o.step(hz, sr); float* x[] { &l[i], &r[i] }; for (int k = 0; k < 2; ++k) { float s = Osc::sine(ph + off * float(k)); if (p[2] > 0.5f) s = juce::jlimit(-1.0f, 1.0f, s * 6); *x[k] *= g[k].to(1 - d * (0.5f + 0.5f * s), 0.02f); } } }
};
struct RotaryBlock : Block
{
    using Block::Block; Line d; Osc h, b; float hs = 0.8f, bs = 0.7f, lp = 0; bool makesStereo() const override { return true; } void prepare() override { d.size(int(sr * 0.01)); } void reset() override { d.clear(); lp = 0; }
    GK_PROCESS { GK_UNUSED; const bool fast = p[0] > 0.5f; const float th = fast ? 6.7f : 0.8f, tb = fast ? 5.7f : 0.66f, dep = p[1] * 0.01f, w = p[2] * 0.01f, a = 1 - std::exp(-6.2832f * 800 / float(sr)), kh = 1 / float(sr * 0.5), kb = 1 / float(sr * 1.6); for (int i = 0; i < n; ++i) { hs += (th - hs) * kh; bs += (tb - bs) * kb; const float x = 0.5f * (l[i] + r[i]); lp += a * (x - lp); d.push(x - lp); const float ph = h.step(hs, sr), pb = b.step(bs, sr), m = float(sr) * 0.0006f * dep, base = float(sr) * 0.002f; const float yl = d.at(base + m * Osc::sine(ph)) * (1 + 0.5f * dep * Osc::sine(ph + 0.25f)) + lp * (1 + 0.35f * dep * Osc::sine(pb)), yr = d.at(base - m * Osc::sine(ph)) * (1 - 0.5f * dep * Osc::sine(ph + 0.25f)) + lp * (1 - 0.35f * dep * Osc::sine(pb)); l[i] += w * (yl - l[i]); r[i] += w * (yr - r[i]); } }
};
struct PitchBlock : Block
{
    using Block::Block; Shifter s[2]; Glide a, b; Biquad dark[3]; bool cut = false; bool mono() const override { return true; } void prepare() override { for (auto& x : s) x.prepare(sr); } void reset() override { for (auto& x : s) x.reset(); for (auto& x : dark) x.reset(); cut = false; }
    // Daempfung: steiler Tiefpass nur auf den Stimmen (12 kHz bis 600 Hz) und unten schlank ab 140 Hz, wie bei Orgel-Oktavern
    GK_PROCESS
    {
        GK_UNUSED; const float k = p[5] * 0.01f, g1 = p[1] * 0.01f, g2 = p[3] * 0.01f, d = p[4] * 0.01f; const bool on = p[7] > 0.5f; if (on != cut) { cut = on; for (auto& x : dark) x.reset(); } if (on) for (int i = 0; i < 2; ++i) dark[i].set(Biquad::HighCut, sr, 12000 * std::pow(0.05f, p[7] * 0.01f), i ? 1.31 : 0.54); if (on) dark[2].set(Biquad::LowCut, sr, 140, 0.7);
        for (int i = 0; i < n; ++i) { const float x = l[i], y1 = g1 > 0 ? s[0].tick(x, a.to(std::round(p[0]) * k, 0.002f)) : 0, y2 = g2 > 0 ? s[1].tick(x, b.to(std::round(p[2]) * k, 0.002f)) : 0; float y = y1 * g1 + y2 * g2; if (on) y = dark[2].tick(dark[1].tick(dark[0].tick(y))); l[i] = x * d + y; }
    }
};
struct RingBlock : Block
{
    using Block::Block; Osc o, w; Glide f; void prepare() override {} void reset() override {}
    GK_PROCESS { GK_UNUSED; const float m = p[1] * 0.01f; for (int i = 0; i < n; ++i) { const float s = Osc::sine(o.step(f.to(p[0], 0.001f) * (1 + 0.3f * p[2] * 0.01f * Osc::sine(w.step(0.7f, sr))), sr)) * 1.4f; l[i] += m * (l[i] * s - l[i]); if (st) r[i] += m * (r[i] * s - r[i]); } }
};
struct DelayBlock : Block
{
    using Block::Block; Line d[2]; float lp[2] {}, hp[2] {}, bbd[2][2] {}, rev = 0; Glide t, m; Osc o; bool tail() const override { return true; } bool makesStereo() const override { return true; }
    void prepare() override { for (auto& x : d) x.size(int(sr * 5.4)); } void reset() override { for (auto& x : d) x.clear(); lp[0] = lp[1] = hp[0] = hp[1] = 0; for (auto& x : bbd) x[0] = x[1] = 0; t.set = false; }
    GK_PROCESS
    {
        GK_UNUSED; static const float div[] { 0, 2, 1, 0.75f, 2.0f / 3, 0.5f, 0.25f, 4, 1.5f, 4.0f / 3, 1.0f / 3, 0.375f, 1.0f / 6, 0.125f }; float ms = p[1] > 0.5f ? float(60000 / juce::jlimit(30.0, 300.0, c.bpm)) * div[int(p[1])] : p[0]; ms = juce::jlimit(15.0f, int(p[5]) == 3 ? 2000.0f : 4000.0f, ms);
        const int art = int(p[5]); const float T = float(sr) * ms * 0.001f, fb = p[2] * 0.01f, ton = p[3], a = 1 - std::exp(-6.2832f * std::min(18000.0f, (art == 4 ? 900 * std::exp2(ton * 0.4f) : 900 * std::exp2(ton * 0.36f) * (art == 2 ? 0.6f + 0.004f * ton * ton : 1.0f))) / float(sr)), leak = art < 2 ? 0.2f + 0.08f * ton : 0.0f, h = 1 - std::exp(-6.2832f * (art == 4 ? 25 + 160 * (1 - ton * 0.1f) * (1 - ton * 0.1f) : art == 2 ? 60.0f : 18.0f) / float(sr)), k = 1 - std::exp(-1.0f / float(sr * 0.09)), wob = p[6] * 0.01f * float(sr) * 0.0025f + (art == 2 ? float(sr) * 0.0003f : 0);
        for (int i = 0; i < n; ++i)
        {
            const float tt = std::min(t.to(T, k) + wob * (1 + Osc::sine(o.step(0.8f, sr))), float(d[0].mask) * 0.49f), g = in.getNextValue(); float y[2];
            if (art == 3) { rev += 1 / tt; if (rev >= 1) rev -= 1; const float q = rev < 0.5f ? rev + 0.5f : rev - 0.5f, w = std::sin(3.14159265f * rev); for (int j = 0; j < 2; ++j) y[j] = d[j].at(rev * 2 * tt) * w * w + d[j].at(q * 2 * tt) * (1 - w * w); }
            else for (int j = 0; j < 2; ++j) y[j] = d[j].at(tt - 1);
            for (int j = 0; j < 2; ++j) { lp[j] += a * (y[j] - lp[j]); float z = lp[j] + leak * (y[j] - lp[j]); if (art == 4) for (auto& q : bbd[j]) { q += a * (z - q); z = q; } hp[j] += h * (z - hp[j]); y[j] = z - hp[j]; if (art == 4) y[j] = std::tanh(y[j] * 0.8f) * 1.25f; if (art == 2) y[j] = std::tanh(y[j] * 1.3f) / 1.3f; }
            if (art == 0) { d[0].push(0.5f * (l[i] + r[i]) * g + y[1] * fb); d[1].push(y[0]); } else { d[0].push(l[i] * g + y[0] * fb); d[1].push(r[i] * g + y[1] * fb); }
            const float w = m.to(p[4] * 0.01f, 0.002f); l[i] += y[0] * w; r[i] += y[1] * w;
        }
    }
};
// Hall: 16 verkoppelte Leitungen mit frequenzabhaengigem Abklingen, modulierter Vordiffusion und fruehen Reflexionen. Feder: Dispersionskette vor dem Netz.
struct ReverbBlock : Block
{
    static constexpr int N = 16, NA = 4, NS = 36; using Block::Block; std::vector<float> line[N], ap[2][NA]; int pos[N] {}, len[N] {}, apos[2][NA] {}, was = -1; float lp[N] {}, hpS[2] {}, phase = 0, sp[NS][4] {}, shim = 0; int spos = 0; Line pre; Biquad tone[2][2]; Shifter up; Glide m; bool tail() const override { return true; } bool makesStereo() const override { return true; }
    void prepare() override { for (int i = 0; i < N; ++i) line[i].assign(size_t(sr * 0.125) + 8, 0); static const float am[2][NA] { { 3.1f, 5.3f, 8.9f, 13.7f }, { 3.7f, 6.1f, 9.7f, 12.3f } }; for (int c = 0; c < 2; ++c) for (int i = 0; i < NA; ++i) ap[c][i].assign(size_t(sr * am[c][i] * 0.001), 0); pre.size(int(sr * 0.32)); up.prepare(sr); was = -1; }
    void reset() override { for (auto& x : line) std::fill(x.begin(), x.end(), 0.0f); for (auto& c : ap) for (auto& x : c) std::fill(x.begin(), x.end(), 0.0f); std::fill(lp, lp + N, 0.0f); for (auto& x : sp) std::fill(x, x + 4, 0.0f); for (auto& c : tone) for (auto& b : c) b.reset(); for (auto& c : apos) std::fill(c, c + NA, 0); std::fill(pos, pos + N, 0); hpS[0] = hpS[1] = shim = 0; spos = 0; pre.clear(); up.reset(); }
    GK_PROCESS
    {
        GK_UNUSED; const int art = juce::jlimit(0, 4, int(p[4])); const float T = std::max(0.1f, p[0]), dmp = p[1] * 0.01f, fs = float(sr);
        if (art != was) { static const float scale[] { 0.42f, 1.0f, 0.74f, 0.66f, 1.12f }, ms[N] { 31.3f, 34.9f, 38.3f, 41.9f, 45.1f, 49.7f, 53.3f, 57.1f, 61.7f, 65.3f, 69.7f, 74.1f, 79.3f, 83.9f, 89.1f, 95.3f }; for (int i = 0; i < N; ++i) len[i] = int(fs * ms[i] * scale[art] * 0.001f); if (was >= 0) { reset(); m.v = 0; } was = art; }
        static const float bright[] { 1.0f, 1.0f, 1.7f, 1.0f, 1.4f }; const float fc = std::min(0.45f * fs, 9000 * std::exp2(-5.5f * dmp) * bright[art]), ratio = std::max(0.2f, (art == 3 ? 0.85f : 0.82f) - 0.5f * dmp), h = 1 - std::exp(-6.2832f * p[5] / fs), pd = std::max(1.0f, p[2] * 0.001f * fs), cw = 1 - std::cos(6.2832f * 4000 / fs); float g[N], a[N];
        for (int i = 0; i < N; ++i) { const float L = float(len[i]) / fs; g[i] = std::pow(10.0f, -3 * L / T); const float q = std::pow(10.0f, -3 * L / T * (1 / ratio - 1)), A = 1 - q * q, B = 2 * q * q * cw; a[i] = A < 1e-5f ? 1.0f : std::min(1.0f, (-B + std::sqrt(B * B + 4 * A * B)) / (2 * A)); }   // Tiefpass je Leitung so, dass 4 kHz um "ratio" schneller abklingt
        for (int c2 = 0; c2 < 2; ++c2) { if (art == 3) { tone[c2][0].set(Biquad::HighCut, sr, std::min(4300.0f, fc * 1.7f), 1.1); tone[c2][1].set(Biquad::HighCut, sr, std::min(4600.0f, fc * 1.9f), 0.6); } else tone[c2][0].set(Biquad::HighCut, sr, fc, 0.5); }
        static const float et[2][6] { { 6.1f, 11.3f, 17.9f, 23.3f, 31.7f, 43.1f }, { 7.3f, 13.1f, 16.7f, 26.9f, 34.3f, 40.7f } }, eg[6] { 0.42f, -0.34f, 0.30f, 0.24f, -0.20f, 0.15f }; const float es = art == 0 ? 0.6f : 1.0f, el = art == 0 ? 0.5f : art == 1 || art == 4 ? 0.26f : 0.0f, inc = 6.2832f * 0.6f / fs;
        for (int i = 0; i < n; ++i)
        {
            pre.push(0.5f * (l[i] + r[i]) * in.getNextValue()); float x = pre.at(pd); hpS[0] += h * (x - hpS[0]); x -= hpS[0]; if (art == 4) x += shim * 0.4f; float e[2] {}; if (el > 0) for (int k = 0; k < 6; ++k) { e[0] += eg[k] * pre.at(pd + et[0][k] * es * fs * 0.001f); e[1] += eg[k] * pre.at(pd + et[1][k] * es * fs * 0.001f); }
            if (art == 3) { for (auto& z : sp) { float& s = z[spos]; const float y = s - 0.6f * x; s = x + 0.6f * y; x = y; } spos = (spos + 1) % 3; }        // Dispersion: hohe Toene kommen spaeter an, das typische Federzwitschern
            float q[2] { x, x }; for (int c2 = 0; c2 < 2; ++c2) for (int k = 0; k < NA; ++k) { auto& b = ap[c2][k]; float& s = b[(size_t) apos[c2][k]]; const float y = s - 0.6f * q[c2]; s = q[c2] + 0.6f * y; q[c2] = y; if (++apos[c2][k] >= (int) b.size()) apos[c2][k] = 0; }
            phase += inc; if (phase > 6.2832f) phase -= 6.2832f; const float m0 = 6 + 5 * std::sin(phase), m1 = 6 + 5 * std::cos(phase); float v[N];
            for (int k = 0; k < N; ++k) { const int sz = (int) line[k].size(); float s; if ((k & 3) == 1) { float rp = float(pos[k] - len[k]) + (k & 4 ? m0 : m1); if (rp < 0) rp += float(sz); const int j = int(rp); const float f = rp - float(j); s = line[k][size_t(j % sz)] * (1 - f) + line[k][size_t((j + 1) % sz)] * f; } else { int rp = pos[k] - len[k]; if (rp < 0) rp += sz; s = line[k][(size_t) rp]; } lp[k] += a[k] * (s - lp[k]); v[k] = lp[k] * g[k]; }
            float wl = 0, wr = 0; for (int k = 0; k < N; k += 4) { const float sg = k & 4 ? -1.0f : 1.0f; wl += sg * (v[k] - v[k + 2]); wr += sg * (v[k + 1] - v[k + 3]); } if (art == 4) shim = std::tanh(up.tick(0.35f * (wl + wr), 12));
            for (int s = 1; s < N; s <<= 1) for (int c2 = 0; c2 < N; c2 += s << 1) for (int b = c2; b < c2 + s; ++b) { const float y = v[b], z = v[b + s]; v[b] = y + z; v[b + s] = y - z; }
            for (int k = 0; k < N; ++k) { line[k][(size_t) pos[k]] = v[k] * 0.25f + q[k & 1] * ((k >> 1) & 1 ? -0.3f : 0.3f); if (++pos[k] >= (int) line[k].size()) pos[k] = 0; }
            wl = tone[0][0].tick(wl + el * e[0]); wr = tone[1][0].tick(wr + el * e[1]); if (art == 3) { wl = tone[0][1].tick(wl); wr = tone[1][1].tick(wr); } const float w = m.to(p[3] * 0.01f, 0.002f); l[i] += wl * w; r[i] += wr * w;
        }
    }
};
struct VolumeBlock : Block
{
    using Block::Block; Glide a, b; bool makesStereo() const override { return true; } void prepare() override {} void reset() override {}
    GK_PROCESS { GK_UNUSED; const float v = p[0] * 0.01f, g = v * v, x = p[1] * 0.01f; for (int i = 0; i < n; ++i) { l[i] *= a.to(g * std::min(1.0f, 1 - x), 0.003f); r[i] *= b.to(g * std::min(1.0f, 1 + x), 0.003f); } }
};

struct TalkBlock : Block
{
    using Block::Block; Talk t; bool mono() const override { return true; } void prepare() override { t.prepare(sr, max); } void reset() override { t.reset(); }
    GK_PROCESS { GK_UNUSED; t.process(l, n, p, c.di, c.mic, c.bpm, c.cam); }
};

struct HarmBlock : Block
{
    using Block::Block; Harmony h; bool mono() const override { return true; } void prepare() override { h.prepare(sr); } void reset() override { h.reset(); }
    GK_PROCESS { GK_UNUSED; h.process(l, n, p, c.di); }
};

struct FreezeBlock : Block     // An haelt den Akkord, Aus laesst ihn ausklingen
{
    using Block::Block; Freeze f; bool tail() const override { return true; } void prepare() override { f.prepare(sr); } void reset() override { f.reset(); } void idle(const float* l, const float* r, int n, const Ctx& c) override { f.listen(l, r, n, c.di); }
    GK_PROCESS { GK_UNUSED; f.process(l, r, n, p, c.di, in); }
};

struct SynthBlock : Block      // hoert die rohe Gitarre, deshalb darf er hinter Amp und Box sitzen. Beim Messen des Auto-Pegels gibt es die nicht, dann zaehlt das Signal an dieser Stelle
{
    using Block::Block; SynthGuitar v; std::vector<float> ear; bool tail() const override { return true; } bool makesStereo() const override { return true; } void prepare() override { v.prepare(sr); ear.assign((size_t) max, 0); } void reset() override { v.reset(); }
    GK_PROCESS { GK_UNUSED; const float* s = c.di; if (! s && ! c.after) { for (int i = 0; i < n; ++i) ear[(size_t) i] = 0.5f * (l[i] + r[i]); s = ear.data(); } v.process(l, r, n, p, s, in.getTargetValue() > 0.5f); in.skip(n); }
};

struct SustainBlock : Block    // ergaenzt das Signal an dieser Stelle, hoert Anschlag und Abdaempfen aber an der rohen Gitarre
{
    using Block::Block; Sustainer s; bool tail() const override { return true; } void prepare() override { s.prepare(sr); } void reset() override { s.reset(); }
    GK_PROCESS { GK_UNUSED; s.process(l, r, n, p, c.di, in.getTargetValue() > 0.5f && ! c.after); in.skip(n); }
};

// Pedale.h. Das Glitch-Pedal hoert auch ausgeschaltet zu, damit es beim Tritt sofort das eben Gespielte hat
struct GlitchBlock : Block
{
    using Block::Block; Glitch g; void prepare() override { g.prepare(sr); } void reset() override { g.reset(); } bool alwaysAwake(const float*) const override { return true; } void idle(const float* l, const float* r, int n, const Ctx&) override { g.listen(l, r, n); }
    GK_PROCESS { GK_UNUSED; g.process(l, st ? r : nullptr, n, p, c); }
};
struct SliceBlock : Block { using Block::Block; Slicer s; bool makesStereo() const override { return true; } void prepare() override { s.sr = sr; } void reset() override { s.reset(); } GK_PROCESS { GK_UNUSED; s.process(l, r, n, p, c); } };
struct KillBlock : Block { using Block::Block; Killer k; void prepare() override { k.sr = sr; } void reset() override { k.reset(); } GK_PROCESS { GK_UNUSED; k.process(l, st ? r : nullptr, n, p, c); } };
struct FiltBlock : Block { using Block::Block; FilterSteps f; void prepare() override { f.sr = sr; } void reset() override { f.reset(); } GK_PROCESS { GK_UNUSED; f.process(l, st ? r : nullptr, n, p, c); } };
struct SwellBlock : Block { using Block::Block; Swell s; void prepare() override { s.sr = sr; } void reset() override { s.reset(); } GK_PROCESS { GK_UNUSED; s.process(l, st ? r : nullptr, n, p, c.di); } };
struct CrushBlock : Block { using Block::Block; Crusher k; void prepare() override { k.sr = sr; } void reset() override { k.reset(); } GK_PROCESS { GK_UNUSED; k.process(l, st ? r : nullptr, n, p); } };
struct TapeBlock : Block { using Block::Block; Cassette t; void prepare() override { t.prepare(sr); } void reset() override { t.reset(); } GK_PROCESS { GK_UNUSED; t.process(l, st ? r : nullptr, n, p); } };
struct CloudBlock : Block { using Block::Block; Cloud k; bool tail() const override { return true; } bool makesStereo() const override { return true; } void prepare() override { k.prepare(sr); } void reset() override { k.reset(); } GK_PROCESS { GK_UNUSED; k.process(l, r, n, p, in); } };

struct MatchBlock : Block      // hoert auf Wunsch den eigenen Klang mit, abgegriffen vor dem EQ
{
    using Block::Block; ToneProfile prof; ToneEq eq; float seen[5] {}, makeup = 0; bool fresh = true; Glide v; std::vector<float> tap; std::atomic<int> put { 0 }, got { 0 }; std::atomic<bool> listen { false };
    void prepare() override { eq.prepare(sr); fresh = true; tap.assign((size_t) juce::nextPowerOfTwo(int(sr)), 0); put = got = 0; prof = {}; error.clear(); if (file == juce::File()) return; if (! file.existsAsFile()) { error = T("Klangprofil fehlt: ") + file.getFileName(); return; } prof = ToneProfile::load(file); if (! prof.valid) error = T("Klangprofil nicht lesbar: ") + file.getFileName(); }
    void reset() override { eq.reset(); }
    static ToneProfile::Shape shape(const float* p) { return { p[0] * 0.01f, p[1], p[2], p[3], p[4] }; }
    GK_PROCESS
    {
        GK_UNUSED; if (listen) { const int mask = (int) tap.size() - 1; int w = put; const int room = (int) tap.size() - (w - got); for (int i = 0; i < std::min(n, room); ++i) tap[size_t(w++ & mask)] = st ? 0.5f * (l[i] + r[i]) : l[i]; put = w; }
        if (! prof.valid) return; if (fresh || ! std::equal(p, p + 5, seen)) { fresh = false; std::copy(p, p + 5, seen); Tone c; prof.curve(shape(p), c); eq.aim(c); makeup = db(prof.makeup(c)); }
        eq.run(l, st ? r : nullptr, n); for (int i = 0; i < n; ++i) { const float a = v.to(makeup, 0.002f); l[i] *= a; if (st) r[i] *= a; }
    }
    int drain(float* d, int n) { const int g = got, m = std::min(n, put - g); for (int i = 0; i < m; ++i) d[i] = tap[size_t((g + i) & ((int) tap.size() - 1))]; got = g + m; return m; }      // Nachrichten-Thread
};

inline std::shared_ptr<Block> makeBlock(int t, const juce::File& f, bool eco, double sr, int max, const juce::File& f2 = {})
{
    std::shared_ptr<Block> b;
    switch (t)
    {
        case TGate: b = std::make_shared<GateBlock>(t); break; case TComp: b = std::make_shared<CompBlock>(t); break; case TBoost: b = std::make_shared<BoostBlock>(t); break; case TDrive: b = std::make_shared<DriveBlock>(t); break;
        case TDist: b = std::make_shared<DistBlock>(t); break; case TFuzz: b = std::make_shared<FuzzBlock>(t); break; case TTube: b = std::make_shared<TubeBlock>(t); break; case TNam: b = std::make_shared<NamBlock>(t); break;
        case TCab: b = std::make_shared<CabBlock>(t); break; case TEq: b = std::make_shared<EqBlock>(t); break; case TGraphic: b = std::make_shared<GraphicBlock>(t); break; case TWah: b = std::make_shared<WahBlock>(t); break;
        case TChorus: b = std::make_shared<ChorusBlock>(t); break; case TFlanger: b = std::make_shared<FlangerBlock>(t); break; case TPhaser: b = std::make_shared<PhaserBlock>(t); break; case TTrem: b = std::make_shared<TremBlock>(t); break;
        case TRotary: b = std::make_shared<RotaryBlock>(t); break; case TPitch: b = std::make_shared<PitchBlock>(t); break; case TRing: b = std::make_shared<RingBlock>(t); break; case TDelay: b = std::make_shared<DelayBlock>(t); break;
        case TReverb: b = std::make_shared<ReverbBlock>(t); break; case TVolume: b = std::make_shared<VolumeBlock>(t); break; case TTalk: b = std::make_shared<TalkBlock>(t); break; case THarm: b = std::make_shared<HarmBlock>(t); break; case TFreeze: b = std::make_shared<FreezeBlock>(t); break; case TMatch: b = std::make_shared<MatchBlock>(t); break; case TPoly: b = std::make_shared<PolyBlock>(t); break; case TSynth: b = std::make_shared<SynthBlock>(t); break;
        case TSustain: b = std::make_shared<SustainBlock>(t); break; case TGlitch: b = std::make_shared<GlitchBlock>(t); break; case TSlice: b = std::make_shared<SliceBlock>(t); break; case TKill: b = std::make_shared<KillBlock>(t); break; case TFilt: b = std::make_shared<FiltBlock>(t); break; case TSwell: b = std::make_shared<SwellBlock>(t); break; case TCrush: b = std::make_shared<CrushBlock>(t); break; case TTape: b = std::make_shared<TapeBlock>(t); break; case TCloud: b = std::make_shared<CloudBlock>(t); break;
        default: return nullptr;
    }
    b->file = f; b->file2 = f2; b->eco = eco; b->setup(sr, max); return b;
}
} // namespace gk
