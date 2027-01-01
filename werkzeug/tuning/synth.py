# Gezupfte Saiten mit bekannter Wahrheit: je Saite eine Spur, dazu das Soll mit tieferer Saite 6. 44,1 kHz.
import numpy as np, json, os, sys
SR=44100; OPEN=[40,45,50,55,59,64]; BB=[1.3e-4,9e-5,6e-5,1.4e-4,7e-5,4e-5]
def hz(m): return 440*2**((m-69)/12)
class Syn:
    def __init__(s,seed,pick=0.13,pu=0.09,cut=3500): s.r=np.random.default_rng(seed); s.pick=pick; s.pu=pu; s.cut=cut; s.det=s.r.normal(0,3,6)
    # Ereignis: (Zeit, Saite 0=tief, Bund, Dauer, Pegel, Mute, Bend [(t,Halbtoene)...])
    def note(s,st,fret,dur,vel,mute=False,bend=None,shift=0):
        n=int(dur*SR); t=np.arange(n)/SR; m=OPEN[st]+fret+shift; r=np.random.default_rng(int(s.seedn)); L=2**(-fret/12)
        cents=s.det[st]+ (6*vel)*np.exp(-t/0.08); f=hz(m)*2**(cents/1200)
        if bend: f=f*2**(np.interp(t,[b[0] for b in bend],[b[1] for b in bend])/12)
        ph=2*np.pi*np.cumsum(f)/SR; y=np.zeros(n); f0=hz(m); B=BB[st]/L**2; pk=min(.45,s.pick/L*r.uniform(.8,1.2)); pu=min(.48,s.pu/L)
        for k in range(1,70):
            fk=k*f0*np.sqrt(1+B*k*k)
            if fk>9000: break
            a=np.sin(np.pi*k*pk)/k*np.sin(np.pi*k*pu)*r.uniform(.75,1.25)/(1+(fk/s.cut)**4)**.5/(1+(fk/(600+2500*vel))**2)**.5
            tau=(1.6 if st<3 else 1.0)*L/(1+fk/1400) if not mute else r.uniform(.04,.07)/(1+fk/700)
            y+=a*np.exp(-t/tau)*(1-np.exp(-t/0.0006))*np.sin(ph*k*np.sqrt(1+B*k*k)+r.uniform(-.5,.5))
        b=r.normal(0,1,n)*np.exp(-t/0.0025); b=np.convolve(b,np.ones(6)/6,'same'); y=y*3+b*0.012*(2 if mute else 1)
        g=np.ones(n); q=min(n,int(.006*SR)); g[-q:]=np.linspace(1,0,q); return y*vel*g
    def render(s,ev,total,shift6=0,glob=0):
        out=np.zeros((6,int(total*SR)+1)); base=int(s.r.integers(1<<30)) if not hasattr(s,'base') else s.base; s.base=base
        for i,e in enumerate(ev):
            s.seedn=base+i; t,st,fr,d,v=e[:5]; mu=e[5] if len(e)>5 else False; be=e[6] if len(e)>6 else None
            y=s.note(st,fr,d,v,mu,be,glob+(shift6 if st==0 else 0)); a=int(t*SR); y=y[:out.shape[1]-a]; out[st,a:a+len(y)]+=y
        return out
def strum(t,fr,d,v,down=True,gap=.004,**k):
    e=[]; o=[i for i in range(6) if fr[i] is not None]; o=o if down else o[::-1]
    for j,i in enumerate(o): e.append((t+j*gap,i,fr[i],d,v)+((True,) if k.get('mute') else ()))
    return e
