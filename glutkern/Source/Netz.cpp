#include "Netz.h"
#include <algorithm>
#include <cstdio>
#ifdef _WIN32
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <winsock2.h>
 #include <ws2tcpip.h>
 #include <iphlpapi.h>
 #pragma comment(lib, "ws2_32.lib")
 #pragma comment(lib, "iphlpapi.lib")
#else
 #include <arpa/inet.h>
 #include <cerrno>
 #include <fcntl.h>
 #include <ifaddrs.h>
 #include <net/if.h>
 #include <netinet/in.h>
 #include <netinet/tcp.h>
 #include <poll.h>
 #include <sys/socket.h>
 #include <sys/time.h>
 #include <unistd.h>
#endif

namespace netz
{
#ifdef _WIN32
using Laenge = int; static void wach() { static const int da = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d); }(); (void) da; }
static int nimm(SOCKET s) { if (s == INVALID_SOCKET) return -1; SetHandleInformation((HANDLE) s, HANDLE_FLAG_INHERIT, 0); return (int) s; }      // Windows vergibt nur Nummern, die in 32 Bit passen
static int warte(int s, int ms) { WSAPOLLFD f { (SOCKET) s, POLLIN, 0 }; return WSAPoll(&f, 1, ms); }
static bool nochmal() { return WSAGetLastError() == WSAEINTR; }
template <typename X> static void setze(int s, int ebene, int was, const X& x) { ::setsockopt((SOCKET) s, ebene, was, (const char*) &x, (int) sizeof(x)); }
static void frist(int s, int was, int ms) { const DWORD t = (DWORD) ms; setze(s, SOL_SOCKET, was, t); }
void trennen(int s) { ::shutdown((SOCKET) s, SD_BOTH); } void schliessen(int s) { ::closesocket((SOCKET) s); } bool ruhig(int) { return true; }
#else
using Laenge = socklen_t; static void wach() {}
static int nimm(int s) { if (s >= 0) ::fcntl(s, F_SETFD, FD_CLOEXEC); return s; }
static int warte(int s, int ms) { pollfd f { s, POLLIN, 0 }; return ::poll(&f, 1, ms); }
static bool nochmal() { return errno == EINTR; }
template <typename X> static void setze(int s, int ebene, int was, const X& x) { ::setsockopt(s, ebene, was, &x, sizeof(x)); }
static void frist(int s, int was, int ms) { const timeval t { ms / 1000, (ms % 1000) * 1000 }; setze(s, SOL_SOCKET, was, t); }
void trennen(int s) { ::shutdown(s, SHUT_RDWR); } void schliessen(int s) { ::close(s); }
bool ruhig(int s)
{
   #ifdef SO_NOSIGPIPE
    const int one = 1; return ::setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one)) == 0;
   #else
    (void) s; return true;
   #endif
}
#endif
#ifndef MSG_NOSIGNAL
 #define MSG_NOSIGNAL 0
#endif

static sockaddr_in ziel(uint32_t a, int port) { sockaddr_in r {}; r.sin_family = AF_INET; r.sin_port = htons((uint16_t) port); r.sin_addr.s_addr = htonl(a); return r; }
static void einstellen(int s) { const int one = 1; frist(s, SO_SNDTIMEO, 2000); frist(s, SO_RCVTIMEO, 2000); setze(s, IPPROTO_TCP, TCP_NODELAY, one); ruhig(s); }
void abreissen(int s) { const linger l { 1, 0 }; setze(s, SOL_SOCKET, SO_LINGER, l); }
void sendezeit(int s, int ms) { frist(s, SO_SNDTIMEO, ms); }

