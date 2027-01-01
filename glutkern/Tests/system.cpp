// Systemnahe Helfer der Tests, siehe windows.h
#include <juce_core/juce_core.h>
#include "windows.h"
#ifdef _WIN32
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <psapi.h>
 #include <intrin.h>
 #include <cstdlib>
 #include "../Source/Kamera.h"
 #include "videolesen.h"
malloc_logger_t* malloc_logger = nullptr;
pthread_t pthread_self() { return (void*) (uintptr_t) GetCurrentThreadId(); }
static void* hole(size_t n) { if (auto* f = malloc_logger) f(2, 0, n, 0, 0, 0); if (auto* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
static void gib(void* p) noexcept { if (p == nullptr) return; if (auto* f = malloc_logger) f(4, 0, (uintptr_t) p, 0, 0, 0); std::free(p); }
void* operator new(size_t n) { return hole(n); } void* operator new[](size_t n) { return hole(n); }
void operator delete(void* p) noexcept { gib(p); } void operator delete[](void* p) noexcept { gib(p); } void operator delete(void* p, size_t) noexcept { gib(p); } void operator delete[](void* p, size_t) noexcept { gib(p); }
// Kamera und Video gibt es unter Windows noch nicht
kamera::Bild kamera::machBild(int, int, const std::function<void(uint8_t*, int)>&) { return {}; }
Gelesen videoLesen(const std::string&) { return {}; }
bool fensterbild(const char*) { return false; }
namespace pruef
{
static double sekunden(const FILETIME& k, const FILETIME& u) { const auto z = [](const FILETIME& f) { return double((uint64_t) f.dwHighDateTime << 32 | f.dwLowDateTime) * 1e-7; }; return z(k) + z(u); }
double prozessZeit() { FILETIME a, b, k, u; GetProcessTimes(GetCurrentProcess(), &a, &b, &k, &u); return sekunden(k, u); }
static uint64_t takte() { ULONG64 c = 0; QueryThreadCycleTime(GetCurrentThread(), &c); return c; }
// GetThreadTimes zaehlt nur in Schritten von 15 ms, fuer einzelne Bloecke zu grob. Die Takte laufen mit dem Zeitstempelzaehler, der hier einmal geeicht wird.
static double proTakt() { LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); const auto t = __rdtsc(); do QueryPerformanceCounter(&b); while (b.QuadPart - a.QuadPart < f.QuadPart / 20); return double(b.QuadPart - a.QuadPart) / double(f.QuadPart) / double(__rdtsc() - t); }
double threadZeit() { static const double d = proTakt(); return double(takte()) * d; }
size_t belegt() { PROCESS_MEMORY_COUNTERS_EX m {}; m.cb = sizeof(m); K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &m, sizeof(m)); return m.PrivateUsage; }
void sperre(const juce::File& d, bool zu) { juce::ChildProcess c; if (c.start(juce::StringArray { "icacls", d.getFullPathName(), zu ? "/deny" : "/remove:d", zu ? "*S-1-1-0:(OI)(CI)(WD,AD)" : "*S-1-1-0" })) c.waitForProcessToFinish(10000); }
bool allesErlaubt() { return false; }
}
#else
 #include <ctime>
 #include <malloc/malloc.h>
 #include <sys/stat.h>
 #include <unistd.h>
namespace pruef
{
static double zeit(clockid_t c) { timespec t; clock_gettime(c, &t); return double(t.tv_sec) + double(t.tv_nsec) * 1e-9; }
double prozessZeit() { return zeit(CLOCK_PROCESS_CPUTIME_ID); } double threadZeit() { return zeit(CLOCK_THREAD_CPUTIME_ID); }
size_t belegt() { malloc_statistics_t m; malloc_zone_statistics(nullptr, &m); return m.size_in_use; }
void sperre(const juce::File& d, bool zu) { chmod(d.getFullPathName().toRawUTF8(), zu ? 0500 : 0700); }
bool allesErlaubt() { return getuid() == 0; }
}
#endif
