// Zugang zu TONE3000 (https://www.tone3000.com/api): anmelden im normalen Browser, Listen lesen, Amp-Modelle laden. Ohne Oberflaeche.
// Alles Langsame laeuft in eigenen Threads; die Oberflaeche liest nur Schnappschuesse. In der App steht nur der oeffentliche Schluessel des Nutzers.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <deque>
#include <map>
#include <mutex>

namespace t3k
{
struct Tone { int id = 0, a1 = 0, a2 = 0, custom = 0; juce::String title, gear, format, license, creator, creatorUrl, url, image, about; static Tone from(const juce::var&); };
struct Model { int id = 0; juce::String name, size, url, arch; static Model from(const juce::var&); };
struct Credit { juce::String title, creator, license, url; bool valid() const { return title.isNotEmpty(); } };      // steht neben der Modelldatei: <Name>.nam.json
Credit creditOf(const juce::File& nam);
juce::String licenseName(const juce::String&); juce::String gearName(const juce::String&);
juce::String cleanName(const juce::String& title, const juce::String& model);      // Dateiname ohne Endung, ungefaehrlich und nicht zu lang
juce::File adopt(const juce::MemoryBlock&, const Tone&, const Model&, const juce::File& dir, juce::String& error);      // prueft mit dem NAM-Lader und legt erst dann in dir ab; ueberschreibt nie

bool trusted(const juce::String& url, const juce::String& origin);      // nur dorthin geht der Zugangsschluessel mit
struct Vault { virtual ~Vault() = default; virtual juce::String load() = 0; virtual bool save(const juce::String&) = 0; virtual void remove() = 0; };
struct Keychain : Vault { explicit Keychain(const char* s = "Glutkern TONE3000") : service(s) {} juce::String load() override; bool save(const juce::String&) override; void remove() override; const char* service; };

// Eine Warteschlange mit eigenem Thread. Laufende Abrufe lassen sich abbrechen, damit das Beenden nie auf das Netz wartet.
struct Lane : private juce::Thread
{
    explicit Lane(const juce::String& n) : juce::Thread(n) {} ~Lane() override { stop(); }
    void add(std::function<void()>); void clear(); void stop(); bool leaving() const { return threadShouldExit(); }
    struct Reply { int status = 0; juce::MemoryBlock body; juce::String location, error; juce::var json() const { return juce::JSON::parse(body.toString()); } bool ok() const { return status >= 200 && status < 300; } };
    Reply fetch(const juce::String& url, const juce::String& headers, const juce::String& post, juce::int64 limit, const std::function<bool(float)>& progress = {});
private:
    void run() override; std::mutex mx; std::deque<std::function<void()>> jobs; std::mutex sx; juce::WebInputStream* now = nullptr;
};

enum List { Favorites, Downloaded, Created, Trending, Latest, NumLists };
struct State
{
    // waiting: Auswahl laeuft im normalen Browser. inside: sie laeuft in der Ansicht im Fenster. joining: Auswahl ist da, Anmeldung wird abgeschlossen
    bool ready = false, signedIn = false, busy = false, waiting = false, inside = false, joining = false, error = false, more = false; juce::String user, note; int list = Favorites; juce::String query; std::vector<Tone> tones;
    Tone open; std::vector<Model> models; bool modelsBusy = false; int loading = 0; float progress = 0;      // loading: Nummer des Modells, das gerade kommt
};

class Service
{
public:
    explicit Service(const juce::File& modelDir, std::unique_ptr<Vault> = std::make_unique<Keychain>(), juce::String origin = "https://www.tone3000.com"); ~Service();
    std::function<void(const juce::String&)> opener;                    // oeffnet den Browser; Tests setzen etwas eigenes ein
    State state() const; juce::uint32 version() const { return changes; }
    void open(const juce::String& key);                                  // Schluessel bekannt geben und eine gespeicherte Anmeldung wieder aufnehmen
    static juce::String checkKey(const juce::String&);                   // leer: in Ordnung, sonst der Hinweis fuer den Nutzer
    void browse(int architecture = 2); void cancelBrowse();              // Auswahl auf tone3000.com, kommt mit einem Ton zurueck; meldet dabei an
    juce::String browseInside(int architecture = 2);                     // dieselbe Auswahl fuer die Ansicht im Fenster: liefert die Adresse, leer ohne Schluessel
    bool returned(const juce::String& url);                              // wahr, wenn die Adresse der Ruecksprung ist; dann nicht laden
    void show(int list, const juce::String& query); void more(); void select(const Tone&); void close(); void signOut();
    void download(const Model&); void cancelDownload() { dropLoad = true; }
    void say(const juce::String& text, bool error = false) { change([&](State& x) { x.note = text; x.error = error; }); }
    struct Arrival { juce::File file; bool failed = false; }; bool take(Arrival&);      // fertig geladenes Modell, genau einmal
    juce::Image picture(const juce::String& url);                        // leer, solange es noch kommt
    int waitMs = 600000;                                                 // so lange wartet die Anmeldung auf den Browser

private:
    struct Token { juce::String access, refresh; juce::int64 until = 0; bool any() const { return access.isNotEmpty(); } juce::String pack(const juce::String& key) const; static Token unpack(const juce::String&, const juce::String& key); };
    void change(const std::function<void(State&)>&); void fail(const juce::String&); void listen(int architecture, int turn); void redeem(const juce::String& code, const juce::String& verifier, const juce::String& redirect, int tone, int turn);
    struct Ticket { juce::String verifier, wanted, back; int turn = 0; } ticket;      // laufende Auswahl im Fenster, unter mx
    juce::String address(const juce::String& k, const Ticket&, int architecture, bool embedded) const; void answer(std::map<juce::String, juce::String>& q, const Ticket&, const std::function<void(const juce::String&)>& over);
    bool renew(); Lane::Reply api(const juce::String& path); Lane::Reply form(const juce::StringPairArray&); void keep(const Token&); void drop(); void whoAmI(); void loadTone(Tone, int turn); void page(int list, const juce::String& query, int number, int turn); static juce::String explain(const Lane::Reply&);
    const juce::String origin; const juce::File dir; std::unique_ptr<Vault> vault; juce::String key; Token token; bool looked = false;      // key, token: nur in der Lane "net"
    mutable std::mutex mx; State s; std::atomic<juce::uint32> changes { 1 }; std::atomic<int> browseTurn { 0 }, listTurn { 0 }, toneTurn { 0 }; std::atomic<bool> dropLoad { false }; int pageNo = 1; juce::String currentKey; std::deque<Arrival> arrived; std::map<juce::String, juce::Image> pictures; std::deque<juce::String> order;
    Lane net { "TONE3000" }, login { "TONE3000 Anmeldung" }, images { "TONE3000 Bilder" };
};
} // namespace t3k
