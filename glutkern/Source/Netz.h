// Duenne Schicht ueber den Systemaufrufen fuers Netz, damit Mac und Windows denselben Code benutzen. Eigene Datei, weil sich die Systemnamen mit JUCE beissen.
// Ein Anschluss ist ein int, -1 heisst: geht nicht. Adressen sind IPv4 als Zahl, 127.0.0.1 ist 0x7f000001.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace netz
{
int lauschen(int port);                                     // auf allen Adressen. -1: ein anderes Programm hat den Anschluss
int annehmen(int s, int ms, uint32_t& von);                 // wartet hoechstens ms
int lokal(int port);                                        // Verbindung zu diesem Rechner
bool lesbar(int s, int ms, bool& kaputt);
int lesen(int s, char* ziel, int platz);                    // 0 oder weniger: Verbindung ist zu Ende
bool senden(int s, const std::string&);
void trennen(int s); void schliessen(int s);                // trennen weckt auch einen wartenden Thread, schliessen gibt den Anschluss frei
bool ruhig(int s);                                          // eine abgerissene Verbindung beendet sonst auf dem Mac das ganze Programm (SIGPIPE)
void abreissen(int s);                                     // fuer Tests: beim Schliessen hart beenden, wie ein gezogenes Kabel
void sendezeit(int s, int ms);                              // so lange darf ein Schreibversuch haengen
std::string text(uint32_t adresse); bool privat(uint32_t); inline bool hier(uint32_t a) { return a >> 24 == 127; }
std::vector<std::string> adressen();                        // dieses Rechners im Heimnetz, die wahrscheinlichste zuerst
}
