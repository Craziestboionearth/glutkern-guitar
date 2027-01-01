# netz.f32 -> TiefsaiteNetz.h: je Zeile ein Massstab und Gewichte in 8 Bit als Hex-Text
import numpy as np, sys
w=np.fromfile('netz.f32',np.float32); S=[(289,128),(128,96),(96,52)]; p=0; sc=[]; bi=[]; hx=[]
for i,o in S:
    M=w[p:p+i*o].reshape(o,i); p+=i*o; B=w[p:p+o]; p+=o; m=np.abs(M).max(1)/127; sc+=list(m); bi+=list(B); hx.append(np.round(M/m[:,None]).astype(int).ravel())
assert p==len(w); q=''.join('%02x'%(v&255) for v in np.concatenate(hx))
L=['// Von werkzeug/tuning/netz_schreiben.py erzeugt, nicht von Hand aendern. Gewichte des Tonerkenners fuer Tiefsaite.h.','#pragma once','#include <vector>','#include "Tiefsaite.h"','namespace gk','{','inline const std::vector<float>& lowStringWeights()','{']
f=lambda a:', '.join('%.6gf'%v if ('.' in '%.6g'%v or 'e' in '%.6g'%v) else '%.1ff'%v for v in a)
L+=['    static const float scale[] { %s };'%f(sc),'    static const float bias[] { %s };'%f(bi),'    static const char* text ='] + ['        "%s"'%q[k:k+240] for k in range(0,len(q),240)]
L[-1]+=';'
L+=['''    static const std::vector<float> all = []
    {
        std::vector<float> w; w.reserve((size_t) NoteNet::size()); const int in[] { NoteNet::In, NoteNet::H1, NoteNet::H2 }, out[] { NoteNet::H1, NoteNet::H2, NoteNet::Out }; const char* p = text; int row = 0; const auto hex = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
        for (int l = 0; l < 3; ++l) { for (int j = 0; j < out[l]; ++j) for (int i = 0; i < in[l]; ++i, p += 2) w.push_back(float((signed char) (hex(p[0]) * 16 + hex(p[1]))) * scale[row + j]); for (int j = 0; j < out[l]; ++j) w.push_back(bias[row + j]); row += out[l]; } return w;
    }();
    return all;
}
}''']
open('../../glutkern/Source/TiefsaiteNetz.h','w').write('\n'.join(L)+'\n')
