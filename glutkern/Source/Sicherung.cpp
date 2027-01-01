#include "PluginProcessor.h"
#include "Verlauf.h"
#include <sys/stat.h>
#include <mutex>
#include <set>
using namespace juce;
using namespace gk;

namespace backup
{
static const char *const settingsName = "einstellungen.xml", *const knobsName = "regler.xml", *const aboutName = "Sicherung.xml", *const coachName = "uebungsverlauf.csv", *const mirrorName = "Modelle und Boxen", *const temp = ".glutkern-sicherung-";
static const char* const kinds[] { "", " (von Hand)", " (vorher)" };

int partOf(const String& f)
{
    if (f.isEmpty() || f.startsWithChar('/') || f.contains("\\") || f.contains("//")) return -1; const auto dirs = StringArray::fromTokens(f, "/", ""); for (auto& d : dirs) if (d == "." || d == ".." || d.isEmpty()) return -1;
    if (f == "midi.xml") return Midi; if (f == settingsName || f == "uebung.xml" || f == coachName || f == knobsName) return Settings; if (f == "favoriten.txt" || f == "abgleich.txt" || f == "feinabgleich.txt") return Presets;
    if (dirs.size() < 2) return -1; const auto& top = dirs[0]; const auto& n = dirs[dirs.size() - 1]; if (top == "Presets" && n == ".reihenfolge") return Presets; if (n.startsWithChar('.')) return -1;
    if (top == "Presets" || (top == "Verlauf" && dirs.size() > 2)) return n.endsWithIgnoreCase(".glut") ? Presets : -1; if (dirs.size() > 2) return -1; if (top == "Klangprofile") return n.endsWithIgnoreCase(ToneProfile::extension) ? Presets : -1; if (top == "Pedalboards") return n.endsWith(".board") ? Presets : -1;
    if (top == "Setlists") return n.endsWith(".setlist") ? Lists : -1; if (top == "Songs") return n.endsWith(".song") ? Lists : -1; if (top == "Gitarren") return n.endsWith(".xml") ? Guitars : -1; return -1;
}
static bool isPreset(const String& n) { return n.startsWith("Presets/") && n.endsWithIgnoreCase(".glut"); }
// Verlauf eines Presets: "Verlauf/Bank/Name/", sonst leer. Kommt nur zurueck, wenn es zu diesem Preset hier keinen mehr gibt: sonst kaemen ausgeduennte Fassungen immer wieder
static String pastOf(const String& n) { return n.startsWith("Verlauf/") ? n.upToLastOccurrenceOf("/", true, false) : String(); }
static bool hasPast(const Files& f, const String& past) { const auto i = f.lower_bound(past); return i != f.end() && i->first.startsWith(past); }
// Uebungsverlauf: beim Zurueckholen kommen nur fehlende Durchgaenge dazu. Ersetzen wuerde alles loeschen, was seit der Sicherung geuebt wurde
static bool coachMore(const MemoryBlock& mine, const MemoryBlock& theirs) { return coach::Coach::joined(mine.toString(), theirs.toString()) != mine.toString(); }
// Lieber zu viel als zu wenig: ein neuer Eintrag mit einem dieser Woerter im Namen bleibt von selbst draussen
bool isPrivate(const String& k) { for (auto* w : { "tone3000", "handy", "schluessel", "geraete", "token", "kennwort", "passwort", "geheim", "sicherung" }) if (k.containsIgnoreCase(w)) return true; return false; }
static MemoryBlock block(const String& t) { return { t.toRawUTF8(), t.getNumBytesAsUTF8() }; }
static bool put(const File& f, const MemoryBlock& d) { return f.getParentDirectory().createDirectory().wasOk() && f.replaceWithData(d.getData(), d.getSize()); }
static MemoryBlock publicSettings(const XmlElement& x) { XmlElement e("Einstellungen"); StringPairArray a(false); std::map<String, String> m; for (int i = 0; i < x.getNumAttributes(); ++i) if (! isPrivate(x.getAttributeName(i))) m[x.getAttributeName(i)] = x.getAttributeValue(i); for (auto& [k, v] : m) e.setAttribute(k, v); return block(e.toString()); }

Files collect(const String& knobs)
{
    Files r; const auto root = library::root(); const auto add = [&](const File& f) { const auto n = f.getRelativePathFrom(root).replaceCharacter(File::getSeparatorChar(), '/'); if (partOf(n) < 0 || n == settingsName) return; MemoryBlock d; if (f.loadFileAsData(d)) r[n] = std::move(d); };
    for (auto* n : { "midi.xml", "uebung.xml", coachName, "favoriten.txt", "abgleich.txt", "feinabgleich.txt" }) if (const auto f = root.getChildFile(n); f.existsAsFile()) add(f);
    for (auto* n : { "Presets", "Verlauf", "Klangprofile", "Pedalboards", "Setlists", "Songs", "Gitarren" }) for (auto& f : root.getChildFile(n).findChildFiles(File::findFiles, true)) add(f);
    if (const auto x = parseXML(root.getChildFile(settingsName))) r[settingsName] = publicSettings(*x); if (knobs.isNotEmpty()) r[knobsName] = block(knobs); return r;
}
String mark(const Files& f)
{
    uint64 h = 14695981039346656037ull; const auto eat = [&](const void* d, size_t n) { for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const uint8*>(d)[i]) * 1099511628211ull; h = (h ^ 0xff) * 1099511628211ull; };
    for (auto& [n, d] : f) if (n != knobsName) { eat(n.toRawUTF8(), n.getNumBytesAsUTF8()); eat(d.getData(), d.getSize()); } return String::toHexString((int64) h);
}

