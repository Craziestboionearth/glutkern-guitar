// Liest ein fertiges Video wieder ein, so wie es ein Abspielprogramm tut. Fuer Tests/video.h
#pragma once
#include <string>
#include <vector>
struct Gelesen { bool ok = false; std::string fehler; int w = 0, h = 0; double dauer = 0, rate = 0; std::vector<std::pair<double, float>> bilder; std::vector<float> ton; double tonAb = 0; std::string codec; };      // bilder: Zeit und Helligkeit 0..1. ton: links, 48 kHz
Gelesen videoLesen(const std::string& pfad);
