#include "Tone3000.h"
#include "Dsp.h"
#include "Sprachen.h"
#include <CommonCrypto/CommonDigest.h>
#include <sys/socket.h>
using namespace juce;

namespace t3k
{
static String str(const var& v, const char* k) { const auto x = v.getProperty(k, {}); return x.isVoid() || x.isObject() || x.isArray() ? String() : x.toString().trim(); }
static int num(const var& v, const char* k) { const auto x = v.getProperty(k, 0); return x.isInt() || x.isInt64() || x.isDouble() || x.isString() ? int(x) : 0; }
static String esc(const String& s) { return URL::addEscapeChars(s, true, false); }
static String hostOf(const String& u) { return u.fromFirstOccurrenceOf("://", false, false).initialSectionNotContaining("/?#").upToFirstOccurrenceOf(":", false, false).toLowerCase(); }
static String b64(const void* d, size_t n) { return Base64::toBase64(d, n).replaceCharacter('+', '-').replaceCharacter('/', '_').removeCharacters("="); }
static String secret(int bytes) { HeapBlock<uint8> b(bytes); arc4random_buf(b.get(), (size_t) bytes); return b64(b.get(), (size_t) bytes); }      // vom System, nicht aus juce::Random: das waere erratbar

Tone Tone::from(const var& v)
{
    Tone t; t.id = num(v, "id"); t.a1 = num(v, "a1_models_count"); t.a2 = num(v, "a2_models_count"); t.custom = num(v, "custom_models_count"); t.title = str(v, "title"); t.gear = str(v, "gear"); t.format = str(v, "format"); t.license = str(v, "license"); t.url = str(v, "url"); t.about = str(v, "description");
    const auto u = v.getProperty("user", {}); t.creator = str(u, "display_name"); if (t.creator.isEmpty()) t.creator = str(u, "username"); t.creatorUrl = str(u, "url"); if (const auto* a = v.getProperty("images", {}).getArray(); a && ! a->isEmpty()) t.image = a->getReference(0).toString(); return t;
}
Model Model::from(const var& v) { Model m; m.id = num(v, "id"); m.name = str(v, "name"); m.size = str(v, "size"); m.url = str(v, "model_url"); m.arch = str(v, "architecture_version"); return m; }
String licenseName(const String& l) { return l == "t3k" ? "TONE3000" : l == "cco" ? "CC0" : l.toUpperCase(); }
String gearName(const String& g) { return g == "amp" ? T("Amp ohne Box") : g == "amp-cab" || g == "full-rig" ? T("Amp mit Box") : g == "pedal" ? T("Pedal") : g == "cab" ? T("Box") : g == "outboard" ? T("Studiogerät") : g; }

// ---- Dateien
static File creditFile(const File& nam) { return nam.getSiblingFile(nam.getFileName() + ".json"); }
Credit creditOf(const File& nam) { const auto f = creditFile(nam); if (nam == File() || ! f.existsAsFile() || f.getSize() > 65536) return {}; const auto v = JSON::parse(f.loadFileAsString()); return { str(v, "titel"), str(v, "ersteller"), str(v, "lizenz"), str(v, "adresse") }; }
String cleanName(const String& title, const String& model)
{
    const auto tidy = [](const String& s, int most) { String o; for (auto p = s.getCharPointer(); ! p.isEmpty();) { const auto c = p.getAndAdvance(); o += c < 32 || c == 127 || (c >= 0x200b && c <= 0x200f) || (c >= 0x202a && c <= 0x202e) || (c >= 0x2066 && c <= 0x2069) || c == 0xfeff || String("/\\:*?\"<>|").containsChar(c) ? String(" ") : String::charToString(c); } while (o.contains("  ")) o = o.replace("  ", " "); return o.trim().trimCharactersAtStart(". ").substring(0, most).trimCharactersAtEnd(". "); };
    auto m = model.trim(); if (m.endsWithIgnoreCase(".nam")) m = m.dropLastCharacters(4); const auto a = tidy(title, 60), b = tidy(m, 60); return a.isEmpty() && b.isEmpty() ? String("TONE3000") : a.isEmpty() || b.startsWithIgnoreCase(a) ? b : b.isEmpty() || a.equalsIgnoreCase(b) ? a : a + " - " + b;
}
File adopt(const MemoryBlock& data, const Tone& t, const Model& m, const File& dir, String& error)
{
    const auto bad = [&](const String& why) { error = T("Das Modell ist unbrauchbar: ") + why; return File(); }; TemporaryFile temp(".nam"); if (! temp.getFile().replaceWithData(data.getData(), data.getSize())) return bad(T("nicht speicherbar"));
    try      // derselbe Lader wie im Baustein, dazu ein kurzer Ton: es muss etwas Endliches herauskommen
    {
        const auto j = JSON::parse(data.toString()); if (! j.isObject()) return bad(T("keine NAM-Datei")); if (const double sr = j.getProperty("sample_rate", 48000.0); sr != 0 && ! (sr >= 8000 && sr <= 384000)) return bad(T("unbekannte Abtastrate"));
        auto a = gk::Amp::load(temp.getFile(), 48000, 256, false); float x[256]; double e = 0; for (int b = 0; b < 40; ++b) { for (int i = 0; i < 256; ++i) x[i] = 0.2f * float(std::sin((b * 256 + i) * 0.0288)); a->process(x, 256); for (float s : x) { if (! std::isfinite(s) || std::abs(s) > 1000) return bad(T("es liefert keinen gültigen Klang")); e += double(s) * s; } } if (e < 1e-9) return bad(T("es bleibt stumm"));
    }
    catch (const std::exception& e) { return bad(e.what()); }
    if (! dir.createDirectory()) return bad(T("nicht speicherbar")); const auto name = cleanName(t.title, m.name); auto f = dir.getChildFile(name + ".nam"); if (! f.isAChildOf(dir)) return bad(T("nicht speicherbar"));
    for (int i = 2; f.exists(); ++i) { MemoryBlock old; if (f.getSize() == (int64) data.getSize() && f.loadFileAsData(old) && old == data) break; f = dir.getChildFile(name + " (" + String(i) + ").nam"); }
    if (! f.existsAsFile() && ! f.replaceWithData(data.getData(), data.getSize())) return bad(T("nicht speicherbar"));
    auto* o = new DynamicObject(); const var v(o); o->setProperty("quelle", "TONE3000"); o->setProperty("ton", t.id); o->setProperty("modell", m.id); o->setProperty("titel", t.title.isEmpty() ? name : t.title); o->setProperty("modellname", m.name); o->setProperty("ersteller", t.creator); o->setProperty("ersteller_adresse", t.creatorUrl); o->setProperty("lizenz", t.license); o->setProperty("adresse", t.url); o->setProperty("geraet", t.gear); creditFile(f).replaceWithText(JSON::toString(v)); return f;
}

// ---- Warteschlange
void Lane::add(std::function<void()> f) { { std::lock_guard<std::mutex> q(mx); jobs.push_back(std::move(f)); } if (! isThreadRunning()) startThread(Priority::low); notify(); }
void Lane::clear() { std::lock_guard<std::mutex> q(mx); jobs.clear(); }
void Lane::stop() { signalThreadShouldExit(); clear(); { std::lock_guard<std::mutex> q(sx); if (now) now->cancel(); } notify(); stopThread(20000); }
void Lane::run() { while (! threadShouldExit()) { std::function<void()> f; { std::lock_guard<std::mutex> q(mx); if (! jobs.empty()) { f = std::move(jobs.front()); jobs.pop_front(); } } if (f) f(); else wait(500); } }
Lane::Reply Lane::fetch(const String& url, const String& headers, const String& post, int64 limit, const std::function<bool(float)>& progress)
{
    Reply r; auto u = URL::createWithoutParsing(url); if (post.isNotEmpty()) u = u.withPOSTData(post); WebInputStream in(u, post.isNotEmpty()); in.withExtraHeaders(headers).withConnectionTimeout(15000).withNumRedirectsToFollow(0); { std::lock_guard<std::mutex> q(sx); now = &in; }
    if (! threadShouldExit() && in.connect(nullptr) && ! in.isError())
    {
        r.status = in.getStatusCode(); const auto h = in.getResponseHeaders(); for (auto& k : h.getAllKeys()) if (k.equalsIgnoreCase("location")) r.location = h[k]; const auto total = in.getTotalLength(); HeapBlock<char> buf(32768);
        if (total > limit) r = { 0, {}, {}, T("Die Antwort ist zu groß") };
        else for (;;) { const int n = in.read(buf, 32768); if (n <= 0) { if (threadShouldExit() || in.isError() || (total > 0 && (int64) r.body.getSize() < total)) r = { 0, {}, {}, T("Die Verbindung ist abgebrochen") }; break; } r.body.append(buf, (size_t) n); if ((int64) r.body.getSize() > limit) { r = { 0, {}, {}, T("Die Antwort ist zu groß") }; break; } if (progress && ! progress(total > 0 ? float(double(r.body.getSize()) / double(total)) : 0.0f)) { r = { 0, {}, {}, T("Abgebrochen") }; break; } }
    }
    else r.error = T("TONE3000 ist nicht erreichbar"); { std::lock_guard<std::mutex> q(sx); now = nullptr; } return r;
}

// ---- Dienst
Service::Service(const File& d, std::unique_ptr<Vault> v, String o) : origin(o), dir(d), vault(std::move(v)) { opener = [](const String& u) { MessageManager::callAsync([u] { URL::createWithoutParsing(u).launchInDefaultBrowser(); }); }; }
Service::~Service() { ++browseTurn; dropLoad = true; login.stop(); images.stop(); net.stop(); }
State Service::state() const { std::lock_guard<std::mutex> q(mx); return s; }
void Service::change(const std::function<void(State&)>& f) { { std::lock_guard<std::mutex> q(mx); f(s); } ++changes; }
void Service::fail(const String& t) { change([&](State& x) { x.note = t; x.error = true; x.busy = x.modelsBusy = false; }); }
String Service::Token::pack(const String& k) const { auto* o = new DynamicObject(); const var v(o); o->setProperty("schluessel", k); o->setProperty("access", access); o->setProperty("refresh", refresh); o->setProperty("bis", until); return JSON::toString(v, true); }
Service::Token Service::Token::unpack(const String& t, const String& k) { const auto v = JSON::parse(t); if (k.isEmpty() || str(v, "schluessel") != k) return {}; return { str(v, "access"), str(v, "refresh"), (int64) v.getProperty("bis", 0) }; }
String Service::checkKey(const String& k)
{
    if (k.startsWithIgnoreCase("t3k_cs_")) return T("Das ist der geheime Schlüssel. In die App gehört nur der öffentliche."); return k.isEmpty() || k.length() > 200 || ! k.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") ? T("Das ist kein gültiger Schlüssel.") : String();
}
void Service::open(const String& k)
{
    { std::lock_guard<std::mutex> q(mx); if (currentKey == k && (s.ready || s.busy)) return; currentKey = k; } ++browseTurn; ++listTurn; ++toneTurn; change([&](State& x) { x = {}; x.busy = k.isNotEmpty(); x.ready = k.isEmpty(); }); if (k.isEmpty()) return;
    net.add([this, k] { key = k; token = Token::unpack(vault->load(), key); change([&](State& x) { x.ready = true; x.busy = false; x.signedIn = token.any(); }); if (token.any()) { whoAmI(); show(state().list, {}); } });
}
void Service::keep(const Token& t) { token = t; if (! vault->save(token.pack(key))) change([](State& x) { x.note = T("Die Anmeldung ließ sich nicht im Schlüsselbund sichern und gilt nur bis zum Beenden."); x.error = true; }); }
void Service::drop() { token = {}; vault->remove(); change([](State& x) { const auto l = x.list; x = {}; x.ready = true; x.list = l; }); }
void Service::signOut() { ++browseTurn; ++listTurn; ++toneTurn; dropLoad = true; net.add([this] { drop(); }); }
String Service::explain(const Lane::Reply& r)
{
    if (r.status == 0) return r.error; if (r.status == 401) return T("Die Anmeldung ist abgelaufen. Bitte neu verbinden."); if (r.status == 429) return T("Zu viele Anfragen. Warte kurz und versuch es noch einmal."); if (r.status == 404) return T("Das gibt es bei TONE3000 nicht mehr oder es ist privat."); if (r.status >= 500) return T("TONE3000 hat gerade eine Störung.");
    const auto v = r.json(); auto t = str(v, "error_description"); if (t.isEmpty()) t = str(v, "error"); return T("TONE3000 lehnt die Anfrage ab: ") + (t.isEmpty() ? String(r.status) : t.substring(0, 160));
}
Lane::Reply Service::form(const StringPairArray& p) { StringArray a; for (auto& k : p.getAllKeys()) a.add(esc(k) + "=" + esc(p[k])); return net.fetch(origin + "/api/v1/oauth/token", "Content-Type: application/x-www-form-urlencoded\r\nAccept: application/json", a.joinIntoString("&"), 1 << 20); }
bool trusted(const String& url, const String& origin) { if (url.containsAnyOf("\\@") && url.fromFirstOccurrenceOf("://", false, false).initialSectionNotContaining("/?#").containsAnyOf("\\@")) return false; const auto h = hostOf(url); return url.startsWith(origin + "/") || (url.startsWithIgnoreCase("https://") && (h == "tone3000.com" || h.endsWith(".tone3000.com"))); }

bool Service::renew()      // erneuert die Anmeldung. Ein zweites Glutkern (App und Plugin) kann das schon getan haben, dann gilt dessen Stand.
{
    if (const auto t = Token::unpack(vault->load(), key); t.any() && t.access != token.access && t.until > Time::currentTimeMillis() + 60000) { token = t; return true; }
    if (token.refresh.isEmpty()) { drop(); return false; } StringPairArray p; p.set("grant_type", "refresh_token"); p.set("refresh_token", token.refresh); p.set("client_id", key); const auto r = form(p); const auto v = r.json();
    if (r.ok() && str(v, "access_token").isNotEmpty()) { const auto fresh = str(v, "refresh_token"); keep({ str(v, "access_token"), fresh.isEmpty() ? token.refresh : fresh, Time::currentTimeMillis() + int64(double(v.getProperty("expires_in", 3600)) * 1000) }); return true; }
    if (r.status == 400 || r.status == 401) { drop(); fail(T("Die Anmeldung ist abgelaufen. Bitte neu verbinden.")); return false; } return true;      // Netz weg: Anmeldung behalten, nur diese Anfrage scheitert
}
static String absolute(const String& where, const String& from, const String& origin) { return where.startsWith("/") && ! where.startsWith("//") ? (from.startsWith(origin) ? origin : String("https://") + hostOf(from)) + where : where; }
Lane::Reply Service::api(const String& path)
{
    if (! token.any()) return { 401, {}, {}, {} }; if (Time::currentTimeMillis() > token.until - 60000 && ! renew()) return { 401, {}, {}, {} };
    for (int go = 0;; ++go)
    {
        auto r = net.fetch(origin + path, "Accept: application/json\r\nAuthorization: Bearer " + token.access, {}, 16 << 20); if (r.status != 401 || go > 0) return r; if (! renew()) return r;
    }
}
void Service::whoAmI() { const auto r = api("/api/v1/user"); if (! r.ok()) return; const auto v = r.json(); auto n = str(v, "display_name"); if (n.isEmpty()) n = str(v, "username"); change([&](State& x) { x.user = n; }); }

// ---- Auswahl im Browser: OAuth mit PKCE, der Ruecksprung kommt nur an diesen Rechner
void Service::browse(int architecture) { const int turn = ++browseTurn; login.clear(); change([](State& x) { x.waiting = true; x.inside = x.joining = false; x.note = {}; x.error = false; }); login.add([this, architecture, turn] { listen(architecture, turn); }); }
void Service::cancelBrowse() { ++browseTurn; change([](State& x) { x.waiting = x.inside = x.joining = false; }); }
static std::map<String, String> answers(const String& target) { std::map<String, String> q; for (auto& x : StringArray::fromTokens(target.fromFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false), "&", "")) q[URL::removeEscapeChars(x.upToFirstOccurrenceOf("=", false, false))] = URL::removeEscapeChars(x.fromFirstOccurrenceOf("=", false, false).replaceCharacter('+', ' ')); return q; }
String Service::address(const String& k, const Ticket& t, int architecture, bool embedded) const
{
    uint8 hash[CC_SHA256_DIGEST_LENGTH]; CC_SHA256(t.verifier.toRawUTF8(), (CC_LONG) t.verifier.getNumBytesAsUTF8(), hash); StringPairArray p; p.set("client_id", k); p.set("redirect_uri", t.back); p.set("response_type", "code"); p.set("code_challenge", b64(hash, sizeof(hash))); p.set("code_challenge_method", "S256"); p.set("state", t.wanted); p.set("prompt", "select_tone"); p.set("format", "nam"); p.set("architecture", String(architecture));
    if (embedded) { p.set("menubar", "true"); p.set("preview", "true"); } StringArray a; for (auto& x : p.getAllKeys()) a.add(x + "=" + esc(p[x])); return origin + "/api/v1/oauth/authorize?" + a.joinIntoString("&");
}
void Service::answer(std::map<String, String>& q, const Ticket& t, const std::function<void(const String&)>& over)
{
    if (q["error"].isNotEmpty()) return over(q["error"] == "access_denied" ? T("Die Anmeldung wurde abgelehnt.") : T("TONE3000 lehnt die Anfrage ab: ") + q["error"].substring(0, 160)); if (q["code"].isEmpty()) return over({});
    const int tone = q["canceled"] == "true" ? 0 : q["tone_id"].getIntValue(); net.add([this, code = q["code"], t, tone] { redeem(code, t.verifier, t.back, tone, t.turn); });
}
// In der Ansicht im Fenster hoert niemand auf dem Ruecksprung: die Ansicht faengt ihn ab, bevor er geladen wird. Eine Auswahl gilt genau einmal.
String Service::browseInside(int architecture)
{
    Ticket t { secret(48), secret(24), "http://127.0.0.1/callback", ++browseTurn }; login.clear(); String k; { std::lock_guard<std::mutex> q(mx); k = currentKey; ticket = t; } if (k.isEmpty()) return {};
    change([](State& x) { x.inside = true; x.waiting = x.joining = false; x.note = {}; x.error = false; }); return address(k, t, architecture, true);
}
bool Service::returned(const String& url)
{
    const String back = "http://127.0.0.1/callback"; if (url.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false) != back) return false; Ticket t; { std::lock_guard<std::mutex> q(mx); t = std::exchange(ticket, {}); } if (t.wanted.isEmpty() || t.turn != browseTurn) return true;
    auto q = answers(url); const bool mine = q["state"] == t.wanted; change([&](State& x) { x.inside = false; x.joining = mine; }); const auto over = [this](const String& why) { change([](State& x) { x.joining = false; }); if (why.isNotEmpty()) fail(why); }; if (! mine) over(T("Diese Antwort gehört nicht zu Glutkern.")); else answer(q, t, over); return true;
}
void Service::listen(int architecture, int turn)
{
    const auto over = [&](const String& why) { if (turn == browseTurn) { change([](State& x) { x.waiting = false; }); if (why.isNotEmpty()) fail(why); } }; String k; { std::lock_guard<std::mutex> q(mx); k = currentKey; } StreamingSocket door; if (k.isEmpty() || ! door.createListener(0, "127.0.0.1")) return over(T("Der Rücksprung aus dem Browser lässt sich nicht einrichten."));
    const Ticket t { secret(48), secret(24), "http://127.0.0.1:" + String(door.getBoundPort()) + "/callback", turn }; if (turn != browseTurn) return; opener(address(k, t, architecture, false));
    const auto until = Time::getMillisecondCounterHiRes() + waitMs;
    while (turn == browseTurn && ! login.leaving())
    {
        if (Time::getMillisecondCounterHiRes() > until) return over(T("Es kam keine Auswahl aus dem Browser zurück.")); if (door.waitUntilReady(true, 200) != 1) continue; std::unique_ptr<StreamingSocket> c(door.waitForNextConnection()); if (! c) continue; const int quiet = 1; if (setsockopt((int) c->getRawSocketHandle(), SOL_SOCKET, SO_NOSIGPIPE, &quiet, sizeof(quiet)) != 0) continue;      // legt der Browser vorher auf, beendet macOS sonst das ganze Programm
        String head; char buf[2048]; const auto slow = Time::getMillisecondCounterHiRes() + 3000; while (! head.contains("\r\n\r\n") && head.length() < 16384 && Time::getMillisecondCounterHiRes() < slow && turn == browseTurn && ! login.leaving()) { if (c->waitUntilReady(true, 200) != 1) continue; const int n = c->read(buf, sizeof(buf), false); if (n <= 0) break; head += String::fromUTF8(buf, n); }
        const auto target = head.startsWith("GET ") ? head.substring(4).upToFirstOccurrenceOf(" ", false, false) : String(); auto q = answers(target);
        const bool here = target.upToFirstOccurrenceOf("?", false, false) == "/callback", mine = here && q["state"] == t.wanted; const auto say = [&](const char* status, const String& text) { const String html = "<!doctype html><meta charset=\"utf-8\"><title>Glutkern</title><body style=\"background:#1a201e;color:#f0ead6;font:18px -apple-system,Helvetica,sans-serif;display:grid;place-items:center;height:90vh\"><p>" + text + "</p></body>"; const String out = String("HTTP/1.1 ") + status + "\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: " + String((int) html.getNumBytesAsUTF8()) + "\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\n\r\n" + html; c->write(out.toRawUTF8(), (int) out.getNumBytesAsUTF8()); c->close(); };
        if (! mine) { say(here ? "400 Bad Request" : "404 Not Found", T("Diese Antwort gehört nicht zu Glutkern.")); continue; }      // fremde oder alte Antwort: weiter warten
        say("200 OK", T("Fertig. Du kannst dieses Fenster schließen und zu Glutkern zurückgehen.")); answer(q, t, over); return;
    }
}
void Service::redeem(const String& code, const String& verifier, const String& redirect, int tone, int turn)
{
    if (turn != browseTurn) return; StringPairArray p; p.set("grant_type", "authorization_code"); p.set("code", code); p.set("code_verifier", verifier); p.set("redirect_uri", redirect); p.set("client_id", key); const auto r = form(p); if (turn != browseTurn) return; change([](State& x) { x.waiting = x.joining = false; });
    const auto v = r.json(); if (! r.ok() || str(v, "access_token").isEmpty()) { fail(r.ok() ? T("Die Antwort von TONE3000 ist unvollständig.") : explain(r)); return; }
    keep({ str(v, "access_token"), str(v, "refresh_token"), Time::currentTimeMillis() + int64(double(v.getProperty("expires_in", 3600)) * 1000) }); bool empty = false; change([&](State& x) { x.signedIn = true; empty = x.tones.empty(); }); whoAmI(); if (tone > 0) { Tone t; t.id = tone; loadTone(t, ++toneTurn); } if (empty) show(state().list, {});
}

