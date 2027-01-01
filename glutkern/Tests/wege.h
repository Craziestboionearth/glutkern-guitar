// Findet man alles? Menue "Mehr", Seiten, Tasten und Bausteine in jeder Sprache. Bilder: GlutkernTests wegebild <Modelle> <Zielordner> <Sprache>
#pragma once
#include "../Source/HandyView.h"
#include "../Source/GitarreView.h"
#include "../Source/SetView.h"
#include "../Source/UebungView.h"
static StringArray moreLabels(ui::Header& h) { StringArray a; const auto m = h.moreItems(); for (PopupMenu::MenuItemIterator i(m, true); i.next();) if (i.getItem().text.isNotEmpty()) a.add(i.getItem().text); return a; }
static void wege(const File& dir, const String& only)
{
    const char* const need[] { "Handy-Fernbedienung …", "Gitarren-Profile …", "Setlists …", "Songs …", "Drums …", "Verlauf …", "Auftritts-Check …", "Griffbrett …", "Automatische Sicherung …", "Pedalboards …", "Übungs-Coach …", "Sound-Finder …", "Virtuelles Tuning …", "Riff-Rückblick …", "Bewegte Regler …" };
    for (int la = 0; la < lang::Num; ++la)
    {
        if (only.isNotEmpty() && la != lang::indexOf(only)) continue; settings::set("sprache", lang::ids[la]); lang::set(la); GlutkernProcessor p; lang::set(la); p.prepareToPlay(48000, 128); p.waitBuilt(); std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); auto* ed = dynamic_cast<GlutkernEditor*>(e.get()); auto& v = ed->view(); const String l(lang::ids[la]);
        const auto got = moreLabels(v.header); bool all = true; for (auto* n : need) all = all && got.contains(T(n)); check(all, "Menue Mehr vollstaendig: " + l, got.joinIntoString(" | "));
        for (int size : { 60, 100 })
        {
            e->setSize(GlutkernEditor::W * size / 100, GlutkernEditor::H * size / 100); const auto step = [&] { for (int i = 0; i < 4; ++i) { p.update(); ed->step(); } }; step();
            const auto snap = [&](const String& n) { step(); if (only.isEmpty()) return; dir.createDirectory(); const auto f = dir.getChildFile(n + "-" + l + "-" + String(size) + ".png"); f.deleteFile(); FileOutputStream o(f); PNGImageFormat().writeImageToStream(e->createComponentSnapshot(e->getLocalBounds(), true, size == 60 ? 1.6f : 1.0f), o); };
            const auto page = [&](const std::function<void()>& open, Component* c, const String& n) { if (open) open(); snap(n); check(open && c && c->isVisible() && c->getWidth() > 200, n + " geht auf: " + l + " " + String(size) + " %"); };
            for (auto* b : { &v.header.live, &v.header.practice, &v.header.more, &v.header.looper }) if (! b->isVisible() || b->getWidth() < 20) check(false, "Taste in der Kopfzeile sichtbar: " + l);
            snap("0-start"); page(v.header.openHandy, v.handy.get(), "1-handy"); page(v.header.openGuitars, v.guitarPage.get(), "2-gitarren"); check(! v.handy->isVisible(), "Seiten liegen nicht uebereinander: " + l); page(v.header.openSets, v.sets.get(), "3-setlists"); page(v.header.openDrums, v.practice.get(), "4-drums"); check(! v.sets->isVisible() && v.practice->drumTab, "Drums-Reiter ist vorn: " + l); p.showPractice = false; step();
            page([&] { v.chain.onAdd(Pre, 0); }, &v.picker, "5-bausteine"); v.picker.setVisible(false); page(v.header.openPresets, &v.presets, "6-presets"); check(v.presets.setlist.isShowing() || v.presets.setlist.isVisible(), "Taste Setlist bei den Presets: " + l); v.presets.setVisible(false);
            // Alles, was seit der installierten Version dazukam
            const auto shut = [&] { for (auto* c : v.pages()) c->setVisible(false); step(); }; const auto look = [&](std::function<void()>& open, const String& n) { shut(); if (open) open(); step(); Component* c = nullptr; for (auto* q : v.pages()) if (q->isVisible()) c = q; page({ [] {} }, c, n); shut(); };
            look(v.header.openSongs, "7-songs"); look(v.header.openPast, "8-rueckblick"); look(v.header.openMoves, "9-bewegung"); look(v.header.openCheck, "10-auftritt"); look(v.header.openBackup, "11-sicherung"); look(v.header.openCoach, "12-coach"); look(v.header.openFinder, "13-finder");
            if (v.header.openTune) v.header.openTune(); snap("14-tuning"); if (v.header.openTune) v.header.openTune(); v.header.openNeck(); snap("15-griffbrett"); v.header.openBoards(); snap("16-pedalboards"); p.showNeck = false; v.midi.open(); for (int t = 0; t < 3; ++t) { v.midi.setTab(t); snap("17-midi" + String(t)); } v.midi.view.setViewPosition(0, 9999); snap("18-midi-unten"); shut(); p.showPractice = true; snap("19-ueben"); p.showPractice = false; step();
            if (only.isNotEmpty() && size == 100) { v.header.moreMenu(); for (int i = 0; i < 6; ++i) MessageManager::getInstance()->runDispatchLoopUntil(30); for (int i = 0; i < Desktop::getInstance().getNumComponents(); ++i) if (auto* c = Desktop::getInstance().getComponent(i); c != e.get() && c->isVisible() && c->getWidth() > 100) { const auto f = dir.getChildFile("20-mehr-" + l + ".png"); f.deleteFile(); FileOutputStream o(f); PNGImageFormat().writeImageToStream(c->createComponentSnapshot(c->getLocalBounds(), true, 1.0f), o); std::cout << "Menue " << l << ": " << c->getWidth() << " x " << c->getHeight() << "\n"; } PopupMenu::dismissAllActiveMenus(); }
        }
    }
    for (int t : { (int) THarm, (int) TFreeze, (int) TTalk, (int) TMatch }) { String o; for (int la = 0; la < lang::Num; ++la) { lang::set(la); o << T(info(t).name) << " | "; } std::cout << "Baustein: " << o << "\n"; } lang::set(0);
}
