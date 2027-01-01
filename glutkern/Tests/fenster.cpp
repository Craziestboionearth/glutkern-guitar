// Bild des eigenen Testfensters samt eingebetteter Ansicht. Eigene Datei, weil sich die Systemnamen mit JUCE beissen.
#include <ApplicationServices/ApplicationServices.h>
#include <ImageIO/ImageIO.h>
#include <dlfcn.h>
#include <unistd.h>
bool fensterbild(const char* ziel)
{
    using Make = CGImageRef (*)(CGRect, uint32_t, uint32_t, uint32_t); const auto make = (Make) dlsym(RTLD_DEFAULT, "CGWindowListCreateImage"); if (! make) return false; uint32_t id = 0; double most = 0;
    if (auto all = CGWindowListCopyWindowInfo(kCGWindowListOptionAll, kCGNullWindowID)) { for (CFIndex i = 0; i < CFArrayGetCount(all); ++i) { auto d = (CFDictionaryRef) CFArrayGetValueAtIndex(all, i); int pid = 0, n = 0; CGRect r {}; CFNumberGetValue((CFNumberRef) CFDictionaryGetValue(d, kCGWindowOwnerPID), kCFNumberIntType, &pid); if (pid != getpid()) continue; CFNumberGetValue((CFNumberRef) CFDictionaryGetValue(d, kCGWindowNumber), kCFNumberIntType, &n); CGRectMakeWithDictionaryRepresentation((CFDictionaryRef) CFDictionaryGetValue(d, kCGWindowBounds), &r); if (r.size.width * r.size.height > most) { most = r.size.width * r.size.height; id = (uint32_t) n; } } CFRelease(all); }
    if (! id) return false; auto im = make(CGRectNull, kCGWindowListOptionIncludingWindow, id, kCGWindowImageBoundsIgnoreFraming); if (! im) return false; auto p = CFStringCreateWithCString(nullptr, ziel, kCFStringEncodingUTF8); auto u = CFURLCreateWithFileSystemPath(nullptr, p, kCFURLPOSIXPathStyle, false); auto o = CGImageDestinationCreateWithURL(u, CFSTR("public.png"), 1, nullptr); bool ok = false; if (o) { CGImageDestinationAddImage(o, im, nullptr); ok = CGImageDestinationFinalize(o); CFRelease(o); } CFRelease(u); CFRelease(p); CGImageRelease(im); return ok;
}