File target(const File& dir, Time t, int kind) { return dir.getChildFile("Glutkern " + t.formatted("%Y-%m-%d %H-%M-%S") + kinds[kind] + ".zip"); }
bool parse(const File& f, Time& t, int& kind)
{
    const auto n = f.getFileName(); const String shape("Glutkern 0000-00-00 00-00-00"); if (n.length() < shape.length() + 4) return false; for (int i = 0; i < shape.length(); ++i) if (shape[i] == '0' ? ! CharacterFunctions::isDigit(n[i]) || n[i] > '9' : n[i] != shape[i]) return false;
    kind = -1; for (int k = 0; k < 3; ++k) if (n.substring(shape.length()) == String(kinds[k]) + ".zip") kind = k; if (kind < 0) return false; const auto num = [&](int at, int len) { return n.substring(at, at + len).getIntValue(); }; t = Time(num(9, 4), num(14, 2) - 1, num(17, 2), num(20, 2), num(23, 2), num(26, 2)); return true;
}
static std::vector<File> found(const File& dir)      // neueste zuerst
{
    std::vector<std::pair<int64, File>> v; for (auto& f : dir.findChildFiles(File::findFiles, false, "Glutkern *.zip")) { Time t; int k; if (parse(f, t, k)) v.emplace_back(t.toMilliseconds(), f); } std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first != b.first ? a.first > b.first : a.second.getFileName() > b.second.getFileName(); }); std::vector<File> r; for (auto& x : v) r.push_back(x.second); return r;
}
std::vector<File> spare(const std::vector<File>& all, Time now)
{
    std::vector<File> r; int n = 0; std::set<String> days, months; for (auto& f : all) { Time t; int k; if (! parse(f, t, k) || k == ByHand) continue; const double age = (now - t).inDays(); const bool day = days.insert(t.formatted("%Y-%m-%d")).second, month = months.insert(t.formatted("%Y-%m")).second; if (n++ >= 10 && ! (day && age < 30) && ! (month && age < 366)) r.push_back(f); } return r;
}
bool sameDisk(const File& dir)
{
    const auto n = dir.getFullPathName(); for (auto* w : { "/Mobile Documents/", "/CloudStorage/", "/Dropbox", "/OneDrive", "/Google Drive" }) if (n.contains(w)) return false; struct stat a {}, b {}; return stat(n.toRawUTF8(), &a) == 0 && stat(library::root().getFullPathName().toRawUTF8(), &b) == 0 && a.st_dev == b.st_dev;
}

