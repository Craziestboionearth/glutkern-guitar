// Ablage der TONE3000-Anmeldung im Schluesselbund des Macs. Eigene Datei, weil sich die Systemnamen mit JUCE beissen.
#include <Security/Security.h>
#include "Tone3000.h"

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
