// Video-Aufnahme: kuenstlicher Blitz und Klick, die Datei wieder einlesen und den Versatz messen. Echte Kamera und echtes Interface bleiben aus.
// GlutkernTests video <Modelle> [kurz|lang|abbruch|seite|last] | videobild <Modelle> <Ordner> <Sprache>
#pragma once
#include "../Source/VideoView.h"
#include "videolesen.h"
namespace videotest
{
using video::Recorder;
struct Falsch : kamera::System
{
    struct Cam : kamera::Kamera { Falsch& s; kamera::Empfaenger* e; Cam(Falsch& f, kamera::Empfaenger* z) : s(f), e(z) { ++s.an; } ~Cam() override { --s.an; const std::lock_guard<std::mutex> l(s.m); if (s.ziel == e) s.ziel = nullptr; } };
    kamera::System* echt = kamera::system(); kamera::Freigabe darf = kamera::Freigabe::Ja; bool da = true; std::atomic<int> an { 0 }; int gefragt = 0; std::mutex m; kamera::Empfaenger* ziel = nullptr;
    Falsch() { kamera::system() = this; } ~Falsch() override { kamera::system() = echt; }
    kamera::Freigabe freigabe() override { return darf; } void fragen(std::function<void()> f) override { ++gefragt; darf = kamera::Freigabe::Ja; f(); } void einstellungen() override {}
    std::vector<kamera::Geraet> geraete() override { return da ? std::vector<kamera::Geraet> { { "a", "Testkamera" }, { "b", "Zweite Kamera" } } : std::vector<kamera::Geraet>(); }
    std::unique_ptr<kamera::Kamera> oeffnen(const std::string&, kamera::Empfaenger& e) override { if (! da) return nullptr; { const std::lock_guard<std::mutex> l(m); ziel = &e; } return std::make_unique<Cam>(*this, &e); }
    std::unique_ptr<kamera::Datei> datei(const std::string& p, int w, int h, std::string& f) override { return echt->datei(p, w, h, f); } double wandler(const std::string&, bool) override { return 0; } bool verkleinern(const kamera::Bild& b, uint8_t* d, int w, int h, int st) override { return echt->verkleinern(b, d, w, h, st); }
    void gib(const kamera::Bild& b, int64 ns) { const std::lock_guard<std::mutex> l(m); if (ziel) ziel->bild(b, ns); } void weg() { const std::lock_guard<std::mutex> l(m); if (ziel) ziel->verloren({}); }
};
static kamera::Bild flaeche(int w, int h, int v) { return kamera::machBild(w, h, [&](uint8_t* d, int st) { for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { auto* q = d + y * st + x * 4; q[0] = q[1] = q[2] = (uint8_t) v; q[3] = 255; } }); }

// Eine Buehne mit eigener Uhr: Interface mit abweichendem Takt, Kamera mit 30 Bildern je Sekunde
struct Buehne : AudioPlayHead
{
    Falsch cam; GlutkernProcessor p; std::atomic<int64> jetzt { 5'000'000'000'000 }; double sr, ppm; int block; double weg, zittern; bool stempel = true, tonAn = true; int64 stempelNs = 0; double tonZeit = 0; int kette = 0; kamera::Bild dunkel, hell; Random rn { 3 }; std::vector<double> klicks; double hostBis = 0; int64 bildNr = 0;
    std::vector<int64> blitze; int64 t0;
    Optional<PositionInfo> getPosition() const override { PositionInfo i; if (stempel) i.setHostTimeNs((uint64_t) stempelNs); return i; }
    Buehne(double rate, double drift, int n, double umlauf = 0.012, double jit = 20e-6, int w = 320, int h = 180) : sr(rate), ppm(drift), block(n), weg(umlauf), zittern(jit), dunkel(flaeche(w, h, 12)), hell(flaeche(w, h, 235)), t0(jetzt)
    {
        p.enableVideo(); p.video->clock = [this] { return jetzt.load(); }; laden(); p.setPlayHead(this);
    }
    ~Buehne() override { p.setPlayHead(nullptr); if (p.video) p.video->shut(); }
    void laden()      // stellt die Kette ein und misst ihre eigene Verzoegerung
    {
        p.prepareToPlay(sr, block); empty(p); for (int g : { GDenoise, GGate, GSleep, GAutoLvl, GBoost }) p.setGlobal(g, 0); p.waitBuilt(); p.update(); MidiBuffer mb; AudioBuffer<float> b(2, block); int best = 0; float top = 0; const int at = int(sr) / block * block; for (int i = 0; i < int(sr * 1.5); i += block) { b.clear(); if (i == at) puls(b, 0); p.processBlock(b, mb); for (int k = 0; k < block; ++k) if (const float v = std::abs(b.getSample(0, k)); v > top) { top = v; best = i + k; } } kette = best - at; if (top < 0.1f) check(false, "Klick kommt durch die Kette", String(top)); setzen();
    }
    void setzen() { p.video->shiftHost = -int64((weg + kette / sr) * 1e9); p.video->shiftNow = -int64((weg * 0.5 + kette / sr) * 1e9); }
    void puls(AudioBuffer<float>& b, double at) { for (int c = 0; c < 2; ++c) for (int k = 0; k < b.getNumSamples(); ++k) { const double x = (k - at) / (sr * 0.00015); b.addSample(c, k, float(0.6 * std::exp(-x * x))); } }
    double sek(int64 ns) const { return double(ns - t0) * 1e-9; }
    void ton(double bis)      // rechnet alle Bloecke, deren Eingang bis zu dieser Zeit reicht
    {
        const double len = block / (sr * (1 + ppm * 1e-6)); MidiBuffer mb; AudioBuffer<float> b(2, block); for (; tonZeit + len <= bis; tonZeit += len)
        {
            if (! tonAn) continue; b.clear(); for (double k : klicks) if (const double x = (k - tonZeit) / len * block; x > -40 && x < block + 40) puls(b, x); const double j = zittern * rn.nextDouble(); stempelNs = t0 + int64((tonZeit + weg + j) * 1e9); if (! stempel) jetzt = t0 + int64((tonZeit + weg * 0.5 + j) * 1e9); p.processBlock(b, mb);
        }
    }
    void warte() { for (int i = 0; i < 4000 && p.video->backlog() > 0; ++i) Thread::sleep(i < 50 ? 0 : 1); }
    void lauf(double sekunden, double blitzAlle = 0)      // laesst die Zeit laufen, Blitz und Klick genau auf einem Bild
    {
        const int64 n = int64(sekunden * 30); for (int64 i = 0; i < n; ++i, ++bildNr)
        {
            const int64 bt = t0 + bildNr * 1000000000 / 30; const int every = roundToInt(blitzAlle * 30); if (every > 0) { if ((bildNr + 6) % every == 0) klicks.push_back(sek(t0 + (bildNr + 6) * 1000000000 / 30)); if (klicks.size() > 4) klicks.erase(klicks.begin()); }
            const bool on = every > 0 && bildNr % every < 3; if (on && bildNr % every == 0) blitze.push_back(bt); ton(sek(bt) + 0.030); jetzt = bt + 30000000; cam.gib(on ? hell : dunkel, bt); warte();
        }
    }
    void auf() { p.video->open(); lauf(3); }      // die Seite ist eine Weile offen, bevor aufgenommen wird
    void rec() { p.video->record(); lauf(0.2); }
    File aus() { p.video->stop(); for (int i = 0; i < 400 && p.video->recording(); ++i) { lauf(1.0 / 30); Thread::sleep(1); } return p.video->saved(); }
};
struct Mass { int n = 0; double mitte = 0, schlimm = 0, anfang = 0, ende = 0; std::vector<double> alle; };
static Mass messen(const Gelesen& g)      // Klick minus Blitz in ms
{
    Mass m; bool was = true; for (auto& [t, v] : g.bilder)
    {
        const bool on = v > 0.5f; if (on && ! was) { const int a = jmax(0, int((t - g.tonAb - 0.3) * 48000)), b = jmin((int) g.ton.size(), int((t - g.tonAb + 0.3) * 48000)); int at = -1; float top = 0.05f; for (int i = a; i < b; ++i) if (std::abs(g.ton[(size_t) i]) > top) { top = std::abs(g.ton[(size_t) i]); at = i; } if (at >= 0) { m.alle.push_back((g.tonAb + at / 48000.0 - t) * 1000); } else m.alle.push_back(999); } was = on;
    }
    m.n = (int) m.alle.size(); if (m.n == 0) return m; for (double d : m.alle) { m.mitte += d / m.n; if (std::abs(d) > std::abs(m.schlimm)) m.schlimm = d; } m.anfang = m.alle.front(); m.ende = m.alle.back(); return m;
}
static String sag(const Mass& m) { return String(m.n) + " Blitze, Mitte " + String(m.mitte, 3) + " ms, Anfang " + String(m.anfang, 3) + ", Ende " + String(m.ende, 3) + ", hoechstens " + String(m.schlimm, 3); }
static Gelesen lies(const File& f) { auto g = videoLesen(f.getFullPathName().toStdString()); if (! g.ok) std::cout << "     " << g.fehler << "\n"; return g; }
static bool heil(const Gelesen& g) { return g.ok && g.codec.find("avc1") != std::string::npos && g.codec.find("aac ") != std::string::npos && ! g.bilder.empty(); }

static void probe(const String& name, Buehne& b, double sekunden, double grenze = 1.0)
{
    b.auf(); b.rec(); const auto w0 = Time::getMillisecondCounter(); b.lauf(sekunden, 2); const double tempo = b.p.video->drift(); const auto f = b.aus(); const auto g = lies(f); const auto m = messen(g); std::cout << "     " << name << ": " << sag(m) << "; " << String(g.dauer, 2) << " s, " << (int) g.bilder.size() << " Bilder, Takt " << String(tempo, 1) << " ppm (gestellt " << String(b.ppm, 1) << "), Rechenzeit " << String((Time::getMillisecondCounter() - w0) / 1000.0, 1) << " s, " << File::descriptionOfSizeInBytes(f.getSize()) << "\n";
    check(heil(g), name + ": H.264 und AAC", String(g.codec)); check(m.n >= int(sekunden / 2) - 1 && std::abs(m.schlimm) < grenze, name + ": Blitz und Klick zusammen", sag(m)); check(std::abs(double(g.ton.size()) / 48000 - g.dauer) < 0.05, name + ": Ton so lang wie das Bild", String(g.ton.size() / 48000.0, 3) + " / " + String(g.dauer, 3)); check(b.p.video->dropped() == 0, name + ": kein Bild verloren"); f.deleteFile();
}
static void kurz()
{
    {   // Umrechner allein: Sinus bleibt sauber, obwohl der Takt nachgeregelt wird
        for (double sr : { 44100.0, 48000.0, 96000.0 }) { video::Follower f; std::vector<float> x, o; double t = 1; int64 s = 0; Random r(1); const double real = sr * 1.0002; const auto go = [&](double secs) { for (const double e = t + secs; t < e; t += 128 / real) { x.resize(256); for (int i = 0; i < 128; ++i, ++s) x[size_t(i) * 2] = x[size_t(i) * 2 + 1] = 0.5f * float(std::sin(MathConstants<double>::twoPi * 997 * double(s) / sr)); const int64 h = int64((t + 20e-6 * r.nextDouble()) * 1e9); f.feed({ 128, sr, h, h }, x.data(), 0, 0); f.render(o, std::numeric_limits<int64>::max()); } }; go(20); o.clear(); f.anchor(int64((t - 0.5) * 1e9), 0, 0); go(2);
            const size_t n = 48000, at = 24000; const double w = MathConstants<double>::twoPi * 997 * 1.0002 / 48000; double a = 0, b = 0, m = 0, c = 0, d = 0, e = 0; for (size_t i = 0; i < n; ++i) { const double y = o[(at + i) * 2], q = std::sin(w * double(i)), u = std::cos(w * double(i)); a += q * q; b += u * u; m += q * u; c += y * q; d += y * u; e += y * y; } const double det = a * b - m * m, fit = (c * (c * b - d * m) + d * (d * a - c * m)) / det, thd = 10 * std::log10(jmax(0.0, e - fit) / e + 1e-15); check(o.size() > (n + at) * 2 && thd < -70 && std::abs(f.drift() - 200) < 5, "Umrechnen von " + String(sr / 1000, 1) + " kHz: Rest unter dem Ton", String(thd, 1) + " dB, Takt " + String(f.drift(), 1) + " ppm"); }
    }
    { Buehne b(48000, 0, 64); probe("48 kHz, 64 Samples", b, 20); } { Buehne b(44100, 120, 256); probe("44,1 kHz, 256 Samples, +120 ppm", b, 20); } { Buehne b(96000, -300, 512); probe("96 kHz, 512 Samples, -300 ppm", b, 20); }
    { Buehne b(48000, 50, 128, 0.180); probe("180 ms Umlauf (Bluetooth)", b, 10); } { Buehne b(48000, 80, 128, 0.012, 0.001); b.stempel = false; probe("Geraet ohne Zeitstempel, 1 ms ungenau", b, 20, 3.0); }
    {   // Audio-Thread: Mitschneiden belegt keinen Speicher, auch wenn niemand abholt
        video::Tap t; t.arm(true); std::vector<float> x(256, 0.1f); malloc_logger = [](uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if ((type & 6) != 0 && pthread_self() == rawtest::watchedThread.load()) ++rawtest::allocs; }; rawtest::allocs = 0; rawtest::watchedThread = pthread_self(); for (int i = 0; i < 3000; ++i) t.push(x.data(), x.data(), 256, 48000, 1, 1); const int got = rawtest::allocs; void* volatile z = std::malloc(100); const bool wach = rawtest::allocs == got + 1; rawtest::watchedThread = nullptr; std::free(z); malloc_logger = nullptr; check(wach && got == 0 && t.lost == (3000 - t.waiting()) * 256 && t.waiting() > 1000, "Audio-Thread holt keinen Speicher, voller Puffer verwirft nur", String(got) + ", verworfen " + String(t.lost.load()));
    }
    {   // Versatz von Hand
        Buehne b(48000, 0, 128); b.p.video->setOffset(50); b.auf(); b.rec(); b.lauf(6, 2); const auto f = b.aus(); const auto m = messen(lies(f)); check(m.n >= 2 && std::abs(m.mitte + 50) < 1, "Bild-Versatz +50 ms zeigt das Bild 50 ms spaeter", sag(m)); b.p.video->setOffset(0); f.deleteFile();
    }
    {   // Interface im Lauf gewechselt: 48 kHz, 0,8 s Pause, dann 44,1 kHz mit anderem Umlauf
        Buehne b(48000, 100, 128); b.auf(); b.rec(); b.lauf(8, 2); b.tonAn = false; b.lauf(0.8, 2); const double an = b.tonZeit; b.sr = 44100; b.ppm = -80; b.block = 256; b.weg = 0.025; b.p.setPlayHead(nullptr); b.p.video->tap.arm(false); b.laden(); b.p.video->tap.arm(true); b.p.setPlayHead(&b); b.tonZeit = an; b.tonAn = true; b.lauf(10, 2); const auto f = b.aus(); const auto g = lies(f); auto m = messen(g); int gut = 0; for (double d : m.alle) gut += std::abs(d) < 1; check(heil(g) && gut >= m.n - 1 && std::abs(m.ende) < 1, "Interface und Samplerate mitten in der Aufnahme gewechselt", sag(m)); f.deleteFile();
    }
    {   // Aussetzer: 3000 Samples fehlen
        Buehne b(48000, 30, 128); b.auf(); b.rec(); b.lauf(6, 2); b.tonZeit += 3000 / 48000.0; b.lauf(8, 2); const auto f = b.aus(); const auto m = messen(lies(f)); check(m.n >= 6 && std::abs(m.schlimm) < 1, "Aussetzer verschiebt nichts", sag(m)); f.deleteFile();
    }
}
static void sicherung()
{
    Buehne b(48000, 0, 128); b.p.video->setOffset(0); settings::set("video_versatz", "40"); settings::set("video_kamera", "zweite"); b.p.libraryRestored(false, true, false, {}); check(b.p.video->offset() == 40 && b.p.video->chosen() == "zweite" && b.cam.an == 0 && b.cam.gefragt == 0, "Zurueckgeholte Einstellungen gelten sofort, Kamera bleibt aus"); b.p.video->setOffset(0); settings::set("video_kamera", {});
}
static void lang() { Buehne b(44100, 180, 128); probe("20 Minuten, 44,1 kHz, +180 ppm", b, 1200); }      // ohne Ausgleich waeren es am Ende 216 ms

static void abbruch()
{
    const auto dir = Recorder::folder(); const auto count = [&] { return dir.getNumberOfChildFiles(File::findFiles, "*.mp4"); };
    { Buehne b(48000, 0, 128); check(b.cam.an == 0, "Kamera aus, solange die Seite zu ist"); b.auf(); check(b.cam.an == 1, "Kamera an, wenn sie offen ist"); b.rec(); b.lauf(4, 2); const int n = count(); b.p.video->shut(); check(b.cam.an == 0 && ! b.p.video->recording(), "Schliessen waehrend der Aufnahme: Kamera aus"); const auto f = b.p.video->saved(); const auto g = lies(f); const auto m = messen(g); check(count() == n && heil(g) && g.dauer > 3.9 && std::abs(m.schlimm) < 1, "und die Datei ist fertig", String(g.dauer, 2) + " s, " + sag(m)); f.deleteFile(); }
    { File f; { auto b = std::make_unique<Buehne>(48000, 0, 128); b->auf(); b->rec(); b->lauf(3, 2); f = b->p.video->file(); check(f.existsAsFile(), "Datei entsteht beim Aufnehmen"); } const auto g = lies(f); check(heil(g) && g.dauer > 2.9, "Glutkern beenden waehrend der Aufnahme", String(g.dauer, 2) + " s"); f.deleteFile(); }
    { Buehne b(48000, 0, 128); b.auf(); b.p.video->record(); b.p.video->shut(); check(b.p.video->saved() == File() && ! b.p.video->recording(), "Schliessen, bevor das erste Bild da ist: keine Datei"); }
    { Buehne b(48000, 0, 128); b.auf(); b.rec(); b.lauf(4, 2); b.cam.weg(); for (int i = 0; i < 400 && b.p.video->recording(); ++i) { b.ton(b.tonZeit + 0.01); Thread::sleep(5); } b.p.video->tick(); const auto f = b.p.video->saved(); const auto g = lies(f); check(b.p.video->problem() == Recorder::CameraLost && b.cam.an == 0 && heil(g) && g.dauer > 3.9, "Kamera abgezogen: bis dahin gesichert", String(g.dauer, 2) + " s"); for (int i = 0; i < 31; ++i) b.p.video->tick(); check(b.cam.an == 1, "Kamera kommt wieder, wenn sie da ist"); f.deleteFile(); }
    { Buehne b(48000, 0, 128); b.auf(); b.rec(); b.lauf(3, 2); for (int i = 0; i < 40; ++i) { b.jetzt = b.jetzt + 100000000; b.ton(b.sek(b.jetzt)); b.warte(); Thread::sleep(6); } for (int i = 0; i < 300 && b.p.video->recording(); ++i) Thread::sleep(5); const auto f = b.p.video->saved(); const auto g = lies(f); check(b.p.video->problem() == Recorder::NoPicture && heil(g) && g.dauer < 4, "Kamera haengt: Aufnahme endet beim letzten Bild", String(g.dauer, 2) + " s"); f.deleteFile(); }
    { Buehne b(48000, 0, 128); b.auf(); b.p.video->needToStart = std::numeric_limits<int64>::max(); const int n = count(); b.rec(); check(b.p.video->problem() == Recorder::DiskFull && count() == n && ! b.p.video->recording(), "Platte voll vor dem Start: keine Datei"); b.p.video->needToStart = 0; b.rec(); b.lauf(2, 2); check(b.p.video->rolling(), "danach geht es wieder"); b.p.video->needToGo = std::numeric_limits<int64>::max(); for (int i = 0; i < 300 && b.p.video->recording(); ++i) { b.lauf(1.0 / 30); Thread::sleep(10); } const auto f = b.p.video->saved(); const auto g = lies(f); check(b.p.video->problem() == Recorder::DiskFull && heil(g), "Platte voll im Lauf: Datei sauber beendet", String(g.dauer, 2) + " s"); f.deleteFile(); }
    { const auto weg = dir.getSiblingFile("Videos-weg"); if (dir.exists()) dir.moveFileTo(weg); dir.replaceWithText("x"); Buehne b(48000, 0, 128); b.auf(); b.rec(); b.lauf(0.3); check(b.p.video->problem() == Recorder::CannotCreate && ! b.p.video->recording(), "Ordner nicht beschreibbar: Meldung", b.p.video->detail()); dir.deleteFile(); if (weg.exists()) weg.moveFileTo(dir); }
    { Buehne b(48000, 0, 128); b.tonAn = false; b.auf(); b.rec(); b.lauf(4); const auto f = b.aus(); const auto g = lies(f); float top = 0; for (float x : g.ton) top = jmax(top, std::abs(x)); check(heil(g) && g.dauer > 3.9 && std::abs(double(g.ton.size()) / 48000 - g.dauer) < 0.05 && top < 0.001f, "Ohne Audiogeraet: Bild mit Stille", String(g.dauer, 2) + " s"); f.deleteFile(); }
    { Buehne b(48000, 0, 128); b.auf(); b.rec(); b.lauf(14, 2); Thread::sleep(500); const auto f = b.p.video->file(), k = f.getSiblingFile("Absturz.mp4"); f.copyFileTo(k); const auto g = lies(k); check(g.ok && g.dauer > 4, "Absturz mitten in der Aufnahme: Datei bleibt abspielbar", String(g.dauer, 1) + " von 14 s"); k.deleteFile(); b.aus().deleteFile(); }
    {   // Freigabe
        Buehne b(48000, 0, 128); b.cam.darf = kamera::Freigabe::Nein; b.p.video->open(); b.p.video->record(); check(b.p.video->problem() == Recorder::Denied && b.cam.an == 0 && ! b.p.video->recording(), "Verweigert: Meldung, Kamera bleibt aus"); b.cam.darf = kamera::Freigabe::Ja; for (int i = 0; i < 31; ++i) b.p.video->tick(); check(b.cam.an == 1 && b.p.video->problem() == Recorder::None, "In den Systemeinstellungen erlaubt: geht ohne Neustart weiter"); b.p.video->shut();
        b.cam.darf = kamera::Freigabe::Offen; b.p.video->open(); check(b.p.video->asking() && b.cam.gefragt == 1 && b.cam.an == 0, "Beim ersten Mal wird gefragt"); MessageManager::getInstance()->runDispatchLoopUntil(60); check(b.cam.an == 1 && ! b.p.video->asking(), "und danach geht die Kamera an"); b.p.video->shut(); b.cam.da = false; b.p.video->open(); check(b.p.video->problem() == Recorder::NoCamera, "Keine Kamera: Meldung");
    }
}
// Gemaltes Kamerabild fuer die Seite
static kamera::Bild szene(int w, int h)
{
    Image i(Image::ARGB, w, h, true, SoftwareImageType()); { Graphics g(i); const float W = float(w), H = float(h); g.setGradientFill(ColourGradient(Colour(0xff4a3a30), W * 0.3f, 0, Colour(0xff15110f), W, H, true)); g.fillAll(); g.setColour(Colour(0xff2b2420)); g.fillRoundedRectangle(W * 0.06f, H * 0.42f, W * 0.24f, H * 0.5f, 12); g.setColour(Colour(0xff8a7a60)); g.fillRoundedRectangle(W * 0.075f, H * 0.53f, W * 0.21f, H * 0.36f, 6);
        g.setColour(Colour(0xffc79a78)); g.fillEllipse(W * 0.52f, H * 0.08f, W * 0.13f, H * 0.27f); g.setColour(Colour(0xff34506a)); g.fillRoundedRectangle(W * 0.44f, H * 0.36f, W * 0.30f, H * 0.7f, 60); g.addTransform(AffineTransform::rotation(-0.30f, W * 0.56f, H * 0.68f)); g.setColour(Colour(0xff6b4a2c)); g.fillRect(W * 0.56f, H * 0.655f, W * 0.40f, H * 0.045f); g.setColour(Colour(0xffa3301f)); g.fillEllipse(W * 0.40f, H * 0.53f, W * 0.22f, H * 0.30f); g.setColour(Colour(0xfff0e6d0)); g.fillRoundedRectangle(W * 0.46f, H * 0.62f, W * 0.11f, H * 0.10f, 8); }
    const Image::BitmapData d(i, Image::BitmapData::readOnly); return kamera::machBild(w, h, [&](uint8_t* o, int st) { for (int y = 0; y < h; ++y) std::memcpy(o + y * st, d.getLinePointer(y), (size_t) w * 4); });
}
static void seite(const File& bilder, const String& la)
{
    settings::set("sprache", la); lang::set(lang::indexOf(la)); { GlutkernProcessor p; std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); check(p.video == nullptr && ! moreLabels(dynamic_cast<GlutkernEditor*>(e.get())->view().header).contains(T("Video-Aufnahme …")), "Im Plugin gibt es die Seite nicht: " + la); p.perform(action::VideoRecord); dynamic_cast<GlutkernEditor*>(e.get())->step(); check(p.video == nullptr, "und die MIDI-Funktion tut dort nichts: " + la); }
    Buehne b(48000, 0, 128); auto& p = b.p; p.presetName = "Twin Guitars"; std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); auto* ed = dynamic_cast<GlutkernEditor*>(e.get()); auto& v = ed->view(); const auto bild = szene(1280, 720); b.dunkel = bild; auto& q = *v.videoPage;
    const auto step = [&](int n = 3) { for (int i = 0; i < n; ++i) { p.update(); ed->step(); } }; const auto snap = [&](const String& n) { step(); if (bilder == File()) return; bilder.createDirectory(); const auto f = bilder.getChildFile("video-" + la + "-" + n + ".png"); f.deleteFile(); FileOutputStream o(f); PNGImageFormat().writeImageToStream(e->createComponentSnapshot(e->getLocalBounds(), true, 1.0f), o); };
    check(moreLabels(v.header).contains(T("Video-Aufnahme …")), "Im Menue Mehr: " + la); b.cam.darf = kamera::Freigabe::Nein; v.header.openVideo(); step(); check(q.isVisible() && q.allow.isVisible() && b.cam.an == 0 && ! q.rec.isEnabled(), "Verweigerte Freigabe mit Weg zu den Systemeinstellungen: " + la); snap("1-verweigert"); q.setVisible(false); b.cam.darf = kamera::Freigabe::Ja;
    p.perform(action::VideoRecord); step(); check(q.isVisible() && b.cam.an == 1 && ! p.video->recording(), "MIDI: der erste Druck oeffnet nur die Seite"); b.lauf(1); step(); check(q.rec.isEnabled(), "Kamera laeuft, Aufnahme bereit"); snap("2-bereit"); p.perform(action::VideoRecord); b.klicks.clear(); b.lauf(3, 0.5); step(1); check(p.video->rolling() && q.rec.lit, "der zweite nimmt auf"); b.dunkel = bild; b.lauf(0.3); snap("3-aufnahme");
    q.keyPressed(KeyPress(KeyPress::escapeKey)); for (int i = 0; i < 300 && p.video->recording(); ++i) { b.lauf(1.0 / 30); Thread::sleep(1); } step(); check(q.isVisible() && q.finder.isVisible() && p.video->saved().existsAsFile(), "Escape beendet erst die Aufnahme", p.video->saved().getFileName()); snap("4-gesichert");
    p.video->record(); b.lauf(1.5); v.header.openPresets(); step(); check(! q.isVisible() && b.cam.an == 0 && ! p.video->recording() && heil(lies(p.video->saved())), "Andere Seite schliesst ab und schaltet die Kamera aus"); v.header.openVideo(); b.lauf(0.5); step(); check(q.isVisible() && ! v.presets.isVisible() && b.cam.an == 1, "und umgekehrt"); p.video->record(); b.lauf(1); lang::set((lang::indexOf(la) + 1) % lang::Num); ed->step(); check(b.cam.an == 0 && ! p.video->recording(), "Sprachwechsel im Lauf schliesst ab"); lang::set(lang::indexOf(la));
    ed->step(); v.header.name = {}; auto& v2 = ed->view(); v2.header.openVideo(); b.lauf(0.5); step(); p.showLive = true; settings::set("live", "fenster"); step(); check(! v2.videoPage->isVisible() && b.cam.an == 0, "Live-Ansicht schaltet die Kamera aus, wenn nichts aufgenommen wird"); p.showLive = false; step(); check(Desktop::getInstance().isScreenSaverEnabled(), "Bildschirm darf danach wieder schlafen"); e.reset(); for (auto& f : Recorder::folder().findChildFiles(File::findFiles, false, "*.mp4")) f.deleteFile();
}
static void last()      // in Echtzeit, 1080p: Rechenlast und verlorene Bilder
{
    Buehne b(48000, 0, 64, 0.012, 20e-6, 1920, 1080); std::vector<kamera::Bild> bs; for (int i = 0; i < 12; ++i) { Random r(i); bs.push_back(kamera::machBild(1920, 1080, [&](uint8_t* d, int st) { for (int y = 0; y < 1080; ++y) for (int x = 0; x < 1920; ++x) { auto* q = d + y * st + x * 4; q[0] = (uint8_t) ((x + i * 9) / 8); q[1] = (uint8_t) ((y + i * 5) / 5 + (r.nextInt(12))); q[2] = (uint8_t) ((x + y) / 12); q[3] = 255; } })); }
    b.p.video->clock = [] { return video::hostNow(); }; b.p.video->open(); const auto cpu = [] { return double(clock()) / CLOCKS_PER_SEC; }; double c0 = 0; const int64 s0 = video::hostNow(); b.t0 = s0; int64 worst = 0; for (int i = 0; i < 30 * 12; ++i) { while (video::hostNow() < s0 + int64(i) * 1000000000 / 30) Thread::sleep(1); if (i == 30) b.p.video->record(); if (i == 60) c0 = cpu(); b.ton(b.sek(video::hostNow())); const auto t = video::hostNow(); b.cam.gib(bs[size_t(i % 12)], s0 + int64(i) * 1000000000 / 30); worst = jmax(worst, video::hostNow() - t); }
    const double load = (cpu() - c0) / 10 * 100; b.p.video->stop(); for (int i = 0; i < 500 && b.p.video->recording(); ++i) Thread::sleep(10); const auto f = b.p.video->saved(); const auto g = lies(f); check(heil(g) && b.p.video->dropped() == 0 && g.w == 1920 && g.h == 1080, "1080p in Echtzeit", String(load, 1) + " % eines Kerns samt Testkette, " + String((int) g.bilder.size()) + " Bilder, " + String(g.rate / 1e6, 1) + " MBit/s, Vorschau hoechstens " + String(double(worst) * 1e-6, 1) + " ms, verloren " + String(b.p.video->dropped())); f.deleteFile();
}
static void run(const String& t) { const bool all = t.isEmpty(); if (all || t == "kurz") kurz(); if (all || t == "abbruch") { abbruch(); sicherung(); } if (all || t == "seite") seite({}, "de"); if (all || t == "last") last(); if (all || t == "lang") lang(); }
}
