#pragma once
#include "PluginProcessor.h"
namespace ui { struct PracticeView; struct LiveView; struct LiveWindow; struct ToneView; struct T3kView; struct BoostView; struct MovePage; struct NeckView; struct BoardView; struct CoachPage; struct TuneView; struct KeysView; }
#ifndef U8
#define U8(s) juce::String(juce::CharPointer_UTF8(s))
#endif

namespace ui
{
const juce::Colour night { 0xff131917 }, panel { 0xff384641 }, raised { 0xff26302d }, line { 0xff1a211f }, paper { 0xfff3eddb }, soft { 0xffbac6bc }, ivory { 0xffe9e1c9 }, ember { 0xffff8b3d }, glow { 0xffffc681 }, warn { 0xffffb09a };
void plate(juce::Graphics&, juce::Rectangle<float>, float radius);      // Hammerschlaglack
void recess(juce::Graphics&, juce::Rectangle<float>, float radius);     // eingelassene Flaeche
void glass(juce::Graphics&, juce::Rectangle<float>, float radius);      // beleuchtete Skala
juce::Font text(float h, int weight = 0);               // 0 normal, 1 halbfett, 2 fett
juce::Colour colourOf(int category);
int voiceOf(int type);                                   // Regler mit der Klangwahl oder -1
void strand(juce::Graphics&, const juce::Path&, float width, float alpha = 1);   // Gluehfaden wie im Zeichen: zeigt Werte und eingeschaltete Tasten
void lampDot(juce::Graphics&, juce::Point<float>, float radius, bool on, juce::Colour = ember);
void drawGear(juce::Graphics&, juce::Rectangle<float>, int type, bool on, const float* norm, float level);
void drawMark(juce::Graphics&, juce::Rectangle<float>);  // das Glutkern-Zeichen
juce::Image makeIcon(int size, int layer = 0);             // 0 fertig, 1 nur Platte, 2 nur Leuchtzeichen
void midiPick(GlutkernProcessor&, juce::Component&, int target, int slot, int result);   // fuehrt einen Punkt aus midiMenu aus
void midiMenu(GlutkernProcessor&, juce::Component&, int target, int slot = -1, int val = -1);   // slot >= 0: An/Aus eines Bausteins. val: Regler, der sich auch von selbst bewegen darf

struct Look : juce::LookAndFeel_V4
{
    Look();
    void drawPopupMenuBackground(juce::Graphics&, int, int) override;
    void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
    void fillTextEditorBackground(juce::Graphics&, int, int, juce::TextEditor&) override;
    void drawTextEditorOutline(juce::Graphics&, int, int, juce::TextEditor&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawPopupMenuItem(juce::Graphics&, const juce::Rectangle<int>&, bool, bool, bool, bool, bool, const juce::String&, const juce::String&, const juce::Drawable*, const juce::Colour*) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return text(15, 1); }
    void drawTooltip(juce::Graphics&, const juce::String&, int, int) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return text(14); }
    juce::Font getPopupMenuFont() override { return text(15); }
};

struct Btn : juce::Button
{
    enum Icon { None, Left, Right, Heart, Cross, Undo, Redo, Plus, Power };
    explicit Btn(const juce::String& t, Icon i = None) : juce::Button(t), icon(i) { setWantsKeyboardFocus(false); setMouseClickGrabsKeyboardFocus(false); }
    void paintButton(juce::Graphics&, bool, bool) override; void mouseDown(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override;
    void look(bool l) { if (lit != l) { lit = l; repaint(); } }
    Icon icon; bool lit = false, quiet = false, lamp = false; juce::Colour tint = ember; std::function<void()> menu;
};

// Solo-Boost: kurz klicken schaltet um, gedrueckt halten gilt nur so lange
struct SoloBtn : Btn
{
    explicit SoloBtn(GlutkernProcessor& pr) : Btn("Solo"), p(pr) { lamp = true; onClick = [this] { if (! byMouse) p.perform(action::Boost); }; }      // onClick ohne Maus kommt von der Bedienungshilfe
    void mouseDown(const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) { down = true; p.boostKey(GlutkernProcessor::KeyMouse, true); } Btn::mouseDown(e); }
    void mouseUp(const juce::MouseEvent& e) override { byMouse = true; Btn::mouseUp(e); byMouse = false; if (std::exchange(down, false)) p.boostKey(GlutkernProcessor::KeyMouse, false); }
    GlutkernProcessor& p; bool byMouse = false, down = false;
};

