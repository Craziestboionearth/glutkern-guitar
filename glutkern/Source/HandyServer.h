// Kleiner Webserver fuer die Handy-Fernbedienung: liefert eine Seite aus und nimmt Befehle an. Laeuft nur, wenn er eingeschaltet ist.
// Wer darf: nur Geraete aus privaten Netzen, und steuern nur gekoppelte. Koppeln geht nur mit dem Code, den Glutkern gerade anzeigt.
// Kennt den Rest von Glutkern nicht, alles laeuft ueber die Funktionen unten. "Server-Thread" heisst: nichts anfassen, was nur dem Nachrichten-Thread gehoert.
#pragma once
#include <juce_core/juce_core.h>
#include "Netz.h"
#include <condition_variable>
#include <list>
#include <mutex>
#include <random>
#include <thread>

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
    static juce::StringArray addresses() { juce::StringArray r; for (auto& a : netz::adressen()) r.add(a); return r; }

    // Loest die Instanz ab, die den Anschluss gerade hat. Sie gibt ihn frei und wartet einige Sekunden, bevor sie es wieder versucht.
    static bool release(int port, const juce::String& key)
    {
        const int s = netz::lokal(port); if (s < 0) return false; const auto q = "POST /frei HTTP/1.1\r\nHost: localhost\r\nX-Glutkern: " + key.toStdString() + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        char b[256]; const bool ok = netz::senden(s, q) && netz::lesen(s, b, sizeof(b)) > 12 && std::string(b, 12) == "HTTP/1.1 200"; netz::schliessen(s); return ok;
    }

private:
    struct Conn { std::thread t; int fd = -1; uint32_t peer = 0; std::atomic<bool> done { false }; };
    struct Request { std::string method, path, query, key, agent, body; bool keep = true; };

    void newCode() { std::random_device r; code = juce::String((int) (r() % 1000000u)).paddedLeft('0', 6); wrong = 0; }
    bool rest(int ms) { std::unique_lock<std::mutex> l(m); cv.wait_for(l, std::chrono::milliseconds(ms), [this] { return quit.load(); }); return ! quit; }

    void run()
    {
        while (! quit)
        {
            if (! allowed()) { state = Off; if (! rest(1500)) break; continue; }
            const int s = netz::lauschen(port); if (s < 0) { state = Busy; if (! rest(1500)) break; continue; }
            { const auto text = stored ? stored() : juce::String(); const std::lock_guard<std::mutex> l(m); known.clear(); for (auto& t : juce::StringArray::fromTokens(text, "|", "")) if (t.upToFirstOccurrenceOf(" ", false, false).length() == 32) known.push_back({ t.substring(0, 32), t.substring(33), 0 }); }
            released = false; state = Ready; serve(s); netz::schliessen(s); state = Off; if (released && ! rest(5000)) break;
        }
        state = Off;
    }
    void serve(int s)
    {
        std::list<Conn> conns;
        while (! quit && ! released)
        {
            for (auto i = conns.begin(); i != conns.end();) if (i->done) { i->t.join(); netz::schliessen(i->fd); i = conns.erase(i); } else ++i;
            uint32_t peer = 0; const int c = netz::annehmen(s, 100, peer); if (c < 0) continue; if (! netz::privat(peer) || conns.size() >= MaxConns) { netz::schliessen(c); continue; }
            auto& k = conns.emplace_back(); k.fd = c; k.peer = peer; k.t = std::thread([this, &k] { talk(k); netz::trennen(k.fd); k.done = true; });
        }
        cv.notify_all(); for (auto& k : conns) netz::trennen(k.fd); for (auto& k : conns) { k.t.join(); netz::schliessen(k.fd); }
    }
    bool over() const { return quit || released; }

    void talk(Conn& c)
    {
        std::string in; while (! over()) { Request r; if (! read(c.fd, in, r)) return; if (! answer(c, r) || ! r.keep) return; }
    }
    bool more(int fd, std::string& in, juce::uint32 until) const
    {
        while (! over() && juce::Time::getMillisecondCounter() < until) { bool broken = false; if (! netz::lesbar(fd, 200, broken)) { if (broken) return false; continue; } char b[4096]; const int n = netz::lesen(fd, b, sizeof(b)); if (n <= 0) return false; in.append(b, (size_t) n); return true; } return false;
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
        return netz::senden(fd, "HTTP/1.1 " + std::to_string(status) + " " + name + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nConnection: " + (r.keep ? "keep-alive" : "close")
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
        if (post && r.path == "/frei") { if (! netz::hier(c.peer) || ! secret || secret().isEmpty() || r.key != secret().toStdString()) return json(fd, r, 403, "{}"); json(fd, r, 200, "{}"); released = true; return false; }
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
        token = random(16); if (known.size() >= MaxDevices) known.erase(known.begin()); known.push_back({ token, agent.contains("iPhone") ? "iPhone" : agent.contains("iPad") ? "iPad" : agent.contains("Android") ? "Android" : agent.contains("Macintosh") ? "Mac / iPad" : agent.contains("Windows") ? "Windows" : "Browser", now }); newCode(); devicesChanged = true; ++paired; return 200;      // ein Code gilt genau einmal
    }

    std::thread main; int port = defaultPort; std::atomic<bool> quit { false }, released { false };
    mutable std::mutex m; std::condition_variable cv; juce::String snap, code; juce::int64 rev = juce::Time::currentTimeMillis(), lockedUntil = 0; int wrong = 0; std::vector<juce::var> asks; std::vector<Device> known;
};