int lauschen(int port)
{
    wach(); const int s = nimm(::socket(AF_INET, SOCK_STREAM, 0)); if (s < 0) return -1; const int one = 1;
   #ifdef _WIN32
    setze(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, one);      // SO_REUSEADDR hiesse unter Windows: jeder darf denselben Anschluss mitbenutzen
   #else
    setze(s, SOL_SOCKET, SO_REUSEADDR, one);
   #endif
    const auto a = ziel(0, port); if (::bind(s, (const sockaddr*) &a, sizeof(a)) == 0 && ::listen(s, 16) == 0) return s; schliessen(s); return -1;
}
int annehmen(int s, int ms, uint32_t& von)
{
    if (warte(s, ms) <= 0) return -1; sockaddr_in a {}; Laenge n = sizeof(a); const int c = nimm(::accept(s, (sockaddr*) &a, &n)); if (c < 0) return -1; von = ntohl(a.sin_addr.s_addr); einstellen(c); return c;
}
int lokal(int port)
{
    wach(); const int s = nimm(::socket(AF_INET, SOCK_STREAM, 0)); if (s < 0) return -1; einstellen(s); const auto a = ziel(0x7f000001, port); if (::connect(s, (const sockaddr*) &a, sizeof(a)) == 0) return s; schliessen(s); return -1;
}
bool lesbar(int s, int ms, bool& kaputt) { const int k = warte(s, ms); kaputt = k < 0 && ! nochmal(); return k > 0; }
int lesen(int s, char* b, int n) { return (int) ::recv(s, b, (size_t) n, 0); }
bool senden(int s, const std::string& d)
{
    for (size_t i = 0; i < d.size();) { const auto n = ::send(s, d.data() + i, (int) std::min<size_t>(d.size() - i, 1 << 20), MSG_NOSIGNAL); if (n < 0 && nochmal()) continue; if (n <= 0) return false; i += (size_t) n; } return true;
}
std::string text(uint32_t a) { char b[16]; std::snprintf(b, sizeof(b), "%u.%u.%u.%u", a >> 24, a >> 16 & 255, a >> 8 & 255, a & 255); return b; }
bool privat(uint32_t n) { return n >> 24 == 10 || n >> 20 == 0xac1 || n >> 16 == 0xc0a8 || n >> 16 == 0xa9fe || n >> 24 == 127; }

std::vector<std::string> adressen()
{
    wach(); std::vector<std::string> r; uint32_t first = 0; if (const int s = nimm(::socket(AF_INET, SOCK_DGRAM, 0)); s >= 0)      // sendet nichts, fragt nur nach dem Weg nach draussen
    {
        auto a = ziel(0xc0000201, 9); Laenge n = sizeof(a); if (::connect(s, (sockaddr*) &a, sizeof(a)) == 0 && ::getsockname(s, (sockaddr*) &a, &n) == 0) first = ntohl(a.sin_addr.s_addr); schliessen(s);
    }
    const auto add = [&](uint32_t a) { if (! privat(a) || a >> 16 == 0xa9fe || a >> 24 == 127) return; if (a == first) r.insert(r.begin(), text(a)); else r.push_back(text(a)); };
   #ifdef _WIN32
    ULONG size = 32768; std::vector<uint64_t> mem; ULONG e = ERROR_BUFFER_OVERFLOW; for (int k = 0; k < 4 && e == ERROR_BUFFER_OVERFLOW; ++k) { mem.resize(size / 8 + 1); e = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS, nullptr, (IP_ADAPTER_ADDRESSES*) mem.data(), &size); } if (e != NO_ERROR) return r;
    for (auto* i = (const IP_ADAPTER_ADDRESSES*) mem.data(); i != nullptr; i = i->Next)
    {
        if (i->OperStatus != IfOperStatusUp || (i->IfType != IF_TYPE_ETHERNET_CSMACD && i->IfType != IF_TYPE_IEEE80211) || i->FirstGatewayAddress == nullptr) continue;      // ohne Router: virtuelle Netze von Hyper-V, VirtualBox und Aehnlichem
        for (auto* u = i->FirstUnicastAddress; u != nullptr; u = u->Next) if (u->Address.lpSockaddr->sa_family == AF_INET) add(ntohl(((const sockaddr_in*) u->Address.lpSockaddr)->sin_addr.s_addr));
    }
   #else
    ifaddrs* list = nullptr; if (::getifaddrs(&list) != 0) return r;
    for (auto* i = list; i != nullptr; i = i->ifa_next)
        if (i->ifa_addr != nullptr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_UP) && (i->ifa_flags & IFF_RUNNING) && ! (i->ifa_flags & (IFF_LOOPBACK | IFF_POINTOPOINT)) && i->ifa_name[0] == 'e') add(ntohl(((const sockaddr_in*) i->ifa_addr)->sin_addr.s_addr));      // en0, en1 ...: keine VPNs, keine virtuellen Netze
    ::freeifaddrs(list);
   #endif
    return r;
}
}
