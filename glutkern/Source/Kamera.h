// Kamera und Videodatei ueber AVFoundation. Ohne JUCE, weil sich die Systemnamen beissen. Kamera.mm steckt nur in der App und in den Tests:
// im Plugin fehlt es ganz, dort liefert kamera::system() nullptr.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace kamera
{
// Ein Kamerabild (CVPixelBuffer, BGRA), gibt sich selbst wieder frei. Ohne Aufrufe in Kamera.mm, sonst liesse sich das Plugin nicht linken
struct Bild { std::shared_ptr<void> p; int w = 0, h = 0; explicit operator bool() const { return p != nullptr; } void* get() const { return p.get(); } int width() const { return w; } int height() const { return h; } };
Bild machBild(int w, int h, const std::function<void(uint8_t* bgra, int stride)>& fill);      // fuer Tests, nur in Kamera.mm
struct Geraet { std::string id, name; };
struct Empfaenger { virtual ~Empfaenger() = default; virtual void bild(Bild, int64_t hostNs) = 0; virtual void verloren(const std::string& grund) = 0; };      // kommt vom Kamera-Thread
struct Kamera { virtual ~Kamera() = default; };      // laeuft, solange es das Objekt gibt; danach kommt kein Bild mehr

// Schreibt H.264 und AAC. Alle Aufrufe aus einem Thread. Zeiten ab Beginn der Aufnahme.
struct Datei
{
    static constexpr int Rate = 48000;
    virtual ~Datei() = default; virtual bool bereit(bool ton) = 0; virtual bool video(const Bild&, int64_t ns) = 0; virtual bool ton(const float* lr, int frames, int64_t at) = 0;
    virtual bool fertig(int64_t endeNs) = 0; virtual bool kaputt() const = 0; virtual std::string fehler() const = 0;
};
enum class Freigabe { Offen, Ja, Nein, Gesperrt };      // Gesperrt: vom Geraeteverwalter oder der Bildschirmzeit
// Ein Mund im Bild. hoch und breit gemessen am Augenabstand, also unabhaengig davon, wie nah man sitzt. lippen: Umriss im Bild, 0 bis 1, von oben links
struct Mundform { float hoch = 0, breit = 0; std::vector<std::pair<float, float>> lippen; };
struct Gesicht { virtual ~Gesicht() = default; virtual bool sieh(const Bild&, Mundform&) = 0; };      // false: kein Gesicht. Immer aus demselben Thread
struct System
{
    virtual std::unique_ptr<Gesicht> gesicht() { return nullptr; } virtual std::unique_ptr<Kamera> schnell(const std::string& id, Empfaenger& e) { return oeffnen(id, e); }      // schnell: so viele Bilder je Sekunde wie moeglich, dafuer kleiner
    virtual ~System() = default; virtual Freigabe freigabe() = 0; virtual void fragen(std::function<void()> danach) = 0; virtual void einstellungen() = 0;
    virtual std::vector<Geraet> geraete() = 0; virtual std::unique_ptr<Kamera> oeffnen(const std::string& id, Empfaenger&) = 0;      // leere id: Vorgabe des Systems. nullptr: keine Kamera da
    virtual std::unique_ptr<Datei> datei(const std::string& pfad, int w, int h, std::string& fehler) = 0;
    virtual bool verkleinern(const Bild&, uint8_t* bgra, int w, int h, int stride) = 0;              // fuer die Vorschau
    virtual double wandler(const std::string& audiogeraet, bool eingang) = 0;                         // Laufzeit im Geraet hinter bzw. vor dem Puffer, in Sekunden
};
System*& system();
}
