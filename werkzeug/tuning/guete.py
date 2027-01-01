# Falschanteil: Energie an Stellen, an denen das Soll nichts hat. Fehlanteil: Energie des Solls, die im Ergebnis fehlt. In dB, je Ton ab 60 ms nach dem Anschlag.
import numpy as np
from scipy.ndimage import maximum_filter1d
SR=44100
def spec(y,a,b): w=y[a:b]*np.hanning(b-a); return np.abs(np.fft.rfft(w,1<<16))**2
def score(y,s,t0,t1):
    a,b=int(t0*SR),int(t1*SR); Y,S=spec(y,a,b),spec(s,a,b); w=int((2.2/(t1-t0)+5)/(SR/65536))*2+1; g=lambda A,B:10*np.log10(np.maximum(0,A-4*maximum_filter1d(B,w)).sum()/A.sum()+1e-6); return g(Y,S),g(S,Y)
def dist(x,g=30,lv=None):
    import scipy.signal as ss
    k=g/ (np.abs(x).max() if lv is None else lv); z=ss.sosfilt(ss.butter(1,120/(SR/2),'high',output='sos'),x)*k; u=ss.resample_poly(z,4,1); u=np.tanh(u+.15)-np.tanh(.15); return ss.sosfilt(ss.butter(2,[90/(SR/2),4500/(SR/2)],'band',output='sos'),ss.resample_poly(u,1,4))
def notes(ev,off=.06):
    q=sorted(e[0] for e in ev); ts=[t for i,t in enumerate(q) if i==0 or t-q[i-1]>.03]; out=[]
    for i,t in enumerate(ts):
        e=[q for q in ev if abs(q[0]-t)<.05]; t1=min(max(q[0]+q[3] for q in e),ts[i+1] if i+1<len(ts) else 1e9)-.01
        if t1-t-off>.05: out.append((t+off,min(t1,t+off+.25)))
    return out
def score2(y,P,t0,t1):
    # P: Einzelspuren des Solls, Leistungen addiert, damit Phasenlagen zwischen Saiten nicht zaehlen
    a,b=int(t0*SR),int(t1*SR); Y=spec(y,a,b); S=sum(spec(q,a,b) for q in P); w=int((2.2/(t1-t0)+5)/(SR/65536))*2+1; g=lambda A,B:10*np.log10(np.maximum(0,A-4*maximum_filter1d(B,w)).sum()/A.sum()+1e-6); return g(Y,S),g(S,Y)
