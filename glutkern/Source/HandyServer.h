// Kleiner Webserver fuer die Handy-Fernbedienung: liefert eine Seite aus und nimmt Befehle an. Laeuft nur, wenn er eingeschaltet ist.
// Wer darf: nur Geraete aus privaten Netzen, und steuern nur gekoppelte. Koppeln geht nur mit dem Code, den Glutkern gerade anzeigt.
// Kennt den Rest von Glutkern nicht, alles laeuft ueber die Funktionen unten. "Server-Thread" heisst: nichts anfassen, was nur dem Nachrichten-Thread gehoert.
#pragma once
#include <juce_core/juce_core.h>
#include <arpa/inet.h>
#include <condition_variable>
#include <fcntl.h>
#include <ifaddrs.h>
#include <list>
#include <mutex>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <random>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>

class HandyServer
{
public:
    static constexpr int defaultPort = 47812, MaxConns = 24, MaxDevices = 12;
    enum State { Off, Busy, Ready };                 // Busy: ein anderes Glutkern hat den Anschluss
    struct Device { juce::String token, name; juce::int64 seen = 0; };

    // Vor start() setzen. Alle laufen im Server-Thread.
    std::function<bool()> allowed = [] { return true; };                 // darf gerade gelauscht werden?
    std::function<juce::String()> page, presets, setlists, live, stored, secret;   // Seite; Preset-Liste als JSON; Setlists als JSON; Loop-Position als JSON-Felder; gemerkte Geraete; Schluessel, mit dem sich die eigenen Instanzen abloesen
    std::function<bool(const juce::var&)> quick = [](const juce::var&) { return false; };       // true: Befehl schon erledigt
    juce::MemoryBlock icon;

    ~HandyServer() { stop(); }
    void start(int p = defaultPort) { if (main.joinable()) return; port = p; quit = false; main = std::thread([this] { run(); }); }
    void stop() { { const std::lock_guard<std::mutex> l(m); quit = true; } cv.notify_all(); if (main.joinable()) main.join(); state = Off; }
    bool running() const { return main.joinable(); }
    std::atomic<int> state { Off }; std::atomic<bool> devicesChanged { false }; std::atomic<int> paired { 0 };

    // ---- Nachrichten-Thread
    void publish(const juce::String& s) { { const std::lock_guard<std::mutex> l(m); if (s == snap) return; snap = s; ++rev; } cv.notify_all(); }
    std::vector<juce::var> take() { const std::lock_guard<std::mutex> l(m); return std::exchange(asks, {}); }
    void openPairing() { const std::lock_guard<std::mutex> l(m); newCode(); }
    void closePairing() { const std::lock_guard<std::mutex> l(m); code.clear(); }
    juce::String pairingCode() const { const std::lock_guard<std::mutex> l(m); return code; }
    std::vector<Device> devices() const { const std::lock_guard<std::mutex> l(m); return known; }
    void forgetAll() { { const std::lock_guard<std::mutex> l(m); known.clear(); devicesChanged = true; ++rev; } cv.notify_all(); }
    juce::String store() const { const std::lock_guard<std::mutex> l(m); juce::StringArray a; for (auto& d : known) a.add(d.token + " " + d.name); return a.joinIntoString("|"); }

    static juce::String random(int bytes) { std::random_device r; juce::String s; for (int i = 0; i < bytes; ++i) s += juce::String::toHexString((int) (r() & 255)).paddedLeft('0', 2); return s; }

