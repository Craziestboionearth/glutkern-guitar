# aktionen.py: schreibt Tests/aktionen.h (Funktion -> Schluessel) aus der Reihenfolge der installierten Version plus Anhang; bricht ab, wenn sich Altes verschoben hat
import re
def pairs(d):
    e=re.search(r'namespace action \{ enum \{(.*?)\};',open(d+'/Source/Midi.h').read(),re.S)[1]; names=[x.split('=')[0].strip() for x in e.split(',')][:-1]
    t=open(d+'/Source/PluginProcessor.cpp').read(); k=re.findall(r'\{ "([a-z0-9_]+)", "',re.search(r'const ActionName actions\[\] \{(.*?)\};\n',t,re.S)[1]); assert len(names)==len(k); return list(zip(names,k))
a,b=pairs('vergleich/basis/glutkern'),pairs('glutkern'); assert b[:len(a)]==a,'VERSCHOBEN'; print('alt',len(a),'neu',b[len(a):])
open('glutkern/Tests/aktionen.h','w').write('''// Jede Funktion mit ihrem Schluessel in midi.xml. Neue nur anhaengen (werkzeug/aktionen.py), sonst sind Belegungen vertauscht.
#pragma once
static void actionTable()
{
    const std::pair<int, const char*> t[] {
'''+''.join('        { action::%s, "%s" },\n'%x for x in b)+'''    };
    String bad; int at = action::PresetPrev; for (auto& [n, k] : t) { if (n != at++ || GlutkernProcessor::targetFromKey(k) != n) bad << k << " "; } check(bad.isEmpty() && at == action::End, "Jede Funktion hat ihren Schluessel", bad);
}
''')