bool write(const File& dir, const Files& files, int kind, Time t, File& made, String& problem)
{
    int64 size = 1 << 20; for (auto& [n, d] : files) size += (int64) d.getSize() + 400; if (const auto room = dir.getBytesFreeOnVolume(); room > 0 && room < size * 2 + (50 << 20)) { problem = T("Auf der Platte ist zu wenig Platz"); return false; }
    ZipFile::Builder z; const auto root = library::root(); XmlElement about("Sicherung"); about.setAttribute("format", 1); about.setAttribute("zeit", t.toISO8601(true)); about.setAttribute("inhalt", mark(files)); int n = 0; for (auto& [f, d] : files) n += isPreset(f); about.setAttribute("presets", n); Files all(files); all[aboutName] = block(about.toString());
    for (auto& [f, d] : all) { const auto src = root.getChildFile(f); z.addEntry(new MemoryInputStream(d, false), 6, f, src.existsAsFile() ? src.getLastModificationTime() : t); }
    const auto part = dir.getChildFile(temp + String::toHexString(Random::getSystemRandom().nextInt64())); const auto fail = [&] { part.deleteFile(); problem = T("Die Sicherung ließ sich nicht schreiben"); return false; };
    { FileOutputStream o(part); if (! o.openedOk() || ! z.writeToStream(o, nullptr)) return fail(); o.flush(); if (o.getStatus().failed()) return fail(); }
    { Files again; if (! read(part, again) || again != files) return fail(); }
    made = target(dir, t, kind); while (made.exists()) { t += RelativeTime(1.0); made = target(dir, t, kind); } return part.moveFileTo(made) || fail();
}
bool read(const File& f, Files& r, String* markOut)
{
    r.clear(); if (! f.existsAsFile()) return false; ZipFile z(f); bool about = false; int64 total = 0;
    for (int i = 0; i < z.getNumEntries(); ++i)
    {
        const auto* e = z.getEntry(i); const bool own = e->filename == aboutName; if (e->isSymbolicLink || (! own && partOf(e->filename) < 0)) continue; if (e->uncompressedSize < 0 || (total += e->uncompressedSize) > (256 << 20)) return false;      // eine fremde Datei darf den Speicher nicht fluten
        std::unique_ptr<InputStream> in(z.createStreamForEntry(i)); if (! in) return false; MemoryBlock d; in->readIntoMemoryBlock(d, (ssize_t) e->uncompressedSize + 1); if ((int64) d.getSize() != e->uncompressedSize) return false;
        if (own) { const auto x = parseXML(d.toString()); about = x && x->hasTagName("Sicherung") && x->getIntAttribute("format") == 1; if (about && markOut) *markOut = x->getStringAttribute("inhalt"); } else r[e->filename] = std::move(d);
    }
    return about;
}
static int presetsIn(const File& f) { ZipFile z(f); if (z.getEntry(aboutName) == nullptr) return -1; int n = 0; for (int i = 0; i < z.getNumEntries(); ++i) n += isPreset(z.getEntry(i)->filename); return n; }

