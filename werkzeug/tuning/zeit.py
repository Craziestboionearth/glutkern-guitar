# Zeit vom Anschlag bis zur richtigen Tonhoehe, Laufzeit des tiefen Wegs, Tonhoehenfehler in Cent
import numpy as np, subprocess, sys
from synth import Syn, strum, SR
from guete import spec
r=np.random.default_rng(3); C={}
def mk(low):
    ev=[]; t=.1
    for i in range(24):
        s=int(r.integers(1,5)); ev.append((t,s,int(r.integers(2,9)),.24,.7)); t+=.26; ev+=low(t,i%5); t+=.32
    return ev
C['Einzelton nach fremdem Ton']=mk(lambda t,f:[(t,0,f,.3,.7)])
C['Ein-Finger-Powerchord']=mk(lambda t,f:strum(t,[f]*3+[None]*3,.3,.7))
C['E-Form-Powerchord']=mk(lambda t,f:strum(t,[f,f+2,f+2]+[None]*3,.3,.7))
C['offener Akkord']=mk(lambda t,f:strum(t,[[0,2,2,0,0,0],[3,2,0,0,0,3],[0,2,2,1,0,0],[1,3,3,2,1,1],[3,2,0,0,3,3]][f],.3,.7))
C['Palm Mute']=mk(lambda t,f:[(t,0,f,.3,.9,True)])
for n,ev in C.items():
    A=[];V=[]; miss=0
    for pu,pk in ((.06,.13),(.24,.17)):
        s=Syn(11,pk,pu,3500); a=s.render(ev,max(e[0]+e[3] for e in ev)+.1); x=a.sum(0); (x*.3/np.abs(x).max()).astype(np.float32).tofile('tmp/z.in'); subprocess.run(['./lauf','tmp/z.in','tmp/z.y','-2','0','4','44100','tmp/z.log'],stderr=subprocess.PIPE,check=True); L=[l.split() for l in open('tmp/z.log')]; T=np.array([float(l[0]) for l in L]); g=np.array([float(l[3]) for l in L]); d=np.array([float(l[5][1:]) for l in L]); low=np.array([int(l[1]) for l in L])
        for e in ev:
            if e[1]: continue
            i=np.searchsorted(T,e[0]); w=np.where((g[i:i+200]>.5)&(low[i:i+200]==40+e[2]))[0]
            if len(w)==0: miss+=1
            else: A.append((T[i+w[0]]-e[0])*1000)
        V+=list(d[g>.99])
    print('%-28s Mitte %3.0f ms, 90%% unter %3.0f ms, laengste %3.0f ms, verpasst %d von %d | Laufzeit tiefer Weg Mitte %.0f ms, 95%% %.0f ms'%(n,np.median(A),np.percentile(A,90),max(A),miss,len(A)+miss,np.median(V),np.percentile(V,95)))
import json
meta=json.load(open('sig/meta.json')); c=[]
for k in ('tief_v70_steg','tief_v70_hals'):
    subprocess.run(['./lauf',f'sig/{k}.in','tmp/c.y','-2','0','4'],stderr=subprocess.PIPE); Y,S=np.fromfile('tmp/c.y',np.float32),np.fromfile(f'sig/{k}.soll',np.float32)
    for e in meta[k]['ev']:
        a,b=int((e[0]+.12)*SR),int((e[0]+.55)*SR); f0=440*2**((38+e[2]-69)/12); fr=np.fft.rfftfreq(1<<18,1/SR); P=[]
        for q in (Y,S):
            z=np.abs(np.fft.rfft(q[a:b]*np.hanning(b-a),1<<18)); v=[fr[m][np.argmax(z[m])]/h for h in (2,3,4) for m in [(fr>f0*h*.97)&(fr<f0*h*1.03)]]; P.append(v)
        c+=list(1200*np.log2(np.array(P[0])/np.array(P[1])))
print('Tonhoehenfehler Einzeltoene: Mitte %.1f Cent, groesster %.1f Cent'%(np.median(np.abs(c)),np.max(np.abs(c))))
