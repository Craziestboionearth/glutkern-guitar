#include "Platte.h"
#include <cerrno>
#include <limits>
#ifdef _WIN32
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <bcrypt.h>
 #include <fcntl.h>
 #include <io.h>
 #pragma comment(lib, "bcrypt.lib")
#else
 #include <CommonCrypto/CommonDigest.h>
 #include <fcntl.h>
 #include <stdio.h>
 #include <stdlib.h>
 #include <sys/file.h>
 #include <sys/stat.h>
 #include <unistd.h>
#endif
using juce::File; using juce::int64;

namespace platte
{
#ifdef _WIN32
static int grund(DWORD e)
{
    switch (e) { case ERROR_FILE_EXISTS: case ERROR_ALREADY_EXISTS: return EEXIST; case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL: return ENOSPC; case ERROR_ACCESS_DENIED: case ERROR_SHARING_VIOLATION: case ERROR_LOCK_VIOLATION: case ERROR_WRITE_PROTECT: return EACCES; case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: return ENOENT; default: return EIO; }
}
static std::wstring weg(const File& f) { auto p = f.getFullPathName(); if (p.length() > 240 && ! p.startsWith("\\\\")) p = "\\\\?\\" + p; return p.toWideCharPointer(); }      // laengere Pfade nimmt Windows nur so
static HANDLE griff(int fd) { return (HANDLE) _get_osfhandle(fd); }
int neu(const File& f, int& e)
{
    const auto h = CreateFileW(weg(f).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr); if (h == INVALID_HANDLE_VALUE) { e = grund(GetLastError()); return -1; }
    const int fd = _open_osfhandle((intptr_t) h, _O_RDWR | _O_BINARY); if (fd < 0) { e = errno; CloseHandle(h); } return fd;
}
int64 schreib(int fd, const void* d, size_t n, int64 at, int& e)
{
    auto* c = static_cast<const char*>(d); int64 done = 0;
    while (n > 0) { OVERLAPPED o {}; o.Offset = (DWORD) at; o.OffsetHigh = (DWORD) (at >> 32); DWORD k = 0; if (! WriteFile(griff(fd), c, (DWORD) juce::jmin(n, (size_t) 1 << 30), &k, &o)) { e = grund(GetLastError()); break; } if (k == 0) { e = EIO; break; } c += k; at += k; done += k; n -= k; } return done;
}
bool kuerzen(int fd, int64 n) { return _chsize_s(fd, n) == 0; }
// Wie fsync auf dem Mac: die Daten gehen zum Laufwerk, dessen eigener Zwischenspeicher wird aber nicht geleert. FlushFileBuffers taete das fuer das ganze Laufwerk und haelt die Aufnahme dann sekundenlang auf.
void sichern(int fd)
{
    struct Stand { union { LONG status; void* zeiger; }; ULONG_PTR info; }; using Flush = LONG (NTAPI*)(HANDLE, ULONG, void*, ULONG, Stand*);
    static const auto leise = reinterpret_cast<Flush>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtFlushBuffersFileEx")));
    Stand st {}; if (leise == nullptr || leise(griff(fd), 2 /* FLUSH_FLAGS_NO_SYNC */, nullptr, 0, &st) < 0) FlushFileBuffers(griff(fd));
}
void zu(int fd) { _close(fd); }
bool gesperrt(const File& f)      // wer schreibt, laesst sich nicht aussperren: dann scheitert das Oeffnen
{
    const auto h = CreateFileW(weg(f).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr); if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_SHARING_VIOLATION; CloseHandle(h); return false;
}
int umbenennen(const File& a, const File& b) { return MoveFileExW(weg(a).c_str(), weg(b).c_str(), 0) ? 0 : grund(GetLastError()); }
bool selbesLaufwerk(const File& a, const File& b)
{
    wchar_t x[MAX_PATH] {}, y[MAX_PATH] {}; return GetVolumePathNameW(weg(a).c_str(), x, MAX_PATH) && GetVolumePathNameW(weg(b).c_str(), y, MAX_PATH) && _wcsicmp(x, y) == 0;
}
#else
int neu(const File& f, int& e)
{
    const int fd = ::open(f.getFullPathName().toRawUTF8(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0644); if (fd < 0) { e = errno; return -1; } ::flock(fd, LOCK_EX | LOCK_NB); return fd;      // O_EXCL: zwei Instanzen bekommen nie dieselbe Datei
}
int64 schreib(int fd, const void* d, size_t n, int64 at, int& e)
{
    auto* c = static_cast<const char*>(d); int64 done = 0;
    while (n > 0) { const auto k = ::pwrite(fd, c, n, at); if (k < 0 && errno == EINTR) continue; if (k <= 0) { e = k < 0 ? errno : EIO; break; } c += k; at += k; done += k; n -= (size_t) k; } return done;
}
bool kuerzen(int fd, int64 n) { return ::ftruncate(fd, n) == 0; }
void sichern(int fd) { ::fsync(fd); }
void zu(int fd) { ::close(fd); }
bool gesperrt(const File& f)
{
    const int d = ::open(f.getFullPathName().toRawUTF8(), O_RDONLY | O_CLOEXEC); if (d < 0) return false; const bool held = ::flock(d, LOCK_SH | LOCK_NB) != 0 && errno == EWOULDBLOCK; ::close(d); return held;
}
int umbenennen(const File& a, const File& b)
{
    const auto x = a.getFullPathName(), y = b.getFullPathName(); if (::renamex_np(x.toRawUTF8(), y.toRawUTF8(), RENAME_EXCL) == 0) return 0; if (errno != ENOTSUP && errno != EINVAL) return errno;
    if (b.exists()) return EEXIST; return ::rename(x.toRawUTF8(), y.toRawUTF8()) == 0 ? 0 : errno;    // Laufwerke ohne diese Funktion, etwa exFAT
}
bool selbesLaufwerk(const File& x, const File& y) { struct stat a {}, b {}; return stat(x.getFullPathName().toRawUTF8(), &a) == 0 && stat(y.getFullPathName().toRawUTF8(), &b) == 0 && a.st_dev == b.st_dev; }
#endif
}
namespace krypto
{
#ifdef _WIN32
void zufall(void* d, size_t n) { if (BCryptGenRandom(nullptr, (PUCHAR) d, (ULONG) n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) std::abort(); }
void sha256(const void* d, size_t n, juce::uint8 (&r)[32]) { if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR) d, (ULONG) n, r, 32) != 0) std::abort(); }
#else
void zufall(void* d, size_t n) { arc4random_buf(d, n); }
void sha256(const void* d, size_t n, juce::uint8 (&r)[32]) { CC_SHA256(d, (CC_LONG) n, r); }
#endif
}
