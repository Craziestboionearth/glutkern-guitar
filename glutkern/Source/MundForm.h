// Wie der Mund vor der Kamera gerade steht. Der Kamera-Thread schreibt, der Audio-Thread liest. Wird aus Talkbox.h und Mund.h eingebunden.
#pragma once
#include <atomic>

namespace gk
{
struct MouthCam { std::atomic<float> open { 0 }, wide { 0.5f }; std::atomic<bool> seen { false }; };     // open: 0 Lippen zu, 1 weit offen. wide: 0 gespitzt, 1 breit. seen: ein Gesicht ist da
}