// ---- Modelle und Boxen: nur dazulegen, nie loeschen
static bool mirror(const File& dir, const std::function<bool()>& stop)
{
    bool ok = true; const auto to = dir.getChildFile(mirrorName); for (auto& src : { library::models(), library::cabs() }) for (auto& f : src.findChildFiles(File::findFiles, true))
    {
        if (stop()) return ok; const auto n = f.getRelativePathFrom(src); const auto size = f.getSize(); if (f.isHidden() || n.startsWithChar('.') || size == 0) continue; const auto d = to.getChildFile(src.getFileName()).getChildFile(n); if (d.existsAsFile() && d.getSize() == size) continue;
        if (const auto room = dir.getBytesFreeOnVolume(); room > 0 && room < size + (50 << 20)) return false; const auto part = d.getSiblingFile(temp + String::toHexString(Random::getSystemRandom().nextInt64())); if (! d.getParentDirectory().createDirectory() || ! f.copyFileTo(part) || part.getSize() != size || ! part.moveFileTo(d)) { part.deleteFile(); ok = false; }
    }
    return ok;
}
// Modelle, die Presets aus der Sicherung brauchen und die hier fehlen: Quelle und Ziel
static std::map<String, File> lost(const Files& files, const File& dir)
{
    std::map<String, File> r; std::set<String> seen; std::map<String, File> have; bool listed = false;
    for (auto& [n, d] : files) if (isPreset(n)) if (const auto x = parseXML(d.toString())) if (const auto t = ValueTree::fromXml(*x); t.hasType("Glutkern"))
    {
        const auto p = std::make_unique<Patch>(Patch::fromTree(t)); for (auto& q : p->chain.slot) for (auto& f : { q.file, q.file2 })
        {
            if (q.type < 0 || q.type == TMatch || f.isEmpty() || ! seen.insert(f).second || library::resolve(f, library::folderOf(q.type)).existsAsFile()) continue; const auto src = dir.getChildFile(mirrorName).getChildFile(library::folderOf(q.type).getFileName()); const auto name = f.fromLastOccurrenceOf("/", false, false);
            if (! listed) { listed = true; for (auto& m : dir.getChildFile(mirrorName).findChildFiles(File::findFiles, true)) have.emplace(m.getFileName(), m); } if (const auto it = have.find(name); it != have.end() && it->second.isAChildOf(src)) r[it->second.getFullPathName()] = library::folderOf(q.type).getChildFile(it->second.getRelativePathFrom(src));
        }
    }
    return r;
}
bool Diff::any(int mask, bool missingOnly) const { if (! ok) return false; for (int i = 0; i < NumParts; ++i) if (mask >> i & 1) if (part[i].missing > 0 || (! missingOnly && part[i].changed > 0) || (i == Presets && models > 0)) return true; return false; }
}
using namespace backup;

// ---- Einstellungen
static const char* const oftenKeys[] { "aus", "stunde", "tag", "woche" };
void Backups::load() { if (loaded) return; loaded = true; const auto f = settings::get("sicherung_ordner"); dir = File::isAbsolutePath(f) ? File(f) : File(); withModels = settings::get("sicherung_modelle", "an") != "aus"; const auto o = settings::get("sicherung_takt", "stunde"); often = Hourly; for (int i = 0; i < 4; ++i) if (o == oftenKeys[i]) often = i; }
File Backups::folder() { load(); return dir; }
int Backups::every() { load(); return often; }
bool Backups::models() { load(); return withModels; }
void Backups::setEvery(int e) { load(); often = jlimit(0, 3, e); settings::set("sicherung_takt", oftenKeys[often]); check(); }
void Backups::setModels(bool on) { load(); withModels = on; settings::set("sicherung_modelle", on ? "an" : "aus"); }
String Backups::setFolder(const File& want)
{
    load(); if (! want.isDirectory()) return T("Der Ordner ist gerade nicht erreichbar"); if (want == library::root() || want.isAChildOf(library::root())) return T("Nimm einen Ordner außerhalb der Glutkern-Bibliothek"); auto f = want;
    if (f.getFileName() != "Glutkern-Sicherung" && found(f).empty() && f.getNumberOfChildFiles(File::findFilesAndDirectories | File::ignoreHiddenFiles) > 0) f = f.getChildFile("Glutkern-Sicherung"); if (! f.createDirectory()) return T("In diesen Ordner lässt sich nicht schreiben"); if (! f.hasWriteAccess()) return T("In diesen Ordner lässt sich nicht schreiben");
    dir = f; settings::set("sicherung_ordner", f.getFullPathName()); looked = 0; { const ScopedLock l(lock); s.list.clear(); s.diff = {}; ++s.revision; } say({}, false); refresh(); check(); return {};
}
// Regler, die zum Interface und zur Buehne gehoeren. Nur in der App: in einer DAW gehoeren sie dem Projekt.
static const int kept[] { GInCh, GInGain, GOutGain, GQuality, GAutoLvl, GLoopLvl, GHostSync, GSleep, GGate, GGateThr, GGateRel, GDenoise, GTunerMute, GMorphTime, GMorphAuto, GLoopFadeTime, GLoopThr, GLoopSnap, GBoostDb, GBoostMid, GBoostBass, GBoostPlace, GBoostHall, GBoostFade };
String Backups::knobs() const { if (! forceKnobs && p.wrapperType != AudioProcessor::wrapperType_Standalone) return {}; XmlElement x("Regler"); for (int g : kept) if (! p.boostOwn() || g < GBoostDb) x.setAttribute(GlutkernProcessor::globalId(g), String(p.globalNow(g), 3)); return x.toString(); }

