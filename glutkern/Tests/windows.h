// Was die Tests auf dem Mac vom System bekommen, fuer Windows nachgebaut. Ohne windows.h, weil sich dessen Namen mit JUCE beissen.
#pragma once
#ifdef _WIN32
#include <cstdint>
#include <new>
extern "C" { typedef void (malloc_logger_t)(uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t); extern malloc_logger_t* malloc_logger; }      // zaehlt hier new und delete, nicht malloc aus C
using pthread_t = void*; pthread_t pthread_self(); inline bool pthread_equal(pthread_t a, pthread_t b) { return a == b; }
#endif
namespace pruef
{
double prozessZeit(); double threadZeit();                  // Rechenzeit in Sekunden
void wache(int sekunden);                                   // nur Windows: haengt das Programm so lange, steht in der Ausgabe, wo jeder Thread gerade ist
inline void weg(const juce::File& f) { for (int i = 0; i < 1000 && ! f.deleteFile(); ++i) juce::Thread::sleep(10); }      // Windows loescht nichts, was der Hintergrund gerade liest
size_t belegt();                                            // Speicher des Programms
void sperre(const juce::File& ordner, bool zu);             // Ordner, in den niemand schreiben darf
bool allesErlaubt();                                        // als root oder Administrator greift die Sperre nicht
}
