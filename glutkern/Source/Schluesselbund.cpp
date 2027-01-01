// Ablage der TONE3000-Anmeldung: auf dem Mac im Schluesselbund, unter Windows als Datei, die nur dieses Benutzerkonto entschluesseln kann (DPAPI). Eigene Datei, weil sich die Systemnamen mit JUCE beissen.
#include "Tone3000.h"
#ifdef _WIN32
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <dpapi.h>
 #pragma comment(lib, "crypt32.lib")

namespace t3k
{
static juce::File place(const char* service) { return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Glutkern").getChildFile(juce::String(service) + ".bin"); }
static bool turn(const juce::MemoryBlock& in, juce::MemoryBlock& out, bool lock)
{
    DATA_BLOB a { (DWORD) in.getSize(), (BYTE*) in.getData() }, b {}; if (! (lock ? CryptProtectData(&a, L"Glutkern", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &b) : CryptUnprotectData(&a, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &b))) return false;
    out.replaceAll(b.pbData, b.cbData); SecureZeroMemory(b.pbData, b.cbData); LocalFree(b.pbData); return true;
}
juce::String Keychain::load() { juce::MemoryBlock d, t; const auto f = place(service); return f.existsAsFile() && f.loadFileAsData(d) && turn(d, t, false) ? juce::String::fromUTF8((const char*) t.getData(), (int) t.getSize()) : juce::String(); }
bool Keychain::save(const juce::String& text) { juce::MemoryBlock d; const auto f = place(service); return turn({ text.toRawUTF8(), text.getNumBytesAsUTF8() }, d, true) && f.getParentDirectory().createDirectory() && f.replaceWithData(d.getData(), d.getSize()); }
void Keychain::remove() { place(service).deleteFile(); }
} // namespace t3k
#else
#include <Security/Security.h>

namespace t3k
{
namespace
{
struct Ref { CFTypeRef r; explicit Ref(CFTypeRef x) : r(x) {} ~Ref() { if (r) CFRelease(r); } Ref(const Ref&) = delete; Ref& operator=(const Ref&) = delete; };
CFMutableDictionaryRef dict() { return CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks); }
CFMutableDictionaryRef query(const char* service) { auto q = dict(); const Ref s(CFStringCreateWithCString(nullptr, service, kCFStringEncodingUTF8)); CFDictionarySetValue(q, kSecClass, kSecClassGenericPassword); CFDictionarySetValue(q, kSecAttrService, s.r); CFDictionarySetValue(q, kSecAttrAccount, CFSTR("Anmeldung")); return q; }
}
juce::String Keychain::load()
{
    auto q = query(service); const Ref hold(q); CFDictionarySetValue(q, kSecReturnData, kCFBooleanTrue); CFDictionarySetValue(q, kSecMatchLimit, kSecMatchLimitOne); CFTypeRef out = nullptr; if (SecItemCopyMatching(q, &out) != errSecSuccess || ! out) return {};
    const Ref o(out); const auto d = (CFDataRef) out; return juce::String::fromUTF8((const char*) CFDataGetBytePtr(d), (int) CFDataGetLength(d));
}
bool Keychain::save(const juce::String& text)
{
    auto q = query(service); const Ref hold(q); const Ref data(CFDataCreate(nullptr, (const UInt8*) text.toRawUTF8(), (CFIndex) text.getNumBytesAsUTF8())); auto u = dict(); const Ref hold2(u); CFDictionarySetValue(u, kSecValueData, data.r); auto e = SecItemUpdate(q, u);
    if (e == errSecItemNotFound) { CFDictionarySetValue(q, kSecValueData, data.r); e = SecItemAdd(q, nullptr); } return e == errSecSuccess;
}
void Keychain::remove() { auto q = query(service); const Ref hold(q); SecItemDelete(q); }
} // namespace t3k
#endif