x=None
def cases():
    r=np.random.default_rng(5); C={}
    for v in (.35,.7,1.): C['tief_v%d'%(v*100)]=[(.1+i*.6,0,f,.58,v) for i,f in enumerate([0,1,2,3,4,0,3,2])]
    C['tief_schnell']=[(.1+i*.13,0,f,.128,.8) for i,f in enumerate([0,0,3,0,2,0,1,0,4,3,2,0,0,0,3,3,2,2,1,0]*2)]
    C['mute_tief']=[(.1+i*.14,0,f,.138,.9,True) for i,f in enumerate([0,0,0,0,3,3,2,2,0,0,1,1,0,0,4,4]*2)]
    C['bend_tief']=[(.1,0,3,1.2,.8,False,[(0,0),(.3,0),(.5,1),(.9,1),(1.1,0)]),(1.4,0,4,1.2,.8,False,[(0,0),(.2,0),(.45,2),(.8,2),(1.1,0)]),(2.7,0,0,1.2,.8,False,[(0,0),(.25,0),(.4,.5),(.6,0),(.75,.5),(.9,0)])]
    C['andere']=[(.1+i*.3,s,f,.29,.7) for i,(s,f) in enumerate([(1,0),(1,2),(1,3),(1,5),(2,0),(2,2),(2,3),(2,5),(3,0),(3,2),(3,4),(4,0),(4,1),(4,3),(5,0),(5,3),(5,7),(5,12),(4,5),(3,7),(2,7),(1,7)])]
    C['andere_akkord']=sum([strum(.1+i*.7,f,.68,.6) for i,f in enumerate([[None,0,2,2,1,0],[None,3,2,0,1,0],[None,None,0,2,3,2],[None,0,2,2,2,0],[None,2,4,4,None,None],[None,0,0,None,None,None],[None,3,3,None,None,None],[None,7,9,9,None,None],[None,None,2,4,None,None],[None,7,6,None,None,None]])],[])
    C['barre_power']=sum([strum(.1+i*.6,[f,f,f,None,None,None],.58,.7) for i,f in enumerate([0,3,1,0,4,2,0,3])],[])
    C['e_power']=sum([strum(.1+i*.6,[f,f+2,f+2,None,None,None],.58,.7) for i,f in enumerate([0,3,1,0,4,2])],[])
    C['barre_mute']=sum([strum(.1+i*.15,[f,f,f,None,None,None],.148,.9,mute=True,gap=.002) for i,f in enumerate([0,0,0,3,3,0,0,1,1,0,0,2,2,4,4,0]*2)],[])
    C['offen_akkord']=sum([strum(.1+i*1.,f,.98,.6) for i,f in enumerate([[0,2,2,0,0,0],[3,2,0,0,0,3],[0,2,2,1,0,0],[1,3,3,2,1,1],[3,2,0,0,3,3],[0,None,0,1,0,None]])],[])
    p=[]; mel=[(2,2),(2,3),(1,7),(2,5),(3,0),(2,2),(2,3),(2,0),(3,2),(2,4),(3,4),(4,0)]
    for i,(s,f) in enumerate(mel): p+= [(.1+i*.4,0,0,.395,.7),(.3+i*.4,s,f,.195,.6)]
    C['orgelpunkt']=p
    C['tief_5bis12']=[(.1+i*.4,0,f,.38,.7) for i,f in enumerate([5,6,7,8,9,10,11,12])]
    C['barre_5bis12']=sum([strum(.1+i*.6,[f,f,f,None,None,None],.58,.7) for i,f in enumerate([5,7,8,10,12])],[])
    C['quart_a_saite']=sum([strum(.1+i*.6,[None,f,f,None,None,None],.58,.7) for i,f in enumerate([0,2,3,5,7])],[])
    return C
if __name__=='__main__':
    o=sys.argv[1]; os.makedirs(o,exist_ok=True); meta={}
    for gi,(pk,pu,cut) in enumerate([(.13,.06,3800),(.17,.24,2800)]):          # Steg, Hals
        for i,(n,ev) in enumerate(cases().items()):
            T=max(e[0]+e[3] for e in ev)+.2; s=Syn(100*gi+i,pk,pu,cut); a=s.render(ev,T); b=s.render(ev,T,-2); k=n+('_steg' if gi==0 else '_hals')
            g=.35/np.abs(a.sum(0)).max(); noise=np.random.default_rng(1).normal(0,3e-5,a.shape[1])
            (a.sum(0)*g+noise).astype(np.float32).tofile(f'{o}/{k}.in'); (a[0]*g).astype(np.float32).tofile(f'{o}/{k}.tief'); (b.sum(0)*g).astype(np.float32).tofile(f'{o}/{k}.soll'); (b[0]*g).astype(np.float32).tofile(f'{o}/{k}.solltief'); (a*g).astype(np.float32).tofile(f'{o}/{k}.saiten')
            meta[k]=dict(ev=[list(e) for e in ev])
    json.dump(meta,open(f'{o}/meta.json','w'))
