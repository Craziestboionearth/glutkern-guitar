// Zweite Reihe der Looper-Ansicht: Wiederholen, Tempo, Richtung, Ausblenden, Auto-Start, Takte, Dateien. Nur von PluginEditor.cpp eingebunden.
#pragma once
#include "PluginEditor.h"

namespace ui
{
struct LoopMore : juce::Component
{
    explicit LoopMore(GlutkernProcessor& pr) : p(pr), fadeTime(pr), thr(pr)
    {
        const std::pair<Btn*, int> b[] { { &redo, action::LoopRedo }, { &half, action::LoopHalf }, { &rev, action::LoopReverse }, { &fade, action::LoopFade }, { &end, action::LoopEnd }, { &arm, action::LoopArm }, { &snap, GLoopSnap + 1 }, { &store, action::LoopSave }, { &load, action::LoopLoad } };
        for (auto [x, t] : b) { addAndMakeVisible(x); x->onClick = [this, t = t] { p.perform(t); }; x->menu = [this, x = x, t = t] { midiMenu(p, *x, t); }; } load.onClick = [this] { choose(); };
        for (auto* d : { &fadeTime, &thr }) { d->bar = true; addAndMakeVisible(d); } fadeTime.set(p.global(GLoopFadeTime), T("Ausblendzeit"), nullptr, GLoopFadeTime + 1, ember); thr.set(p.global(GLoopThr), T("Schwelle"), nullptr, GLoopThr + 1, ember);
        half.setTooltip(T("Spielt den Loop halb so schnell und eine Oktave tiefer")); rev.setTooltip(T("Spielt den Loop rückwärts")); fade.setTooltip(T("Blendet den Loop aus und stoppt. Noch mal drücken bricht ab.")); end.setTooltip(T("Spielt den Loop zu Ende und stoppt dann. Noch mal drücken bricht ab."));
        arm.setTooltip(T("Die Aufnahme beginnt von selbst mit dem ersten Ton")); snap.setTooltip(T("Rundet neue Loops auf ganze 4/4-Takte im Songtempo")); store.setTooltip(T("Sichert den Loop als WAV in Musik/Glutkern/Loops")); thr.setTooltip(T("Ab diesem Pegel startet die Aufnahme")); tick();
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced(16, 0); const auto put = [&r](juce::Component& c, int w, int gap = 6) { c.setBounds(r.removeFromLeft(w).reduced(0, 3)); r.removeFromLeft(gap); };
        put(redo, 112); put(half, 112); put(rev, 100, 18); put(fade, 104, 10); put(fadeTime, 118, 10); put(end, 112, 18); put(arm, 104, 10); put(thr, 118, 18); put(snap, 104, 18); put(store, 78); put(load, 78);
    }
    void tick()
    {
        const auto& L = p.engine.looper; using S = gk::Looper; const int s = L.state, out = L.ending; const bool loop = s == S::Playing || s == S::Overdub || s == S::Stopped, runs = s == S::Playing || s == S::Overdub, wait = p.loops.busy;
        redo.setEnabled(L.redos > 0 && s != S::Overdub); half.setEnabled(loop); rev.setEnabled(loop); fade.setEnabled(runs); end.setEnabled(runs); arm.setEnabled(s == S::Empty); store.setEnabled((s == S::Playing || s == S::Stopped) && ! wait && ! p.loops.saved()); load.setEnabled(s != S::Recording && ! wait && p.loops.any);
        half.look(L.half); rev.look(L.reverse); fade.look(out == S::FadeOut); end.look(out == S::AtEnd); arm.look(L.armed); snap.look(p.globalNow(GLoopSnap) > 0.5f); fadeTime.refresh(); thr.refresh();
    }
    void choose()
    {
        auto files = LoopFiles::list(library::loops()); juce::PopupMenu m; if (p.engine.looper.state != gk::Looper::Empty) m.addSectionHeader(T("Ersetzt den jetzigen Loop")); for (int i = 0; i < juce::jmin(40, files.size()); ++i) m.addItem(i + 1, files[i].getFileNameWithoutExtension()); m.addSeparator(); m.addItem(1000, T("Ordner zeigen"));
        juce::Component::SafePointer<LoopMore> s(this); m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(load), [s, files](int r) { if (! s || r == 0) return; if (r == 1000) library::loops().revealToUser(); else s->p.loops.load(files[r - 1]); });
    }
    GlutkernProcessor& p; Btn redo { "Wiederholen" }, half { "Halbes Tempo" }, rev { U8("Rückwärts") }, fade { "Ausblenden" }, end { "Am Ende stoppen" }, arm { "Auto-Start" }, snap { "Ganze Takte" }, store { "Sichern" }, load { "Laden" }; Dial fadeTime, thr;
};
} // namespace ui
