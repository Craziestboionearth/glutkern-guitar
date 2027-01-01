# Zufaelliges Gitarrenspiel aus synth.py fuer das Erkennernetz. Ziel je Schritt: tiefster klingender Ton, und was dazu klingt.
import numpy as np, sys, os, synth
from synth import Syn, strum, SR
def riff(r,T):
    ev=[]; t=.05; mode=r.integers(8)
    while t<T-.3:
        if r.random()<.12: mode=r.integers(8)
        d=float(r.choice([.09,.12,.15,.2,.3,.45,.8])); v=float(r.uniform(.25,1)); mu=bool(r.random()<.3 and d<.25)
        f=int(r.choice([0,0,0,1,2,3,4,5,6,7,8,9,10,12])); g=.0 if mu else float(r.uniform(0,.008)); ring=d*r.uniform(.8,1.02)
        def one(s,fr,dd=ring): return (t,s,fr,dd,v,mu,None)
        if mode==0: e=[one(0,f)]
        elif mode==1: s=int(r.integers(1,6)); e=[one(s,int(r.integers(0,15)))]
        elif mode==2: s=int(r.choice([0,0,0,1,2])); n=int(r.integers(2,4)); e=[(t+j*g,s+j,f,ring,v,mu,None) for j in range(n)]
        elif mode==3: s=int(r.choice([0,0,0,1,1,2])); q=[0,2,2]+([1,0,0] if s==0 and r.random()<.3 else []); n=len(q) if len(q)>3 else int(r.integers(2,4)); q=[a+(1 if s+j==4 else 0) for j,a in enumerate(q)]; e=[(t+j*g,s+j,f+q[j],ring,v,mu,None) for j in range(n)]
        elif mode==4:
            c=[[0,2,2,0,0,0],[3,2,0,0,0,3],[0,2,2,1,0,0],[1,3,3,2,1,1],[None,0,2,2,1,0],[None,3,2,0,1,0],[None,None,0,2,3,2],[None,0,2,2,2,0],[2,4,4,2,2,2],[3,None,0,0,3,3],[None,2,1,2,0,2]][int(r.integers(11))]
            n0=int(r.integers(0,3)); c=[x if j>=n0 and r.random()<.93 else None for j,x in enumerate(c)]; e=[(a,s,fr,ring,v,mu,None) for a,s,fr,*_ in strum(t,c,1,1,gap=max(g,.001),down=r.random()<.7)] if any(x is not None for x in c) else [one(0,0)]
        elif mode==5: # Orgelpunkt
            s=int(r.choice([0,0,1])); e=[(t,s,int(r.integers(0,5)) if s==0 and r.random()<.3 else 0,ring,v,False,None),(t+(ring*.5 if r.random()<.6 else 0),int(r.integers(s+1,5)),int(r.integers(0,10)),ring*.5,v*.8,False,None)]
        elif mode==6: # Bending, Rutschen
            s=int(r.integers(0,6)); b=float(r.choice([.3,.5,1,2,-1,-2])); a=float(r.uniform(.05,.25)); ring=max(ring,.35); d=max(d,.35); e=[(t,s,max(f,2),ring,v,False,[(0,0),(a,0),(a+r.uniform(.04,.2),b)])]
        else: # zwei beliebige Toene
            s=int(r.integers(0,4)); s2=int(r.integers(s+1,6)); f2=max(0,f+int(r.integers(-3,4))); e=[(t+a*g,x,y,ring,v,mu,None) for a,(x,y) in enumerate([(s,f),(s2,f2)])]
        ev+=e; t+=d+ (r.uniform(.05,.3) if r.random()<.1 else 0)
    return ev
def one(seed,T=20):
    r=np.random.default_rng(seed); s=Syn(seed,r.uniform(.05,.25),r.uniform(.04,.28),r.uniform(1800,5000)); s.det=r.normal(0,8,6)+r.normal(0,14)
    synth.BB[:]=list(np.array([1.3e-4,9e-5,6e-5,1.4e-4,7e-5,4e-5])*r.uniform(.5,1.7,6)); ev=[e for e in riff(r,T) if e[1]<6]
    # eine Saite kann nur einen Ton haben
    last={}; out=[]
    for e in sorted(ev,key=lambda e:e[0]):
        if e[1] in last: i=last[e[1]]; p=out[i]; out[i]=p[:3]+(min(p[3],max(.02,e[0]-p[0]+.003)),)+p[4:]
        last[e[1]]=len(out); out.append(e)
    a=s.render(out,T); g=10**(r.uniform(-24,-3)/20)/np.abs(a.sum(0)).max(); a*=g; hop=int(SR*.004); n=a.shape[1]//hop
    pit=np.full((6,n),np.nan)
    for t,st,fr,d,v,mu,be in out:
        i0,i1=int(np.ceil(t*SR/hop)),int((t+d)*SR/hop); tt=np.arange(i0,min(i1,n)); m=synth.OPEN[st]+fr+(np.interp(tt*hop/SR-t,[b[0] for b in be],[b[1] for b in be]) if be else 0); pit[st,tt]=m
    pw=np.stack([np.convolve(x*x,np.ones(882)/882)[:len(x)][::hop][:n] for x in a]); x=a.sum(0)+r.normal(0,10**(r.uniform(-90,-68)/20),a.shape[1]); hum=10**(r.uniform(-95,-65)/20); tt=np.arange(len(x))/SR
    x+=hum*sum(np.sin(2*np.pi*50*k*tt+k)/k for k in range(1,7)); return x.astype(np.float32),pit.astype(np.float32),pw.astype(np.float32)
if __name__=='__main__':
    a,b=int(sys.argv[1]),int(sys.argv[2]); os.makedirs('lern',exist_ok=True)
    for k in range(a,b): x,p,w=one(k); np.savez(f'lern/{k}.npz',x=x,p=p,w=w)