// ---- Listen und Toene
void Service::show(int list, const String& query) { const int turn = ++listTurn; change([&](State& x) { x.list = list; x.query = query; x.tones.clear(); x.more = false; x.busy = true; x.note = {}; x.error = false; }); net.add([this, list, query, turn] { page(list, query, 1, turn); }); }
void Service::more() { const auto x = state(); if (! x.more || x.busy) return; const int turn = listTurn; change([](State& y) { y.busy = true; }); net.add([this, x, turn] { page(x.list, x.query, pageNo + 1, turn); }); }
void Service::page(int list, const String& query, int number, int turn)
{
    if (turn != listTurn) return; static const char* const names[] { "favorited", "downloaded", "created", "trending", "latest" }; const bool own = list <= Created; String path = "/api/v1/tones/" + String(names[jlimit(0, NumLists - 1, list)]); if (own) { path << "?page=" << number << "&page_size=50"; if (query.isNotEmpty()) path << "&query=" << esc(query); }
    const auto r = api(path); if (turn != listTurn) return; if (! r.ok()) { fail(explain(r)); return; } const auto v = r.json(); const auto* a = v.getProperty("data", {}).getArray(); if (! a) { fail(T("Die Antwort von TONE3000 ist unvollständig.")); return; }
    std::vector<Tone> got; for (auto& x : *a) { auto t = Tone::from(x); if (t.id > 0 && (t.format.isEmpty() || t.format == "nam") && (own || query.isEmpty() || (t.title + " " + t.creator).containsIgnoreCase(query))) got.push_back(std::move(t)); }      // Impulse und andere Formate kann der NAM-Amp nicht laden
    const int pages = num(v, "total_pages"); pageNo = number; change([&](State& x) { if (number == 1) x.tones.clear(); x.tones.insert(x.tones.end(), got.begin(), got.end()); x.busy = false; x.more = own && (pages > 0 ? number < pages : a->size() >= 50); });
}
void Service::select(const Tone& t) { const int turn = ++toneTurn; change([&](State& x) { x.open = t; x.models.clear(); x.modelsBusy = true; x.note = {}; x.error = false; }); net.add([this, t, turn] { loadTone(t, turn); }); }
void Service::close() { ++toneTurn; change([](State& x) { x.open = {}; x.models.clear(); x.modelsBusy = false; }); }
void Service::loadTone(Tone t, int turn)
{
    if (turn != toneTurn) return; if (t.title.isEmpty()) { change([&](State& x) { x.open = t; x.models.clear(); x.modelsBusy = true; }); const auto r = api("/api/v1/tones/" + String(t.id)); if (turn != toneTurn) return; if (! r.ok()) { change([](State& x) { x.open = {}; }); fail(explain(r)); return; } t = Tone::from(r.json()); change([&](State& x) { x.open = t; }); }
    if (t.format.isNotEmpty() && t.format != "nam") { fail(T("Das ist keine NAM-Aufnahme.")); return; } std::vector<Model> all; const bool unknown = t.a1 + t.a2 + t.custom == 0;
    for (const auto& [arch, count] : std::initializer_list<std::pair<const char*, int>> { { "2", t.a2 }, { "1", t.a1 }, { "custom", t.custom } }) if (count > 0 || unknown) { const auto r = api("/api/v1/models?tone_id=" + String(t.id) + "&page_size=300&architecture=" + arch); if (turn != toneTurn) return; if (! r.ok()) { fail(explain(r)); return; } const auto v = r.json(); if (const auto* a = v.getProperty("data", {}).getArray()) for (auto& x : *a) { auto m = Model::from(x); if (m.arch.isEmpty()) m.arch = arch; if (m.id > 0 && m.url.isNotEmpty()) all.push_back(std::move(m)); } }
    change([&](State& x) { x.models = all; x.modelsBusy = false; if (all.empty()) { x.note = T("Dieser Ton enthält kein ladbares Modell."); x.error = true; } });
}
void Service::download(const Model& m)
{
    Tone t; { std::lock_guard<std::mutex> q(mx); if (s.loading != 0) return; s.loading = m.id; s.progress = 0; s.note = {}; s.error = false; t = s.open; } ++changes; dropLoad = false;
    net.add([this, m, t]
    {
        const auto done = [&](const File& f, const String& why) { { std::lock_guard<std::mutex> q(mx); arrived.push_back({ f, f == File() }); s.loading = 0; s.note = why; s.error = f == File() && ! dropLoad; } ++changes; }; if (dropLoad) return done({}, {}); String url = m.url; Lane::Reply r; if (Time::currentTimeMillis() > token.until - 60000) renew();
        for (int hop = 0, again = 0; hop < 6; ++hop)
        {
            const bool ours = trusted(url, origin); if (! ours && ! url.startsWithIgnoreCase("https://")) return done({}, T("Die Adresse des Modells ist nicht sicher."));      // der Zugang geht nur an TONE3000 selbst, nie an einen fremden Speicher
            r = net.fetch(url, ours && token.any() ? "Authorization: Bearer " + token.access : String(), {}, 64 << 20, [&](float p) { { std::lock_guard<std::mutex> q(mx); s.progress = p; } ++changes; return ! dropLoad; }); if (r.status == 401 && ours && again++ == 0 && renew()) continue; if (r.status >= 300 && r.status < 400 && r.location.isNotEmpty()) { url = absolute(r.location, url, origin); continue; } break;
        }
        if (dropLoad) return done({}, {}); if (! r.ok()) return done({}, explain(r)); String why; const auto f = adopt(r.body, t, m, dir, why); done(f, why);
    });
}
bool Service::take(Arrival& a) { std::lock_guard<std::mutex> q(mx); if (arrived.empty()) return false; a = arrived.front(); arrived.pop_front(); return true; }
Image Service::picture(const String& url)
{
    if (url.isEmpty() || ! (url.startsWithIgnoreCase("https://") || url.startsWith(origin + "/"))) return {}; { std::lock_guard<std::mutex> q(mx); if (const auto it = pictures.find(url); it != pictures.end()) return it->second; pictures[url] = {}; order.push_back(url); if (order.size() > 300) { pictures.erase(order.front()); order.pop_front(); } }
    images.add([this, url] { String u = url; Lane::Reply r; for (int hop = 0; hop < 4; ++hop) { r = images.fetch(u, {}, {}, 8 << 20); if (r.status < 300 || r.status >= 400 || r.location.isEmpty()) break; u = absolute(r.location, u, origin); if (! u.startsWithIgnoreCase("https://") && ! u.startsWith(origin + "/")) return; } if (! r.ok()) return; auto im = ImageFileFormat::loadFrom(r.body.getData(), r.body.getSize()); if (! im.isValid() || im.getWidth() > 12000 || im.getHeight() > 12000) return; const int q = jmin(im.getWidth(), im.getHeight()); im = im.getClippedImage({ (im.getWidth() - q) / 2, (im.getHeight() - q) / 2, q, q }).rescaled(192, 192, Graphics::highResamplingQuality); { std::lock_guard<std::mutex> l(mx); if (pictures.count(url)) pictures[url] = im; } ++changes; }); return {};
}
} // namespace t3k
