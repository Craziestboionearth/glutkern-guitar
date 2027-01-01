#include "PluginProcessor.h"
using namespace juce;
using namespace gk;
namespace { const char* boardEnding = ".board"; }

File Board::dir() { return library::root().getChildFile("Pedalboards"); }
File Board::fileOf(const String& n) { return dir().getChildFile(n + boardEnding); }
StringArray Board::names() { StringArray r; for (auto& f : dir().findChildFiles(File::findFiles, false, "*" + String(boardEnding))) r.add(f.getFileNameWithoutExtension()); r.sortNatural(); return r; }
String Board::legal(const String& n) { return File::createLegalFileName(n).trim().trimCharactersAtStart(".").trim(); }

// Innen liegt derselbe Baum wie in einem Preset, damit aeltere Dateien dieselben Umrechnungen bekommen. Der Name aussen verhindert, dass es als Preset geladen wird.
bool Board::read(const File& f, Board& b)
{
    const auto x = f.existsAsFile() ? parseXML(f) : nullptr; if (! x || ! x->hasTagName("Pedalboard")) return false; const auto t = ValueTree::fromXml(*x).getChildWithName("Glutkern"); if (! t.isValid() || int(t["format"]) < 3) return false;
    b.sound = Patch::fromTree(t); b.name = f.getFileNameWithoutExtension(); const int c = b.sound.scene; if (c != 0) { std::copy(b.sound.v[c], b.sound.v[c] + NumVals, b.sound.v[0]); b.sound.scene = 0; } for (auto& v : b.sound.v[0]) if (! std::isfinite(v)) v = 0; return b.size() > 0;
}
String Board::save(const String& n)
{
    const auto to = legal(n); if (to.isEmpty() || size() == 0) return {}; name = sound.name = to; ValueTree t("Pedalboard"); t.appendChild(sound.toTree(), nullptr); if (! dir().createDirectory()) return {}; const auto x = t.createXml(); return x && x->writeTo(fileOf(to)) ? to : String();
}
bool Board::rename(const String& from, const String& to)
{
    const auto n = legal(to); if (n.isEmpty()) return false; if (n == from) return true; const auto a = fileOf(from), b = fileOf(n); if (b.exists() && b != a) return false; return a.moveFileTo(b);
}
bool Board::trash(const String& n) { return fileOf(n).moveToTrash(); }

// ---- Aus der Kette heraus und in die Kette hinein
Board GlutkernProcessor::boardOf(const std::vector<int>& slots)      // wie es in der gewaehlten Szene klingt, in der Reihenfolge der Kette. Leer, wenn Effekte aus beiden Wegen dabei sind
{
    Board b; const auto p = patch(); const auto wanted = [&](int s) { return std::find(slots.begin(), slots.end(), s) != slots.end(); }; bool side[2] {}; for (int s : slots) { side[0] = side[0] || current.laneOf(s) == LaneA; side[1] = side[1] || current.laneOf(s) == LaneB; } if (side[0] && side[1]) return b; int moved = 0;
    for (auto& l : p.chain.lane) for (int s : l) if (wanted(s))
    {
        const int d = b.sound.chain.freeSlot(); b.sound.chain.slot[d] = p.chain.slot[s]; b.sound.chain.lane[Pre].push_back(d); std::copy(p.v[p.scene] + onOf(s), p.v[p.scene] + onOf(s) + PerSlot, b.sound.v[0] + onOf(d)); if (startsOff(p.chain.slot[s].type)) b.sound.v[0][onOf(d)] = 0;      // Freeze faengt erst auf Tritt
        for (auto m : p.move) if (m.used() && m.val >= onOf(s) && m.val < onOf(s) + PerSlot) { m.val += onOf(d) - onOf(s); m.on = m.on && (m.scenes >> p.scene & 1); m.scenes = 0xff; b.sound.move[moved++] = m; }
    }
    return b;
}
std::vector<int> GlutkernProcessor::insertBoard(const Board& b, int lane, int index, int* lost)      // Plaetze der neuen Bausteine, leer wenn sie nicht hineinpassen. lost: bewegte Regler ohne freien Platz
{
    int room = 0; for (auto& s : current.slot) room += s.type < 0; if (b.size() == 0 || b.size() > room || ! isPositiveAndBelow(lane, (int) NumLanes)) return {}; if (! current.split) lane = Pre;
    remember(); auto p = patch(); std::vector<int> made; index = jlimit(0, (int) p.chain.lane[lane].size(), index); if (lost) *lost = 0;
    for (int s : b.row())
    {
        const int d = p.chain.freeSlot(); p.dropMoves(d); p.chain.slot[d] = b.sound.chain.slot[s]; p.chain.insert(d, lane, index++); made.push_back(d); for (auto& x : p.v) std::copy(b.sound.v[0] + onOf(s), b.sound.v[0] + onOf(s) + PerSlot, x + onOf(d));      // in jeder Szene gleich
        for (auto m : b.sound.move) if (m.used() && m.val >= onOf(s) && m.val < onOf(s) + PerSlot) { bool put = false; for (auto& q : p.move) if (! q.used()) { q = m; q.val += onOf(d) - onOf(s); put = true; break; } if (! put && lost) ++*lost; }
    }
    apply(p, true); edited(); return made;
}
