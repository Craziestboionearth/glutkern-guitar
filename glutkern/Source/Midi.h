// MIDI-Zuordnungen: jede Nachricht (CC, Program Change, Note) kann jede Funktion ausloesen.
#pragma once
#include "Patch.h"

namespace action { enum { PresetPrev = 1000, PresetNext, Tap, Tuner, Mute, Scene1, Scene2, Scene3, Scene4, LoopMain, LoopStop, LoopUndo, LoopClear,
    Scene5, Scene6, Scene7, Scene8, ScenePrev, SceneNext, BankPrev, BankNext, FavPrev, FavNext, PresetLast, PresetByValue, SceneByValue, PresetGoto, Undo, TransToggle, TransDown, TransUp,
    MorphGo, MorphBack, MorphToByValue, MorphToPrev, MorphToNext, MorphTo1, MorphTo2, MorphTo3, MorphTo4, MorphTo5, MorphTo6, MorphTo7, MorphTo8,
    MetroToggle, TrackToggle, TrackRestart, RawRecord, RawPlay,
    LoopRedo, LoopHalf, LoopReverse, LoopFade, LoopEnd, LoopArm, LoopSave, LoopLoad,
    SetNext, SetPrev, SetSongNext, SetSongPrev, SetStart, SetByValue, LiveToggle, CompareSwitch, GuitarNext, GuitarSound, DrumToggle, DrumNext, DrumPrev, DrumFill, GuitarVariant, Boost, RawKeep, SongPlay, NeckToggle, NeckNext, FinderTake, VideoRecord, TuneToggle, MidiOut, End }; }

namespace midi
{
enum Kind { CC, PC, Note }; enum Mode { Press, Release, Every, Hold, Knob, Relative, Short, Long, TapHold, NumModes };
// Ziele: 1..99 globale Regler, 200.. Mischung, 1000.. Aktionen, 10000.. Regler eines Bausteintyps (gilt in jedem Preset)
constexpr int MixTarget = 200, BlockTarget = 10000, GroupTarget = 40000;   // 40000..: n-ter Baustein einer Gruppe an/aus, etwa der erste Verzerrer
inline int blockTarget(int type, int nth, int k) { return BlockTarget + nth * 1000 + type * 20 + k; }     // k: 0 = an/aus, 1..NumKnobs = Regler, hoechstens 19
inline int groupTarget(int cat, int nth) { return GroupTarget + cat * 20 + nth; }
inline bool isSwitch(int t) { return t >= GroupTarget || (t >= BlockTarget && (t - BlockTarget) % 20 == 0); }
struct Map { int kind = CC, num = 0, chan = 0, mode = Press, target = 0, uid = 0; float lo = 0, hi = 1; juce::String preset, only; };   // only: gilt nur in diesem Preset und geht dort vor
struct Lite { int kind, num, chan, mode, target, uid; };
struct Table { static constexpr int Max = 256; Lite m[Max]; int n = 0; };
struct Last { int kind = -1, num = 0, chan = 0, val = 0, count = 0; };

inline bool isAction(int t) { return t >= action::PresetPrev && t < action::End; }
inline juce::String modeName(int m) { static const char* n[] { "Beim Drücken", "Beim Loslassen", "Jede Nachricht", "Halten = an", "Regler / Pedal", "Endlosregler", "Kurz drücken", "Lang drücken", "Tippen oder Halten" }; return T(n[juce::jlimit(0, NumModes - 1, m)]); }
}
