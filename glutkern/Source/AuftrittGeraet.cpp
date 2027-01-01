// Steckt das Geraet fest im Rechner? Eigene Datei, weil sich die Systemnamen mit JUCE beissen.
#include <juce_core/juce_core.h>
#include <vector>
#ifdef _WIN32
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <initguid.h>
 #include <windows.h>
 #include <mmdeviceapi.h>
 #include <propsys.h>
 #include <functiondiscoverykeys_devpkey.h>
 #include <wrl/client.h>
 #pragma comment(lib, "ole32.lib")

namespace auftritt
{
// Eingebaute Soundchips haengen an HD Audio oder einem Bus von Intel, Interfaces an USB. ASIO-Treiber stehen nicht in dieser Liste und gelten nie als eingebaut.
bool builtIn(const juce::String& name, bool input)
{
    using Microsoft::WRL::ComPtr; if (name.isEmpty()) return false; ComPtr<IMMDeviceEnumerator> all; ComPtr<IMMDeviceCollection> list; UINT n = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all))) || FAILED(all->EnumAudioEndpoints(input ? eCapture : eRender, DEVICE_STATE_ACTIVE, &list)) || FAILED(list->GetCount(&n))) return false;
    for (UINT i = 0; i < n; ++i)
    {
        ComPtr<IMMDevice> d; ComPtr<IPropertyStore> s; if (FAILED(list->Item(i, &d)) || FAILED(d->OpenPropertyStore(STGM_READ, &s))) continue;
        const auto get = [&](const PROPERTYKEY& k) { PROPVARIANT v; PropVariantInit(&v); juce::String t; if (SUCCEEDED(s->GetValue(k, &v)) && v.vt == VT_LPWSTR && v.pwszVal != nullptr) t = v.pwszVal; PropVariantClear(&v); return t; };
        if (get(PKEY_Device_FriendlyName).trim() != name.trim()) continue; const auto bus = get(PKEY_Device_EnumeratorName); return bus.startsWithIgnoreCase("HDAUDIO") || bus.startsWithIgnoreCase("INTELAUDIO") || bus.startsWithIgnoreCase("SOUNDWIRE");
    }
    return false;
}
}
#else
#include <CoreAudio/CoreAudio.h>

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
#endif
