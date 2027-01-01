// Fernbedienung per Handy-Browser: verbindet den kleinen Webserver mit Presets, Szenen, Setlists und Looper. Aus, bis man sie einschaltet.
#pragma once
#include "HandyServer.h"

class GlutkernProcessor;
class Handy
{
public:
    explicit Handy(GlutkernProcessor&);
    void start();                                    // aus prepareToPlay: laeuft nur an, wenn eingeschaltet
    void stop() { server.stop(); }
    void tick();                                     // Nachrichten-Thread, alle 10 ms
    static bool enabled(); void enable(bool);
    void takeOver();                                 // holt die Fernbedienung in dieses Fenster
    juce::String url(const juce::String& address) const { return "http://" + address + ":" + juce::String(port); }
    HandyServer server; int port = HandyServer::defaultPort;

private:
    static juce::String key(); juce::String snapshot() const; juce::String presetList() const; juce::String setLists() const; void playSet(const juce::var&); bool loopCommand(const juce::var&); void act(const juce::var&);
    GlutkernProcessor& p; int count = 0; juce::uint32 seen = 0, seenAt = 0;
};
