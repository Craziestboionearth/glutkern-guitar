# Offene Tunings: wie oft raet eine Tonhoehen-Regel die falsche Saite, und was schafft das Herausloesen selbst mit bekanntem Griff?
import numpy as np, subprocess
from guete import *
from synth import Syn, strum, OPEN
TUN={'Drop D':[-2,0,0,0,0,0],'Double Drop D':[-2,0,0,0,0,-2],'DADGAD':[-2,0,0,0,-2,-2],'Open G':[-2,-2,0,0,0,-2],'Open D':[-2,0,0,-1,-2,-2]}
print('Einzeltoene, falsche Verschiebung in % der Griffbrettstellen. Regel: jede Tonhoehe gehoert zur Saite mit dem kleinsten Bund')
for n,t in TUN.items():
    r=[]
    for hi in (4,7,12):
        bad=tot=0
        for s in range(6):
            for f in range(hi+1):
                m=OPEN[s]+f; g=max(q for q in range(6) if OPEN[q]<=m); tot+=1; bad+=t[g]!=t[s]
        r.append('bis Bund %d: %2.0f %%'%(hi,100*bad/tot))
    print('  %-14s'%n,', '.join(r))
print('Akkorde, alle Toene und Saiten bekannt (Obergrenze). Falschanteil dB clean ohne -> mit | verzerrt ohne -> mit')
CH=[[None,0,2,2,1,0],[None,3,2,0,1,0],[0,2,2,0,0,0],[3,2,0,0,0,3],[None,None,0,2,3,2],[None,0,2,2,2,0]]
def f6(ev,n):
    f=np.zeros((6,n),np.float32)
    for t,s,fr,d,*_ in ev: f[s,int(t*SR):int((t+d)*SR)]=440*2**((OPEN[s]+fr-69)/12)
    return f
for n,t in TUN.items():
    ev=sum([strum(.1+i*.8,c,.78,.6) for i,c in enumerate(CH)],[]); T=5.1; s=Syn(7); a=s.render(ev,T); soll=a.copy()
    for q in range(6):
        if t[q]: soll[q]=s.render(ev,T,0,t[q])[q]
    g=.35/np.abs(a.sum(0)).max(); a*=g; soll*=g; x=a.sum(0); x.astype(np.float32).tofile('tmp/o.in'); f6(ev,a.shape[1]).tofile('tmp/o.f6'); y=x.copy()
    for q in range(6):
        if t[q]: subprocess.run(['./orakel3','tmp/o.in','tmp/o.f6','tmp/o.p','12','0','1',str(q)],check=True); p=np.fromfile('tmp/o.p',np.float32); subprocess.run(['./verschieb','tmp/o.p','tmp/o.p','tmp/o.q',str(t[q])],check=True); y+=np.fromfile('tmp/o.q',np.float32)-p
    N=notes(ev); m=lambda Y:np.median([score2(Y,soll,*k) for k in N],0); z=lambda Y:np.median([score(dist(Y),dist(soll.sum(0)),*k) for k in N],0); print('  %-14s'%n,'%5.1f -> %5.1f | %5.1f -> %5.1f   (fehlt %5.1f -> %5.1f)'%(m(x)[0],m(y)[0],z(x)[0],z(y)[0],m(x)[1],m(y)[1]))