    // Adressen dieses Rechners im Heimnetz, die wahrscheinlichste zuerst
    static juce::StringArray addresses()
    {
        juce::StringArray r; juce::String first; if (const int s = ::socket(AF_INET, SOCK_DGRAM, 0); s >= 0)     // sendet nichts, fragt nur nach dem Weg nach draussen
        {
            sockaddr_in a {}; a.sin_family = AF_INET; a.sin_port = htons(9); a.sin_addr.s_addr = htonl(0xc0000201); socklen_t n = sizeof(a); if (::connect(s, (sockaddr*) &a, sizeof(a)) == 0 && ::getsockname(s, (sockaddr*) &a, &n) == 0) first = text(a); ::close(s);
        }
        ifaddrs* list = nullptr; if (::getifaddrs(&list) != 0) return r;
        for (auto* i = list; i != nullptr; i = i->ifa_next)
            if (i->ifa_addr != nullptr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_UP) && (i->ifa_flags & IFF_RUNNING) && ! (i->ifa_flags & (IFF_LOOPBACK | IFF_POINTOPOINT)))
            {
                const auto& a = *(const sockaddr_in*) i->ifa_addr; const juce::String name(i->ifa_name); if (! isPrivate(a) || ! name.startsWith("e")) continue;      // en0, en1 ...: keine VPNs, keine virtuellen Netze
                const auto t = text(a); if (t.startsWith("169.254.")) continue; if (t == first) r.insert(0, t); else r.add(t);
            }
        ::freeifaddrs(list); return r;
    }

    // Loest die Instanz ab, die den Anschluss gerade hat. Sie gibt ihn frei und wartet einige Sekunden, bevor sie es wieder versucht.
    static bool release(int port, const juce::String& key)
    {
        const int s = ::socket(AF_INET, SOCK_STREAM, 0); if (s < 0) return false; tune(s); sockaddr_in a {}; a.sin_family = AF_INET; a.sin_port = htons((uint16_t) port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); bool ok = false;
        if (::connect(s, (sockaddr*) &a, sizeof(a)) == 0) { const auto q = "POST /frei HTTP/1.1\r\nHost: localhost\r\nX-Glutkern: " + key.toStdString() + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"; char b[256]; ok = send(s, q) && ::recv(s, b, sizeof(b), 0) > 12 && std::string(b, 12) == "HTTP/1.1 200"; } ::close(s); return ok;
    }

private:
    struct Conn { std::thread t; int fd = -1; sockaddr_in peer {}; std::atomic<bool> done { false }; };
    struct Request { std::string method, path, query, key, agent, body; bool keep = true; };

    static juce::String text(const sockaddr_in& a) { char b[INET_ADDRSTRLEN] {}; ::inet_ntop(AF_INET, &a.sin_addr, b, sizeof(b)); return b; }
    static bool isPrivate(const sockaddr_in& a) { const auto n = ntohl(a.sin_addr.s_addr); return n >> 24 == 10 || n >> 20 == 0xac1 || n >> 16 == 0xc0a8 || n >> 16 == 0xa9fe || n >> 24 == 127; }
    static bool isLocal(const sockaddr_in& a) { return ntohl(a.sin_addr.s_addr) >> 24 == 127; }
    static void tune(int s)
    {
        const int one = 1; const timeval tv { 2, 0 }; ::setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)); ::setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)); ::setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
       #ifdef SO_NOSIGPIPE
        ::setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));      // sonst beendet eine abgerissene Verbindung den ganzen Host
       #endif
    }
    static bool send(int s, const std::string& d)
    {
       #ifdef MSG_NOSIGNAL
        const int flags = MSG_NOSIGNAL;
       #else
        const int flags = 0;
       #endif
        for (size_t i = 0; i < d.size();) { const auto n = ::send(s, d.data() + i, d.size() - i, flags); if (n < 0 && errno == EINTR) continue; if (n <= 0) return false; i += (size_t) n; } return true;
    }
    void newCode() { std::random_device r; code = juce::String((int) (r() % 1000000u)).paddedLeft('0', 6); wrong = 0; }
    bool rest(int ms) { std::unique_lock<std::mutex> l(m); cv.wait_for(l, std::chrono::milliseconds(ms), [this] { return quit.load(); }); return ! quit; }

    void run()
    {
        while (! quit)
        {
            if (! allowed()) { state = Off; if (! rest(1500)) break; continue; }
            const int s = listen(); if (s < 0) { state = Busy; if (! rest(1500)) break; continue; }
            { const auto text = stored ? stored() : juce::String(); const std::lock_guard<std::mutex> l(m); known.clear(); for (auto& t : juce::StringArray::fromTokens(text, "|", "")) if (t.upToFirstOccurrenceOf(" ", false, false).length() == 32) known.push_back({ t.substring(0, 32), t.substring(33), 0 }); }
            released = false; state = Ready; serve(s); ::close(s); state = Off; if (released && ! rest(5000)) break;
        }
        state = Off;
    }
    int listen()
    {
        const int s = ::socket(AF_INET, SOCK_STREAM, 0); if (s < 0) return -1; const int one = 1; ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one)); ::fcntl(s, F_SETFD, FD_CLOEXEC);
        sockaddr_in a {}; a.sin_family = AF_INET; a.sin_port = htons((uint16_t) port); a.sin_addr.s_addr = htonl(INADDR_ANY); if (::bind(s, (sockaddr*) &a, sizeof(a)) == 0 && ::listen(s, 16) == 0) return s; ::close(s); return -1;
    }
    void serve(int s)
    {
        std::list<Conn> conns;
        while (! quit && ! released)
        {
            for (auto i = conns.begin(); i != conns.end();) if (i->done) { i->t.join(); ::close(i->fd); i = conns.erase(i); } else ++i;
            pollfd f { s, POLLIN, 0 }; if (::poll(&f, 1, 100) <= 0) continue; sockaddr_in peer {}; socklen_t n = sizeof(peer); const int c = ::accept(s, (sockaddr*) &peer, &n); if (c < 0) continue;
            if (! isPrivate(peer) || conns.size() >= MaxConns) { ::close(c); continue; } ::fcntl(c, F_SETFD, FD_CLOEXEC); tune(c);
            auto& k = conns.emplace_back(); k.fd = c; k.peer = peer; k.t = std::thread([this, &k] { talk(k); ::shutdown(k.fd, SHUT_RDWR); k.done = true; });
        }
        cv.notify_all(); for (auto& k : conns) ::shutdown(k.fd, SHUT_RDWR); for (auto& k : conns) { k.t.join(); ::close(k.fd); }
    }
    bool over() const { return quit || released; }

    void talk(Conn& c)
    {
        std::string in; while (! over()) { Request r; if (! read(c.fd, in, r)) return; if (! answer(c, r) || ! r.keep) return; }
    }
    bool more(int fd, std::string& in, juce::uint32 until) const
    {
        while (! over() && juce::Time::getMillisecondCounter() < until) { pollfd f { fd, POLLIN, 0 }; const int k = ::poll(&f, 1, 200); if (k < 0 && errno != EINTR) return false; if (k <= 0) continue; char b[4096]; const auto n = ::recv(fd, b, sizeof(b), 0); if (n <= 0) return false; in.append(b, (size_t) n); return true; } return false;
    }
    bool read(int fd, std::string& in, Request& r) const
    {
        size_t e; auto until = juce::Time::getMillisecondCounter() + (in.empty() ? 30000u : 5000u); bool begun = ! in.empty();
        while ((e = in.find("\r\n\r\n")) == std::string::npos) { if (in.size() > 16384 || ! more(fd, in, until)) return false; if (! begun) { begun = true; until = juce::Time::getMillisecondCounter() + 5000; } }
        const auto lines = juce::StringArray::fromLines(juce::String::fromUTF8(in.data(), (int) e)); in.erase(0, e + 4); const auto first = juce::StringArray::fromTokens(lines[0], " ", ""); if (first.size() != 3 || ! first[2].startsWith("HTTP/1.")) return false;
        r.method = first[0].toStdString(); r.path = first[1].upToFirstOccurrenceOf("?", false, false).toStdString(); r.query = first[1].fromFirstOccurrenceOf("?", false, false).toStdString(); r.keep = first[2] == "HTTP/1.1"; int length = 0;
        for (int i = 1; i < lines.size(); ++i)
        {
            const auto k = lines[i].upToFirstOccurrenceOf(":", false, false).trim(), v = lines[i].fromFirstOccurrenceOf(":", false, false).trim();
            if (k.equalsIgnoreCase("content-length")) { if (! v.containsOnly("0123456789") || v.length() > 5) return false; length = v.getIntValue(); } else if (k.equalsIgnoreCase("transfer-encoding")) return false; else if (k.equalsIgnoreCase("connection") && v.containsIgnoreCase("close")) r.keep = false; else if (k.equalsIgnoreCase("x-glutkern")) r.key = v.toStdString(); else if (k.equalsIgnoreCase("user-agent")) r.agent = v.toStdString();
        }
        if (length > 4096) return false; while ((int) in.size() < length) if (! more(fd, in, until)) return false; r.body = in.substr(0, (size_t) length); in.erase(0, (size_t) length); return true;
    }
    static bool reply(int fd, const Request& r, int status, const char* type, const std::string& body)
    {
        const char* name = status == 200 ? "OK" : status == 401 ? "Unauthorized" : status == 403 ? "Forbidden" : status == 404 ? "Not Found" : status == 429 ? "Too Many Requests" : "Bad Request";
        return send(fd, "HTTP/1.1 " + std::to_string(status) + " " + name + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nConnection: " + (r.keep ? "keep-alive" : "close")
            + "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\nContent-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; img-src 'self' data:; base-uri 'none'; form-action 'none'\r\n\r\n" + body);
    }
    static bool json(int fd, const Request& r, int status, const juce::String& s) { return reply(fd, r, status, "application/json; charset=utf-8", s.toStdString()); }

    bool known_(const std::string& key) { const juce::String k(key); const std::lock_guard<std::mutex> l(m); for (auto& d : known) if (k.length() == 32 && d.token == k) { d.seen = juce::Time::currentTimeMillis(); return true; } return false; }

    // Fremde Webseiten kommen hier nicht durch: der Schluessel steht in einer eigenen Kopfzeile, die ein Browser ueber Seitengrenzen hinweg ohne Erlaubnis nicht sendet.
    bool answer(Conn& c, const Request& r)
    {
        const int fd = c.fd; const bool get = r.method == "GET", post = r.method == "POST";
        if (get && r.path == "/") return reply(fd, r, 200, "text/html; charset=utf-8", page().toStdString());
        if (get && r.path == "/icon.png") return reply(fd, r, 200, "image/png", std::string((const char*) icon.getData(), icon.getSize()));
        if (post && r.path == "/koppeln") return pair(fd, r);
        if (post && r.path == "/frei") { if (! isLocal(c.peer) || ! secret || secret().isEmpty() || r.key != secret().toStdString()) return json(fd, r, 403, "{}"); json(fd, r, 200, "{}"); released = true; return false; }
        const bool ours = (get && (r.path == "/stand" || r.path == "/presets" || r.path == "/setlists")) || (post && r.path == "/tun"); if (! ours) return json(fd, r, 404, "{}");
        if (! known_(r.key)) return json(fd, r, 401, "{}");
        if (r.path == "/presets") return json(fd, r, 200, presets()); if (r.path == "/setlists") return json(fd, r, 200, setlists());
        if (r.path == "/stand")
        {
            // Wartet, bis sich etwas aendert. So ist das Handy sofort auf Stand, ohne staendig zu fragen.
            const auto since = juce::String(r.query).fromFirstOccurrenceOf("seit=", false, false).getLargeIntValue(); juce::String s; juce::int64 n;
            { std::unique_lock<std::mutex> l(m); cv.wait_for(l, std::chrono::seconds(8), [&] { return over() || rev != since; }); s = snap; n = rev; } if (over()) return false; if (! known_(r.key)) return json(fd, r, 401, "{}");
            return json(fd, r, 200, "{\"rev\":" + juce::String(n) + "," + live() + ",\"s\":" + (s.isEmpty() ? juce::String("null") : s) + "}");
        }
        const auto v = juce::JSON::parse(juce::String::fromUTF8(r.body.data(), (int) r.body.size())); if (! v["cmd"].isString()) return json(fd, r, 400, "{}");
        if (! quick(v)) { const std::lock_guard<std::mutex> l(m); if (asks.size() < 64) asks.push_back(v); } return json(fd, r, 200, "{}");
    }
    bool pair(int fd, const Request& r)
    {
        const auto given = juce::JSON::parse(juce::String::fromUTF8(r.body.data(), (int) r.body.size()))["code"].toString().retainCharacters("0123456789"); juce::String token; const int status = redeem(given, r.agent, token);
        return json(fd, r, status, status == 200 ? "{\"token\":\"" + token + "\"}" : juce::String("{}"));
    }
    int redeem(const juce::String& given, const juce::String& agent, juce::String& token)
    {
        const auto now = juce::Time::currentTimeMillis(); const std::lock_guard<std::mutex> l(m); if (code.isEmpty()) return 403; if (now < lockedUntil) return 429;
        if (given != code) { if (++wrong >= 5) { newCode(); lockedUntil = now + 10000; } return 401; }
        token = random(16); if (known.size() >= MaxDevices) known.erase(known.begin()); known.push_back({ token, agent.contains("iPhone") ? "iPhone" : agent.contains("iPad") ? "iPad" : agent.contains("Android") ? "Android" : agent.contains("Macintosh") ? "Mac / iPad" : "Browser", now }); newCode(); devicesChanged = true; ++paired; return 200;      // ein Code gilt genau einmal
    }

    std::thread main; int port = defaultPort; std::atomic<bool> quit { false }, released { false };
    mutable std::mutex m; std::condition_variable cv; juce::String snap, code; juce::int64 rev = juce::Time::currentTimeMillis(), lockedUntil = 0; int wrong = 0; std::vector<juce::var> asks; std::vector<Device> known;
};