// ---- Ablauf
void Backups::stop() { quit = true; pool.removeAllJobs(true, 20000); }
void Backups::wait() { while (pending > 0) Thread::sleep(2); tick(); while (pending > 0) Thread::sleep(2); }
Backups::State Backups::state() const { const ScopedLock l(lock); auto r = s; r.busy = pending > 0; return r; }
void Backups::say(const String& t, bool w) { const ScopedLock l(lock); s.note = t; s.warning = w; ++s.revision; }
void Backups::job(std::function<void()> f) { if (quit) return; ++pending; pool.addJob([this, f = std::move(f)] { if (! quit) f(); --pending; }); }
void Backups::list(const File& d)
{
    std::map<File, Entry> old; { const ScopedLock l(lock); for (auto& e : s.list) old[e.file] = e; } std::vector<Entry> v; for (auto& f : found(d)) { if (quit) return; if (const auto it = old.find(f); it != old.end() && it->second.presets >= 0) { v.push_back(it->second); continue; } Entry e; e.file = f; parse(f, e.time, e.kind); e.presets = presetsIn(f); v.push_back(e); } const ScopedLock l(lock); s.list = std::move(v); ++s.revision;
}
void Backups::refresh() { const auto d = folder(); if (d == File()) return; job([this, d] { if (! d.isDirectory()) { say(T("Der Ordner ist gerade nicht erreichbar"), true); return; } list(d); }); }
bool Backups::save(const File& d, const Files& files, int kind, bool models, bool force, const File& spared)
{
    if (! d.isDirectory()) { say(T("Der Ordner ist gerade nicht erreichbar"), true); return false; }      // nie selbst anlegen: eine nicht angesteckte Platte bekaeme sonst einen Ordner auf dem Mac
    static std::mutex here; const std::lock_guard<std::mutex> g(here); InterProcessLock one("Glutkern-Sicherung-" + String::toHexString(library::root().getFullPathName().hashCode64())); if (! one.enter(kind == Auto ? 0 : 20000)) { if (kind != Auto) say(T("Gerade sichert schon ein anderes Glutkern"), true); return false; }
    for (auto& f : d.findChildFiles(File::findFiles, false, String(temp) + "*")) if ((Time::getCurrentTime() - f.getLastModificationTime()).inHours() > 1) f.deleteFile();      // Rest eines abgebrochenen Schreibens
    bool all = true; if (models) all = mirror(d, [this] { return quit.load(); }); const auto had = found(d); const auto now = clock(); const auto warn = [&] { say(T("Gesichert, aber nicht alle Modelle und Boxen ließen sich kopieren"), true); };
    if (! force && ! had.empty()) { Files f; String m; if (read(had[0], f, &m) && m == mark(files) && (kind != Before || f == files)) { if (all) say(T("Seit der letzten Sicherung hat sich nichts geändert"), false); else warn(); list(d); return true; } }
    File made; String why; if (! write(d, files, kind, now, made, why)) { say(why, true); return false; } for (auto& f : spare(found(d), now)) if (f != spared) f.deleteFile(); if (all) say(T("Gesichert") + ": " + made.getFileName(), false); else warn(); list(d); return true;
}
void Backups::now(int kind) { const auto d = folder(); if (d == File()) { say(T("Wähle zuerst einen Ordner"), true); return; } job([this, d, kind, k = knobs(), m = models()] { looked = clock().toMilliseconds(); save(d, collect(k), kind, m, true); }); }
void Backups::tick()
{
    { Back b; { const ScopedLock l(lock); if (back.ready) b = std::exchange(back, {}); } if (b.ready) finish(b); }
    if (! automatic || quit) return; const auto t = Time::getMillisecondCounter(); if (nextCheck != 0 && int32(t - nextCheck) < 0) return; const bool first = nextCheck == 0; nextCheck = jmax((uint32) 1, t + 60000); if (first && ! loaded) return;      // nicht gleich beim Start, da ist genug los
    loaded = false; if (! running() || pending > 0) return;      // neu lesen: eine andere Instanz kann den Ordner geaendert haben
    job([this, d = dir, e = often, m = withModels, k = knobs()]
    {
        if (! d.isDirectory()) { say(T("Der Ordner ist gerade nicht erreichbar"), true); return; } const auto now = clock(); auto last = looked.load(); if (const auto f = found(d); ! f.empty()) { Time x; int q; parse(f[0], x, q); if (x <= now) last = jmax(last, x.toMilliseconds()); }
        const Time was(last); const bool due = last == 0 || (e == Hourly ? (now - was).inMinutes() >= 60 : e == Daily ? now.formatted("%Y%m%d") != was.formatted("%Y%m%d") : (now - was).inDays() >= 7); if (due && save(d, collect(k), Auto, m, false)) looked = now.toMilliseconds();
    });
}

