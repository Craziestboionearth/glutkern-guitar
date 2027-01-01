// Dateien so anfassen, wie JUCE es nicht kann: gesperrt anlegen, an eine Stelle schreiben, umbenennen ohne zu ueberschreiben. Fehler sind errno-Werte, auch unter Windows.
#pragma once
#include <juce_core/juce_core.h>

namespace platte
{
int neu(const juce::File&, int& fehler);                                   // legt an und sperrt fuer andere Schreiber. -1, wenn es die Datei schon gibt
juce::int64 schreib(int fd, const void*, size_t, juce::int64 stelle, int& fehler);      // liefert, was ankam
bool kuerzen(int fd, juce::int64 laenge); void sichern(int fd); void zu(int fd);
bool gesperrt(const juce::File&);                                          // schreibt gerade jemand mit neu() daran, auch ein anderes Programm?
int umbenennen(const juce::File& von, const juce::File& nach);             // 0 oder Fehler. Ueberschreibt nie: EEXIST
bool selbesLaufwerk(const juce::File&, const juce::File&);
}
namespace krypto
{
void zufall(void*, size_t);                                                // vom System, nicht aus juce::Random: das waere erratbar
void sha256(const void*, size_t, juce::uint8 (&)[32]);
}
