// Live-Ansicht fuer die Buehne: Preset, Szene und Tuner so gross, dass man sie aus zwei Metern liest. Liegt ueber dem ganzen Plugin-Fenster oder als Vollbild auf dem Bildschirm.
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct LiveSong { juce::String title, part, next, notes; int at = -1, count = 0; };     // title leer: Name des Presets. part: Abschnitt im Song, etwa Solo. at zaehlt ab 0, -1 = ohne Platz

struct LiveView : juce::Component
{
    explicit LiveView(GlutkernProcessor&); ~LiveView() override;
    void paint(juce::Graphics&) override; void resized() override; void tick(); bool keyPressed(const juce::KeyPress&) override;
    void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override;

    std::function<bool(LiveSong&)> song;        // Anschluss fuer Setlists. Leer oder false: Reihenfolge der Bank
    std::function<bool(int)> step;              // -1 / +1. Leer oder false: Preset zurueck / vor
    std::function<void()> screen;               // zwischen Vollbild und Fenster wechseln
    void look(bool fullScreen); void go(int d); LiveSong bankSong() const; juce::Rectangle<float> pad(int) const; int padAt(juce::Point<float>) const; bool loopOn() const;

    struct Fit { float h = 0; juce::StringArray lines; }; static Fit fit(const juce::String&, float w, float h, int maxLines = 2);     // groesste Schrift, die in die Flaeche passt, notfalls zweizeilig
    void lines(juce::Graphics&, const Fit&, juce::Rectangle<float>, juce::Colour, juce::Justification) const; void scale(juce::Graphics&, juce::Rectangle<float>, bool has, bool ok) const; void tunerSmall(juce::Graphics&) const; void tunerBig(juce::Graphics&) const; void tunerStrings(juce::Graphics&) const; int stringsAt = -1; void looperRow(juce::Graphics&) const;

    GlutkernProcessor& p; Btn leave { "Schliessen", Btn::Cross }, size { "Vollbild" }; juce::Rectangle<float> top, name, back, forth, scene, pads, loop, tune; float u = 1; bool tuning = false, looping = false, saver = true;
    LiveSong now; gk::Tuner::Reading note; float needle = 0; int lastNote = -1, same = 0, gone = 0, count = 0, loopX = -1; juce::String key, songKey;
};

// Rahmenloses Fenster ueber den ganzen Bildschirm, auch aus einem Plugin heraus
struct LiveWindow : juce::Component
{
    LiveWindow(LiveView&, juce::Rectangle<int> near); ~LiveWindow() override; void resized() override { view.setBounds(getLocalBounds()); } void userTriedToCloseWindow() override { view.p.showLive = false; } void focusGained(FocusChangeType) override { view.grabKeyboardFocus(); }
    LiveView& view;
};
} // namespace ui