// Regler oder Auswahlfeld fuer einen beliebigen Parameter. Rechtsklick: MIDI. Doppelklick: Grundwert.
struct Dial : juce::Component, juce::SettableTooltipClient
{
    explicit Dial(GlutkernProcessor& pr) : p(pr) {}
    void set(juce::RangedAudioParameter*, const juce::String& name, const gk::Spec*, int target, juce::Colour);
    void refresh(); void paint(juce::Graphics&) override; juce::String valueText() const; juce::StringArray choices() const;
    void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); } void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void pickChoice(int); juce::Rectangle<float> choiceArea() const, choiceCell(int) const;
    GlutkernProcessor& p; juce::RangedAudioParameter* par = nullptr; const gk::Spec* spec = nullptr; juce::String name; int target = 0; juce::Colour col; float shown = -1, start = 0; bool dragging = false, bar = false, awake = true; int val = -1; float moved = -1; float wander() const;      // val: gk::Val, falls es einer ist. wander: Stellung samt Bewegung oder -1
};

// Zahl zum Eintippen, Ziehen und Tippen auf - und +
struct Stepper : juce::Component, juce::SettableTooltipClient
{
    Stepper(GlutkernProcessor& pr, int globalIndex, std::function<void(double)> f) : p(pr), index(globalIndex), set(std::move(f)) { setTooltip(T("Klicken zum Eintippen, ziehen oder − und + zum Ändern")); }
    void paint(juce::Graphics&) override; void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); } void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    double now() const { return index == GTempo ? p.tempo() : p.globalNow(index); } int part(juce::Point<float>) const; void type(); void commit(); void refresh(); juce::String shownText() const;
    GlutkernProcessor& p; int index, hover = -1; std::function<void(double)> set; std::unique_ptr<juce::TextEditor> edit; double start = 0, wheel = 0; bool dragged = false; juce::String seen;
};

