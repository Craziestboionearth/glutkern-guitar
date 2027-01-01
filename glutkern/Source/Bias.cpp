#include "Bias.h"
#include "PluginProcessor.h"
using namespace juce;

File bias::root() { return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("PositiveGrid/BIAS_X"); }
bool bias::present() { return root().getChildFile("GlobalPresets/bank.json").existsAsFile(); }

String bias::mark(const ValueTree& t)
{
    const auto p = gk::Patch::fromTree(t); String s; for (auto& l : p.chain.lane) { for (int x : l) s << x << ","; s << "|"; } s << int(p.chain.split); for (int k = 0; k < gk::NumSlots; ++k) if (p.chain.slot[k].type >= 0) s << k << gk::info(p.chain.slot[k].type).id << File::createFileWithoutCheckingPath(p.chain.slot[k].file).getFileName() << File::createFileWithoutCheckingPath(p.chain.slot[k].file2).getFileName();
    for (int c = 0; c < gk::NumScenes; ++c) if (p.valid[c]) { s << "S" << c; for (int k = 0; k < gk::NumSlots; ++k) if (p.chain.slot[k].type >= 0) for (int i = 0; i < gk::PerSlot; ++i) { const float n = p.v[c][gk::onOf(k) + i]; if (i < 9) s << " " << roundToInt(n * 1000); else if (gk::lateKnob(p.chain.slot[k].type, i - 1, n)) s << "r" << i << " " << roundToInt(n * 1000); } for (int i = gk::MixBase; i < gk::NumVals; ++i) s << " " << roundToInt(p.v[c][i] * 10); }
    for (auto& m : p.move) if (m.used()) s << "B" << m.val << " " << m.source << " " << m.shape << " " << m.beat << " " << m.way << " " << m.scenes << " " << int(m.on) << " " << roundToInt(m.rate * 100) << " " << roundToInt(m.depth * 1000) << " " << roundToInt(m.sens * 100) << " " << roundToInt(m.lag); if (! (p.tune == gk::Tune())) s << "T" << p.tune.mode << " " << p.tune.limit << " " << int(p.tune.chords); return String::toHexString(s.hashCode64());
}
bool bias::untouched(const File& f)
{
    const auto x = parseXML(f); if (! x) return false; auto t = ValueTree::fromXml(*x);
    if (t.hasProperty("herkunft")) { if (int(t["format"]) == 5) t.setProperty("format", 6, nullptr); return t["herkunft"].toString() == mark(t); }   // Rohwerte vergleichen, sonst gaelte die Umrechnung von Wah und Phaser als Bearbeitung
    // Vor Format 5 gab es keinen Fingerabdruck: unveraendert ist nur, was im selben Schwung wie der damalige Klangabgleich geschrieben wurde.
    const auto ref = library::root().getChildFile("abgleich.txt"); return ref.existsAsFile() && int(t["format"]) == 4 && std::abs((f.getLastModificationTime() - ref.getLastModificationTime()).inSeconds()) < 300;
}
// Kleine Reglerkorrekturen je Preset aus dem Hoervergleich ganzer Signalketten (feinabgleich.txt in der Bibliothek)
static void fineTune(const String& id, gk::Patch& p)
{
    StringArray lines; library::root().getChildFile("feinabgleich.txt").readLines(lines);
    for (auto& l : lines) if (l.startsWith(id + "|")) { const auto a = StringArray::fromTokens(l, "|", ""); if (a.size() < 7) return;
        // Feld 8 und 9: Sounds, die schon im Original grell sind, bekommen ein dunkleres Mikrofon und einen tieferen High Cut
        if (a.size() > 9) for (int s = 0; s < gk::NumSlots; ++s) if (p.chain.slot[s].type == gk::TCab) for (auto& x : p.v) { auto& m = x[gk::knobOf(s, 1)]; m = jlimit(0.0f, 1.0f, m + a[8].getFloatValue() * 0.1f); auto& h = x[gk::knobOf(s, 3)]; h = jmin(h, gk::info(gk::TCab).k[3].norm(a[9].getFloatValue())); }
        if (a.size() > 7 && p.chain.split) for (auto& x : p.v) { const float d = 6 * jlimit(-1.5f, 1.5f, a[7].getFloatValue()); x[gk::MixA] = jlimit(-40.0f, 12.0f, x[gk::MixA] + d); x[gk::MixB] = jlimit(-40.0f, 12.0f, x[gk::MixB] - d); } for (int s = 0; s < gk::NumSlots; ++s) if (p.chain.slot[s].type == gk::TTube) for (auto& x : p.v) for (int k = 0; k < 6; ++k) { auto& y = x[gk::knobOf(s, k)]; y = jlimit(0.0f, 1.0f, y + jlimit(-0.3f, 0.3f, a[k + 1].getFloatValue())); } return; }
}
bool bias::convert(const File& f, gk::Patch& out, const String& id)
{
    const auto j = JSON::parse(f); if (! gk::Patch::isBias(j)) return false;
    static const var amps = JSON::parse(File("/Library/Application Support/PositiveGrid/BIAS_X/Resources/HTML/gear/ampDisplayInfo.json"))["data"];
    const auto nams = JSON::parse(root().getChildFile("Models/nam.json"));
    const auto kind = [&](const String& id) -> String { const auto c = amps[Identifier(id.isEmpty() ? "x" : id)]["categoryKey"].toString(); return c.startsWith("Low") ? "clean" : c.startsWith("High") ? "high" : c == "Bass" ? "bass" : c == "Acoustic" ? "acoustic" : "crunch"; };
    const auto file = [&](const String& profile) -> String
    {
        const auto want = profile.removeCharacters("-").toLowerCase();
        if (auto* a = nams.getArray()) for (auto& x : *a) if (x[0].toString().removeCharacters("-").toLowerCase() == want)
        {
            const File src(x[1]["modelPath"].toString()); if (src.existsAsFile()) return library::import(src, library::models()).getFullPathName();
            const auto have = library::resolve(src.getFullPathName(), library::models()); if (have.existsAsFile()) return have.getFullPathName();
        }
        return {};
    };
    const auto impulse = [&](const String& path) -> String
    {
        if (path.isEmpty()) return {}; const File src(path.startsWith("file://") ? URL(path).getLocalFile().getFullPathName() : path); if (File::isAbsolutePath(path) && src.existsAsFile()) return library::import(src, library::cabs()).getFullPathName();
        const auto have = library::resolve(path, library::cabs()); return have.existsAsFile() ? have.getFullPathName() : String();
    };
    out = gk::Patch::fromBias(j, kind, file, impulse); fineTune(id.isNotEmpty() ? id : f.getParentDirectory().getFileName(), out); if (out.name.isEmpty()) out.name = f.getFileNameWithoutExtension(); return true;
}
std::vector<bias::Item> bias::scan()
{
    std::vector<Item> r; const auto dir = root().getChildFile("GlobalPresets"); const auto all = JSON::parse(dir.getChildFile("bank.json"));
    if (auto* bs = all["LiveBanks"].getArray()) for (auto& b : *bs)
    {
        const auto d = dir.getChildFile(b["bank_uuid"].toString()); const auto list = JSON::parse(d.getChildFile("preset.json")); std::vector<Item> bank;
        if (auto* ps = list["LivePresets"].getArray()) for (auto& p : *ps) { Item i; i.uuid = p["preset_uuid"].toString(); i.source = d.getChildFile(i.uuid).getChildFile("data.json"); i.bank = b["bank_name"].toString(); i.name = p["preset_name"].toString().trim(); i.favourite = p["is_favorite"]; i.order = p["display_order"]; if (i.source.existsAsFile()) bank.push_back(i); }
        std::stable_sort(bank.begin(), bank.end(), [](auto& x, auto& y) { return x.order < y.order; });
        StringArray used; for (auto& i : bank) { auto n = i.name; for (int k = 2; used.contains(n, true); ++k) n = i.name + " " + String(k); i.name = n; used.add(n); r.push_back(i); }
    }
    return r;
}
File bias::target(const Item& i) { return library::presets().getChildFile(File::createLegalFileName("BIAS " + i.bank)).getChildFile(File::createLegalFileName(i.name) + ".glut"); }
