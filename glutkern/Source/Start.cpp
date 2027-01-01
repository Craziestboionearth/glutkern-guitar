// Nur App unter Windows: fehlen dem Prozessor AVX2 und FMA, sagt Glutkern das, statt wortlos abzustuerzen. Laeuft vor allem anderen und ist selbst ohne AVX2 uebersetzt.
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <intrin.h>
#pragma comment(lib, "user32.lib")
static bool kann() { int r[4]; __cpuid(r, 0); if (r[0] < 7 || ! IsProcessorFeaturePresent(PF_AVX2_INSTRUCTIONS_AVAILABLE)) return false; __cpuid(r, 1); return (r[2] >> 12 & 1) != 0; }
#pragma init_seg(lib)
static const int geprueft = [] { if (! kann()) { MessageBoxW(nullptr, L"Glutkern needs a processor with AVX2 (most PCs since 2013).\n\nGlutkern braucht einen Prozessor mit AVX2 (die meisten PCs seit 2013).", L"Glutkern", MB_ICONERROR); ExitProcess(1); } return 1; }();