// ---- Vergleichen und zurueckholen
Diff Backups::diffOf(const File& zip, const File& d, const String& k) const
{
    Diff r; r.file = zip; Files then; if (! read(zip, then)) return r; const auto now = collect(k); r.ok = true; std::set<String> pasts;
    for (auto& [n, data] : then) { if (n == knobsName && k.isEmpty()) continue; auto& c = r.part[partOf(n)]; if (const auto past = pastOf(n); past.isNotEmpty()) { if (! hasPast(now, past) && pasts.insert(past).second) { ++c.missing; c.names.addIfNotAlreadyThere(past.dropLastCharacters(1).fromLastOccurrenceOf("/", false, false)); } continue; } const auto it = now.find(n); if (it != now.end() && it->second == data) continue; if (n == coachName) { if (it == now.end() || coachMore(it->second, data)) { ++c.missing; c.names.addIfNotAlreadyThere(T("Übungs-Coach")); } continue; } ++(it == now.end() ? c.missing : c.changed); const auto f = n.fromLastOccurrenceOf("/", false, false); c.names.addIfNotAlreadyThere(n.endsWith(".reihenfolge") ? T("Reihenfolge") : partOf(n) == Guitars ? [&] { const auto x = parseXML(data.toString()); return x ? x->getStringAttribute("name", f) : f; }() : f.upToLastOccurrenceOf(".", false, false)); }
    r.models = (int) lost(then, d).size(); return r;
}
void Backups::compare(const File& zip) { const auto d = folder(); { const ScopedLock l(lock); s.diff = {}; ++s.revision; } if (zip == File()) return; job([this, zip, d, k = knobs()] { auto r = diffOf(zip, d, k); const ScopedLock l(lock); s.diff = std::move(r); ++s.revision; }); }
void Backups::restore(const File& zip, int parts, bool missingOnly)
{
    const auto d = folder(); if (pending > 0) return; if (p.guitars.session && (parts >> Guitars & 1)) { say(T("Beende zuerst die Messung der Gitarre"), true); return; }
    job([this, zip, d, parts, missingOnly, k = knobs(), m = models()]
    {
        Files then; if (! read(zip, then)) { say(T("Diese Sicherung ist nicht lesbar"), true); return; } const auto now = collect(k); if (! save(d, now, Before, m, false, zip)) return;      // erst den jetzigen Stand sichern, sonst passiert nichts
        Back b; b.parts = parts; std::map<String, Time> times; { ZipFile z(zip); for (int i = 0; i < z.getNumEntries(); ++i) times[z.getEntry(i)->filename] = z.getEntry(i)->fileTime; }
        for (auto& [n, data] : then)
        {
            const int part = partOf(n); if (! (parts >> part & 1)) continue; const auto it = now.find(n); if (it != now.end() && (n == coachName ? ! coachMore(it->second, data) : missingOnly || it->second == data)) continue; if (n == knobsName && k.isEmpty()) continue;
            if (const auto past = pastOf(n); past.isNotEmpty() && (hasPast(now, past) || library::root().getChildFile(n).exists())) continue; if (part == Midi || part == Settings || n == "favoriten.txt") { b.files[n] = data; continue; }      // haelt Glutkern im Speicher: das uebernimmt finish() im Nachrichten-Thread
            const auto f = library::root().getChildFile(n); const bool glut = isPreset(n); if (glut) history::keep(f); if (! put(f, data)) { ++b.failed; continue; } f.setLastModificationTime(times[n]); if (glut) { history::keep(f); b.presets.add(f.getFullPathName()); } ++b.count;
        }
        if (parts >> Presets & 1) for (auto& [from, to] : lost(then, d)) { to.getParentDirectory().createDirectory(); if (! to.exists() && File(from).copyFileTo(to)) ++b.count; else ++b.failed; }
        b.ready = true; const ScopedLock l(lock); back = std::move(b);
    });
}
void Backups::finish(Back& b)
{
    const auto root = library::root(); for (auto& [n, d] : b.files)
    {
        if (n == settingsName)
        {
            const auto x = parseXML(d.toString()); if (! x) { ++b.failed; continue; } auto mine = parseXML(root.getChildFile(settingsName)); if (! mine) mine = std::make_unique<XmlElement>("Einstellungen"); for (int i = 0; i < x->getNumAttributes(); ++i) if (! isPrivate(x->getAttributeName(i))) mine->setAttribute(x->getAttributeName(i), x->getAttributeValue(i)); if (mine->writeTo(root.getChildFile(settingsName))) ++b.count; else ++b.failed;
        }
        else if (n == knobsName) { if (const auto x = parseXML(d.toString())) { for (int g : kept) if (const auto* id = GlutkernProcessor::globalId(g); x->hasAttribute(id) && (! p.boostOwn() || g < GBoostDb)) p.setGlobal(g, float(x->getDoubleAttribute(id))); ++b.count; } }
        else if (n == coachName) { const auto f = root.getChildFile(n); if (put(f, block(coach::Coach::joined(f.loadFileAsString(), d.toString())))) ++b.count; else ++b.failed; }
        else if (put(root.getChildFile(n), d)) ++b.count; else ++b.failed;
    }
    p.libraryRestored(b.files.count("midi.xml") > 0, b.files.count(settingsName) > 0, b.files.count("uebung.xml") > 0, b.presets);
    const auto t = b.failed > 0 ? T("Nicht alles ließ sich zurückholen. Fehlgeschlagen:") + " " + String(b.failed) : T("Zurückgeholt. Der Stand von eben liegt als eigene Sicherung im Ordner."); const bool bad = b.failed > 0; File zip; { const ScopedLock l(lock); zip = s.diff.file; } job([this, d = dir, t, bad] { list(d); say(t, bad); }); if (zip != File()) compare(zip);
}
