// Regal mit gespeicherten Pedalboards. Liegt an der Stelle der Regler, damit die Kette darueber frei bleibt und man hineinziehen kann.
#pragma once
#include "PluginEditor.h"

namespace ui
{
void drawBoard(juce::Graphics&, juce::Rectangle<float>, const Board&);
struct BoardGhost : juce::Component      // das gezogene Pedalboard unter der Maus
{
    BoardGhost() { setInterceptsMouseClicks(false, false); } void paint(juce::Graphics&) override; Board board;
};
struct BoardView : juce::Component, juce::SettableTooltipClient
{
    BoardView(GlutkernProcessor&, ChainView&); void open(int slot = -1); void shut(); void refresh(); void tick(); void resized() override; void paint(juce::Graphics&) override; bool keyPressed(const juce::KeyPress&) override;
    void ask(const juce::String& title, const juce::String& was, const juce::String& button, std::function<void(juce::String)>); void keep(); void store(const juce::String& name); void menu(int card); bool insert(int card, int lane, int index); void insertAtAim(int card); void say(const juce::String&, bool bad = false); juce::String suggestion(const Board&) const;
    struct Grid : juce::Component
    {
        explicit Grid(BoardView& o) : v(o) {} void paint(juce::Graphics&) override; void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseMove(const juce::MouseEvent&) override; void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); } void mouseDoubleClick(const juce::MouseEvent&) override;
        juce::Rectangle<int> cell(int) const; int at(juce::Point<int>) const; bool onDots(juce::Point<int>, int card) const; void layout(int width); BoardView& v; int hover = -1, held = -1; bool dragging = false; static constexpr int Cols = 3, CellH = 116;
    };
    GlutkernProcessor& p; ChainView& chain; std::vector<Board> boards; Grid grid; juce::Viewport view; BoardGhost ghost; Btn save { U8("Als Pedalboard sichern …") }, close { "Schliessen", Btn::Cross }; juce::String note, marked; bool bad = false, mixedUp = false; int read = 0; std::function<void()> onClose; std::unique_ptr<juce::AlertWindow> dialog;
};
} // namespace ui
