// Die Talkbox mit dem eigenen Mund spielen: die Kamera sieht, wie weit und wie breit er offen ist. Nur in der App.
// Die Bilder werden nur im Speicher ausgewertet, nie gesichert und nie verschickt. Die Kamera laeuft, solange im geladenen Sound eine Talkbox auf „Kamera“ steht.
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <vector>
#include "Kamera.h"
#include "MundForm.h"

namespace mund
{
// Glaettet Zittern weg und rechnet bei schneller Bewegung ein Stueck voraus, weil das Kamerabild schon alt ist, wenn es ankommt
struct Ruhig
{
    float x = 0, v = 0, last = 0; bool live = false; void reset() { live = false; v = 0; }
    float step(float in, float dt, float lead);
};
struct Anlage { float shut = 0.11f, open = 0.42f, round = 0.52f, rest = 0.80f, spread = 1.0f; bool own = false; juce::String text() const; static Anlage from(const juce::String&); void map(float h, float w, float& o, float& wd) const; };      // Mund, gemessen am Augenabstand

class Auge : private kamera::Empfaenger
{
public:
    Auge(); ~Auge() override;
    enum Problem { None, NoCamera, Denied, Restricted, CameraLost, Unable };
    enum Step { Idle, Shut, Aa, Ii, Uu, Done, Failed };
    // Nachrichten-Thread
    void want(bool); void tick(); void reread(); void choose(const juce::String& id); void learn(); void forget(); void lend(bool shared);      // lend: die Video-Seite hat die Kamera und gibt ihre Bilder weiter
    bool running() const { return on; } Problem problem() const { return trouble; } bool asking() const { return waiting; } Step step() const { return at; } bool learned() const { return fit.own; } float left() const;      // left: wie viel vom Anlernschritt noch kommt, 1 bis 0
    bool hasFace() const { return form.seen; } float delay() const { return ms; } int pictures() const { return serial; } juce::Image picture(std::vector<juce::Point<float>>& lips) const; std::vector<kamera::Geraet> cameras() const;
    kamera::Empfaenger& guest() { return *this; }
    gk::MouthCam form; std::function<juce::int64()> clock;
private:
    void start(); void stop(); void bild(kamera::Bild, int64_t ns) override; void verloren(const std::string&) override; void finish();
    std::unique_ptr<kamera::Kamera> cam; std::unique_ptr<kamera::Gesicht> face; bool on = false; int ticks = 0; std::atomic<bool> shared { false }; std::atomic<Step> at { Idle }; std::atomic<juce::int64> since { 0 }; float got[5][2] {};
    std::atomic<bool> waiting { false }, gone { false }; std::atomic<Problem> trouble { None }; std::atomic<float> ms { 0 }; std::atomic<int> serial { 0 };
    mutable std::mutex m; Anlage fit; juce::Image preview; std::vector<juce::Point<float>> lip; std::vector<std::pair<float, float>> heard;      // m schuetzt diese Zeile
    juce::int64 lastNsSeen() const { return seenAt; } std::atomic<juce::int64> seenAt { 0 }; std::mutex eye; Ruhig a, b; juce::int64 lastNs = 0, faceNs = 0;      // nur Kamera-Thread, eye gegen ein zweites Bild beim Wechsel der Quelle
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
};
}
