// Seite „Auftritts-Check“: oben das Urteil, darunter je Bereich eine Zeile. Was geprueft wird, steht in Auftritt.h.
#pragma once
#include "PluginEditor.h"
#include "Auftritt.h"

namespace ui
{
struct CheckPage : juce::Component
{
    explicit CheckPage(GlutkernProcessor&); ~CheckPage() override; void open(); void start(); void tick(); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override; void visibilityChanged() override;
    enum Row { Interface, Feet, Deck, Set, Level, NumRows };
    void test(bool); bool testing() const { return testOn; } void press(const juce::String& device, const midi::Last&); void key(const juce::String& command); void listenAgain(); void judge(); void arrange();
    struct Press { juce::String device, name, what; int kind = 0, num = 0, chan = 0, count = 0; bool deck = false; }; juce::String shown(const Press&) const;

    GlutkernProcessor& p; auftritt::Line lines[NumRows], total; std::function<auftritt::Device()> source; std::function<void()> openMidi, openSets; std::vector<Press> presses; auftritt::Meter meter;      // source: fuer Tests austauschbar
    Btn close { "Schliessen", Btn::Cross }, again { U8("Noch mal prüfen") }, audio { "Audio-Einstellungen" }, feet { U8("Jetzt drücken") }, maps { "MIDI-Belegung" }, deck { U8("Jetzt drücken") }, sets { U8("Setlist öffnen") }, level { "Noch mal messen" };
private:
    struct Job { std::atomic<bool> stop { false }, done { false }; auftritt::Scan r; }; std::shared_ptr<Job> job;
    struct Body : juce::Component { explicit Body(CheckPage& c) : page(c) {} void paint(juce::Graphics& g) override { page.paintRows(g); } CheckPage& page; } body { *this }; juce::Viewport view; void paintRows(juce::Graphics&);
    struct Shape { float y = 0, h = 0; juce::TextLayout text; } shape[NumRows]; juce::Rectangle<float> bars() const;
    auftritt::Ear ear; bool testOn = false; juce::uint32 testAt = 0, aliveAt = 0, alive = 0; int count = 0, firstDropouts = 0; bool haveDropouts = false; auftritt::Device dev; auftritt::Line scanned, loud; juce::String seen; float inL = 0, outL = 0; juce::ThreadPool pool { 1 };
};
}