struct ChainView : juce::Component
{
    explicit ChainView(GlutkernProcessor&);
    void rebuild(); void paint(juce::Graphics&) override; void resized() override { rebuild(); } void tick();
    void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; void mouseExit(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; bool keyPressed(const juce::KeyPress&) override;
    void select(int s) { if (picking) return; if (selected != s) { selected = s; repaint(); if (onSelect) onSelect(s); } }
    void slotMenu(int slot);
    struct Tile { int slot, lane, index; juce::Rectangle<float> r; }; struct Gap { int lane, index; juce::Point<float> c; };
    int tileAt(juce::Point<float>) const; int tagAt(juce::Point<float>) const; juce::Rectangle<float> tag(const Tile&) const; int gapAt(juce::Point<float>, float reach) const; juce::Rectangle<float> bin() const;
    GlutkernProcessor& p; std::vector<Tile> tiles; std::vector<Gap> gaps; juce::Rectangle<float> mixer, splitter; juce::Path wire; int selected = -1, dragSlot = -1, hover = -1, hoverTag = -1; juce::uint32 tagKey = 0; int hoverGap = -1, dropGap = -1; juce::Point<float> at; bool moved = false; juce::uint32 seen = 0; float level[gk::NumSlots] {}, power = 0, mid = 0;
    Btn split { "Zwei Wege" }, compare { "A/B" }, sideA { "A" }, sideB { "B" }, abMore { U8("…") }; juce::String abText; void compareMenu(); void humMenu(); juce::String compareText() const; Btn gate { "Globales Gate" }, denoise { "Rauschfilter" }, humMore { U8("…") }, shift { "Transponieren" }, tuning { "Tuning" }; std::function<void()> openTune; Stepper semis, bpm; Dial gateThr, gateRel; std::function<void(int)> onSelect; std::function<void(int lane, int index)> onAdd; std::function<void(int slot)> onSwap;
    static constexpr int Mixer = -2;
    // Solange das Pedalboard-Regal offen ist, markieren Klicks Effekte, statt einen auszuwaehlen
    bool picking = false, carried = false; std::vector<int> marks; int markType[gk::NumSlots] {}, aimLane = -1, aimIndex = 0; Btn boards { "Pedalboards" }; std::function<void(int slot)> openBoards;      // slot: gleich markieren oder -1
    void pick(bool on) { picking = on; marks.clear(); aimLane = -1; boards.look(on); if (on) selected = -1; repaint(); } bool isMarked(int s) const { return std::find(marks.begin(), marks.end(), s) != marks.end(); } void mark(int s) { if (isMarked(s)) marks.erase(std::find(marks.begin(), marks.end(), s)); else { marks.push_back(s); markType[s] = p.chain().slot[s].type; } repaint(); } void setMarks(std::vector<int> m) { marks = std::move(m); for (int s : marks) markType[s] = p.chain().slot[s].type; repaint(); }
    int aimGap() const; void carry(juce::Point<float> where, bool on) { carried = on; dropGap = on && getLocalBounds().toFloat().contains(where) ? gapAt(where, 2000) : -1; repaint(); }      // aimGap: hier setzt ein Doppelklick ein, ohne Wahl vor dem ersten Amp
};

struct PickList : juce::Component, private juce::ListBoxModel
{
    explicit PickList(GlutkernProcessor&); void show(int slot); void resized() override; void paint(juce::Graphics&) override; void step(int); void filter(); void importFiles();
    int getNumRows() override { return (int) shown.size(); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int, const juce::MouseEvent&) override; juce::String getNameForRow(int r) override { return juce::isPositiveAndBelow(r, (int) shown.size()) ? shown[(size_t) r].name : juce::String(); }
    void pick(int); int currentRow() const; bool files() const; void setSide(bool b); void sideMenu(); bool second() const { return slot >= 0 && sideB && p.chain().slot[slot].type == gk::TNam && p.blockFile(slot) != juce::File(); }
    struct Row { juce::String name; juce::File file; int type = -1, voice = -1; bool head = false; }; GlutkernProcessor& p; std::vector<Row> all, shown; int slot = -1; juce::TextEditor search; juce::ListBox list; Btn add { "Datei laden" }, folder { "Ordner" }, tones { "TONE3000" }, sideA { "A" }, sideC { "B" }; bool sideB = false; std::unique_ptr<juce::FileChooser> chooser; std::function<void()> changed; std::function<void(int slot)> openTones;
};

struct MouthView;
struct Inspector : juce::Component
{
    std::unique_ptr<MouthView> mouthView;      // freies Feld der Talkbox
    explicit Inspector(GlutkernProcessor&); ~Inspector() override; std::unique_ptr<ToneView> tone; void show(int slot); void tick(); void mouth(float*) const; bool notes(float*) const; void keys(float*) const; void wave(float*) const; void hold(bool); int held = -1; void mouseDown(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void resized() override; void paint(juce::Graphics&) override;
    GlutkernProcessor& p; int slot = -1; juce::OwnedArray<Dial> dials; int used = 0; PickList list; Btn power { "An" }, foot { "" }, dup { "Doppeln" }, reset { U8("Zurücksetzen") }, del { "Entfernen" }, prev { "Vorheriges", Btn::Left }, next { U8("Nächstes"), Btn::Right }; juce::Rectangle<int> art; juce::String title, sub, error; float lastLevel = -1; juce::uint32 paintKey = 0;
};

struct GearPicker : juce::Component
{
    GearPicker(); void paint(juce::Graphics&) override; void resized() override; void mouseMove(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; bool keyPressed(const juce::KeyPress&) override;
    struct Card { int type; juce::Rectangle<float> r; }; std::vector<Card> cards; std::vector<std::pair<int, juce::Rectangle<float>>> heads; int hover = -1; Btn close { "Schliessen", Btn::Cross }, boards { "Pedalboards" }; std::function<void(int)> chosen; std::function<void()> openBoards; juce::String title;
};

struct PresetGrid : juce::Component
{
    explicit PresetGrid(GlutkernProcessor& pr) : p(pr) {} void paint(juce::Graphics&) override; void mouseMove(const juce::MouseEvent&) override; void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); } void mouseUp(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; void layout(int width);
    juce::Rectangle<int> cell(int i) const; int at(juce::Point<int>) const; GlutkernProcessor& p; juce::Array<juce::File> files; bool withBank = false; int hover = -1; std::function<void(juce::File)> pick, context; std::function<void()> done; static constexpr int Cols = 3, CellH = 44;
};
struct PresetBrowser : juce::Component, private juce::ListBoxModel, private juce::Thread
{
    explicit PresetBrowser(GlutkernProcessor&); ~PresetBrowser() override; void open(); void refresh(); void fill(); void resized() override; void paint(juce::Graphics&) override; void context(const juce::File&); void openFile(); void startImport(); void run() override; bool keyPressed(const juce::KeyPress&) override;
    int getNumRows() override { return bankNames.size(); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int, const juce::MouseEvent&) override;
    GlutkernProcessor& p; juce::StringArray bankNames; juce::ListBox banks; int row = 0; PresetGrid grid; juce::Viewport view; juce::TextEditor search; Btn close { "Schliessen", Btn::Cross }, load { U8("Datei öffnen") }, bias { U8("Aus BIAS X übernehmen") }, fresh { "Neues Preset" }, here { "Presets" }, setlist { "Setlist" }, songs { "Songs" }, history { "Verlauf" }; std::function<void()> openSongs, openSets, openHistory; std::atomic<float> progress { -1 }; juce::String note; std::unique_ptr<juce::FileChooser> chooser; std::unique_ptr<juce::AlertWindow> dialog; std::function<void()> changed;
};

struct MidiPage : juce::Component
{
    explicit MidiPage(GlutkernProcessor&); void open(); void refresh(); void tick(); void resized() override; void paint(juce::Graphics&) override; void store(); bool keyPressed(const juce::KeyPress&) override;
    struct Row : juce::Component
    {
        Row(MidiPage&, midi::Map); void resized() override; void paint(juce::Graphics&) override; void sync(); void chooseTarget(); MidiPage& page; midi::Map m; juce::ComboBox kind, num, chan, mode; Btn target { "" }, learn { "Lernen" }, del { "Entfernen", Btn::Cross }; juce::Slider lo, hi; float flash = 0;
    };
    struct Quick : juce::Component   // eine Funktion mit ihrem Schalter, ohne Fachbegriffe
    {
        Quick(MidiPage&, int target, int slot, const juce::String& name, const juce::String& sub); void resized() override; void paint(juce::Graphics&) override; void tick(); int goal() const; MidiPage& page; int target, slot; juce::String name, sub, clash, shown { "?" }; Btn tag { "" }, learn { "Lernen" }; bool on = true;
    };
    struct Head { juce::String text; int y; }; std::vector<Head> heads; juce::OwnedArray<Quick> quick; Btn tabs[3] { Btn("Bausteine"), Btn("Funktionen"), Btn("Alle Zuordnungen") }; int tab = 0; bool waiting = false; juce::uint32 structure = 0; void setTab(int);
    struct Body : juce::Component { std::function<void(juce::Graphics&)> draw; void paint(juce::Graphics& g) override { if (draw) draw(g); } };
    GlutkernProcessor& p; juce::OwnedArray<Row> rows; Body body; juce::Viewport view; Btn close { "Schliessen", Btn::Cross }, add { "Neue Zuordnung" }, bias { U8("Belegung aus BIAS X") }; juce::ToggleButton pc { U8("Program Change ohne eigene Zuordnung wählt das Preset der Bank") }; int seen = 0, armed = -1; juce::String monitor, note;
};

struct SceneBar : juce::Component
{
    explicit SceneBar(GlutkernProcessor&); void paint(juce::Graphics&) override; void resized() override; void mouseUp(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; void tick(); void rename(int); juce::Rectangle<float> pad(int) const; int at(juce::Point<float>) const;
    GlutkernProcessor& p; Dial morph, morphTo, time, level; Btn go { "Morph starten" }, direct { "Direkt" }, autoLevel { "Auto-Pegel" }; SoloBtn solo; Btn soloMore { U8("…") }; std::function<void()> openBoost; static constexpr int Solo = 110; int last = -1; juce::uint32 key = 0; std::unique_ptr<juce::AlertWindow> dialog;
};
struct LoopMore;
struct LoopBar : juce::Component
{
    explicit LoopBar(GlutkernProcessor&); ~LoopBar() override; static constexpr int Row = 54, Extra = 42; bool open = false; int height() const { return Row + (open ? Extra : 0); } std::unique_ptr<LoopMore> second; Btn more { "Mehr" }; std::function<void()> changed; int noted = 0; juce::uint32 noteUntil = 0, key = 0; void paint(juce::Graphics&) override; void resized() override; void tick();
    GlutkernProcessor& p; Btn main { "Aufnahme" }, stop { "Stopp" }, undo { U8("Rückgängig") }, clear { U8("Löschen") }; Dial level; int last = -1; juce::Rectangle<int> track;
};
struct Header : juce::Component
{
    explicit Header(GlutkernProcessor&); void paint(juce::Graphics&) override; void resized() override; void tick(); void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; void save(); void saveAs();
    GlutkernProcessor& p; Btn prev { "Vorheriges Preset", Btn::Left }, next { U8("Nächstes Preset"), Btn::Right }, fav { "Favorit", Btn::Heart }, store { "Sichern" }, undo { U8("Rückgängig"), Btn::Undo }, redo { "Wiederholen", Btn::Redo }, tuner { "Tuner" }, tap { "Tap" }, mute { "Stumm" }, midi { "MIDI" }, looper { "Looper" }, practice { U8("Üben") }, more { "Mehr" }, raw { "Raw" }, live { "Live" }; Dial in, out; void moreMenu(); juce::PopupMenu moreItems(); juce::Rectangle<int> name, meters; float inL = 0, outL = 0; juce::String cpu, key; std::unique_ptr<juce::AlertWindow> dialog; std::function<void()> openPresets, openMidi, openHistory, openHandy, openOut, openGuitars, openSets, openSongs, openDrums, openPast, openMoves, openCheck, openNeck, openBackup, openBoards, openCoach, openFinder, openVideo, openTune, openKeys;
};
struct TunerView : juce::Component
{
    explicit TunerView(GlutkernProcessor&); void paint(juce::Graphics&) override; void resized() override; void tick(); GlutkernProcessor& p; gk::Tuner::Reading note; float needle = 0; bool big = false; void paintStrings(juce::Graphics&, juce::Rectangle<float>); void tuningMenu(); juce::String tuningKey; Btn tune { "Standard" }, mute { "Stumm" }, size { U8("Groß") }, close { "Schliessen", Btn::Cross }; std::function<void()> changed;
};

struct RawBar; struct RawPage; struct SetPage; struct SongPage; struct HistoryPage; struct HandyView; struct GuitarPage; struct FinderPage; struct PastPage; struct OutView; struct CheckPage; struct BackupPage; struct VideoPage;
struct Panel : juce::Component
{
    explicit Panel(GlutkernProcessor&); ~Panel() override; void paint(juce::Graphics&) override; void resized() override; void tick(); std::vector<juce::Component*> pages(); void selectDefault(); void showPicker(const juce::String& title, std::function<void(int)>);
    GlutkernProcessor& p; Header header; ChainView chain; Inspector inspector; SceneBar scenes; LoopBar loop; TunerView tuner; GearPicker picker; PresetBrowser presets; MidiPage midi; std::unique_ptr<PracticeView> practice; std::unique_ptr<RawBar> raw; std::unique_ptr<RawPage> rawPage; std::unique_ptr<SetPage> sets; std::unique_ptr<SongPage> songs; std::unique_ptr<HistoryPage> history; std::unique_ptr<HandyView> handy; std::unique_ptr<GuitarPage> guitarPage; std::unique_ptr<OutView> outPage; std::unique_ptr<T3kView> t3k; std::unique_ptr<BoostView> boost; std::unique_ptr<TuneView> tune; std::unique_ptr<KeysView> keys; std::unique_ptr<PastPage> pastPage; std::unique_ptr<MovePage> moves; std::unique_ptr<CheckPage> check; std::unique_ptr<NeckView> neck; std::unique_ptr<BackupPage> backup; std::unique_ptr<BoardView> boards; void openBoards(int slot = -1); void closeBoards(bool back = true); std::unique_ptr<CoachPage> coach; std::unique_ptr<FinderPage> finder; std::unique_ptr<VideoPage> videoPage; juce::File lastPreset; juce::String lastName; juce::uint32 lastStructure = 0; int count = 0;
};
} // namespace ui

class GlutkernEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit GlutkernEditor(GlutkernProcessor&);
    ~GlutkernEditor() override;
    void resized() override; void paint(juce::Graphics& g) override { g.fillAll(ui::night); }
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;
    static constexpr int W = 1320, H = 840;
    ui::Panel& view() { return *panel; } void step() { timerCallback(); } ui::LiveView* liveView() { return live.get(); }
private:
    void timerCallback() override;
    GlutkernProcessor& p; ui::Look look; std::unique_ptr<ui::Panel> panel; int language = -1; void fresh(); juce::TooltipWindow tips { this, 700 };
    std::unique_ptr<ui::LiveView> live; std::unique_ptr<ui::LiveWindow> liveWindow; bool liveFull = false; void syncLive();
};
