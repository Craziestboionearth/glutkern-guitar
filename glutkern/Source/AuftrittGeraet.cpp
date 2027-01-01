// Steckt das Geraet fest im Mac? Eigene Datei, weil sich die Systemnamen mit JUCE beissen.
#include <CoreAudio/CoreAudio.h>
#include <juce_core/juce_core.h>
#include <vector>

namespace auftritt
{
bool builtIn(const juce::String& name, bool input)
{
    if (name.isEmpty()) return false; AudioObjectPropertyAddress a { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain }; UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, nullptr, &size) != noErr) return false; std::vector<AudioDeviceID> ids(size / sizeof(AudioDeviceID)); if (ids.empty() || AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, nullptr, &size, ids.data()) != noErr) return false;
    for (auto id : ids)
    {
        AudioObjectPropertyAddress q { kAudioDevicePropertyStreams, input ? kAudioObjectPropertyScopeInput : kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMain }; UInt32 n = 0; if (AudioObjectGetPropertyDataSize(id, &q, 0, nullptr, &n) != noErr || n == 0) continue;
        q = { kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain }; CFStringRef s = nullptr; n = sizeof(s); if (AudioObjectGetPropertyData(id, &q, 0, nullptr, &n, &s) != noErr || s == nullptr) continue;
        const auto is = juce::String::fromCFString(s); CFRelease(s); if (is.trim() != name.trim()) continue; UInt32 kind = 0; n = sizeof(kind); q.mSelector = kAudioDevicePropertyTransportType; return AudioObjectGetPropertyData(id, &q, 0, nullptr, &n, &kind) == noErr && kind == kAudioDeviceTransportTypeBuiltIn;
    }
    return false;
}
}
