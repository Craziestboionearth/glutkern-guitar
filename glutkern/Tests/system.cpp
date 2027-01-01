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
 #include <dbghelp.h>
 #include <tlhelp32.h>
 #include <cstdio>
 #include <thread>
 #include <vector>
 #pragma comment(lib, "dbghelp.lib")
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
// Haengt ein Thread beim Laden einer DLL, warten viele Windows-Funktionen mit ihm. Darum hier nur, was ohne diese Sperre auskommt, und die Namen sind vorher geladen.
static void zeig(DWORD id)
{
    const auto proc = GetCurrentProcess(); const auto h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, id); if (h == nullptr) return;
    DWORD64 at[50] {}; int n = 0; if (SuspendThread(h) != (DWORD) -1)
    {   // solange er steht, nichts belegen und nichts ausgeben
        alignas(16) CONTEXT c {}; c.ContextFlags = CONTEXT_FULL; if (GetThreadContext(h, &c)) while (n < 50 && c.Rip != 0)
        {
            at[n++] = c.Rip; DWORD64 base = 0; if (auto* f = RtlLookupFunctionEntry(c.Rip, &base, nullptr)) { void* data = nullptr; DWORD64 frame = 0; RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame, nullptr); }
            else { DWORD64 back = 0; SIZE_T got = 0; if (! ReadProcessMemory(proc, (void*) c.Rsp, &back, 8, &got) || got != 8) break; c.Rip = back; c.Rsp += 8; }
        }
        ResumeThread(h);
    }
    CloseHandle(h); std::fprintf(stderr, "Thread %lu\n", id);
    for (int i = 0; i < n; ++i)
    {
        MEMORY_BASIC_INFORMATION m {}; char weg[MAX_PATH] {}; const char* datei = "?"; if (VirtualQuery((void*) at[i], &m, sizeof(m)) != 0 && K32GetMappedFileNameA(proc, (void*) at[i], weg, MAX_PATH) != 0) { datei = weg; for (auto* q = weg; *q; ++q) if (*q == '\\') datei = q + 1; }
        alignas(SYMBOL_INFO) char raum[sizeof(SYMBOL_INFO) + 300] {}; auto* y = reinterpret_cast<SYMBOL_INFO*>(raum); y->SizeOfStruct = sizeof(SYMBOL_INFO); y->MaxNameLen = 299; DWORD64 d = 0;
        std::fprintf(stderr, "  %s+%llx %s\n", datei, (unsigned long long) (at[i] - (DWORD64) m.AllocationBase), SymFromAddr(proc, at[i], &d, y) ? y->Name : ""); std::fflush(stderr);
    }
}
void wache(int sekunden)
{
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);
    std::thread([sekunden, start = GetCurrentThreadId()]
    {
        Sleep((DWORD) sekunden * 1000); std::fprintf(stderr, "Haengt seit %d s\n", sekunden); std::fflush(stderr); zeig(start); const DWORD ich = GetCurrentThreadId(), proc = GetCurrentProcessId(); std::vector<DWORD> ids;
        if (const auto s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); s != INVALID_HANDLE_VALUE) { THREADENTRY32 t {}; t.dwSize = sizeof(t); for (auto ok = Thread32First(s, &t); ok; ok = Thread32Next(s, &t)) if (t.th32OwnerProcessID == proc && t.th32ThreadID != ich && t.th32ThreadID != start) ids.push_back(t.th32ThreadID); CloseHandle(s); }
        for (auto id : ids) zeig(id); TerminateProcess(GetCurrentProcess(), 99);
    }).detach();
}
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
