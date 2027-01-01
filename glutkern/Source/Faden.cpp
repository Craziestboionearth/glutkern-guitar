// Nur Windows: JUCE bricht einen Thread ab, der sich nach der Frist von stopThread nicht beendet hat. Der ThreadPool gibt dafuer nur eine halbe Sekunde.
// Trifft das einen Thread, der gerade startet oder endet, bleibt die Sperre von Windows zum Laden von DLLs fuer immer zu, und das naechste Fenster haengt, in einer DAW die ganze DAW.
// CMakeLists.txt lenkt TerminateThread deshalb hierher um: gewartet wird, bis der Thread selbst fertig ist.
#ifdef _WIN32
#undef TerminateThread
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdio>
extern "C" BOOL WINAPI gk_warteAufThread(HANDLE h, DWORD code)
{
    const DWORD id = GetThreadId(h); if (id == 0) return FALSE;
    if (const DWORD before = SuspendThread(h); before != (DWORD) -1) { ResumeThread(h); if (before > 0) return TerminateThread(h, code); }      // noch nie gelaufen, haelt also nichts fest
   #ifdef GK_TESTS
    std::fprintf(stderr, "Thread %lu braucht laenger als seine Frist\n", id); std::fflush(stderr);
   #endif
    while (GetThreadId(h) == id && WaitForSingleObject(h, 5) == WAIT_TIMEOUT) {}      // JUCE schliesst den Griff im Thread selbst, sobald er fertig ist
    return TRUE;
}
extern "C" decltype(&gk_warteAufThread) __imp_gk_warteAufThread = gk_warteAufThread;      // windows.h kuendigt TerminateThread als Import an
#endif
