import numpy as np, torch, glob, scipy.signal as ss, sys
SR=44100; D=10; fs=SR/D; HOP=int(SR*.004)
FQ=70*2**(np.arange(0,144)/36)           # Drittel-Halbton, 70..1100 Hz
WS=(.022,.046)
def table():
    T=[]
    for w in WS:
        N=int(round(w*fs)); n=np.arange(N)-N+1; h=np.sin(np.pi*(np.arange(N)+.5)/N)**1.0; h/=h.sum(); T.append((np.cos(2*np.pi*FQ[:,None]*n/fs)*h, np.sin(2*np.pi*FQ[:,None]*n/fs)*h))
    return T
TB=table(); SOS=ss.butter(4,1200/(SR/2),output='sos')
def feats(x):
    y=ss.sosfilt(SOS,x)[::D]; out=[]; nh=len(x)//HOP; at=(np.arange(nh)*HOP)//D
    for (c,s) in TB:
        N=c.shape[1]; fr=np.lib.stride_tricks.sliding_window_view(np.concatenate([np.zeros(N-1),y]),N)[at]; out.append((fr@c.T)**2+(fr@s.T)**2)
    F=np.concatenate(out,1); mx=F.max(1,keepdims=True)+1e-12; L=10*np.log10(F/mx+1e-5)/25+1; return np.concatenate([L,np.clip(10*np.log10(mx)/50+1,-1,1)],1).astype(np.float32)
# Ziele: Ton 0..12 = E2..E3 tiefster Ton, 13 = hoeher, 14 = still; Art 0 allein, 1 Quarte darueber (Barré), 2 anderes
def load(f):
    z=np.load(f); F=feats(z['x']); p,a,e=target(z['p'],z['w']); m=multi(z['p'],z['w']); n=min(len(F),len(p)); return F[:n],p[:n],m[:n]
def target(p,w):
    n=p.shape[1]; tot=w.sum(0)+1e-14; loud=w>tot*10**(-2.6); on=np.isfinite(p)&loud; q=np.where(on,p,999); lo=q.min(0); pit=np.where(lo<900,np.clip(np.round(lo)-40,0,13),14); pit[tot<1e-8]=14
    low=np.argmin(q,0); art=np.full(n,2); cnt=on.sum(0); d=np.sort(q,0); solo=(d[1]>900)|(d[1]-d[0]<.5); s1=d[1]-d[0]; s2=np.where(d[2]>900,10,d[2]-d[0]); art[(np.abs(s1-5)<.5)&(np.abs(s2-10)<.5)]=1; art[solo]=0; e6=(low==0)
    return pit.astype(np.int64),art.astype(np.int64),e6
class Net(torch.nn.Module):
    # 0..36: klingt der Ton E2+i (E2..E5), 37..49: tiefster Ton E2..E3, 50: hoeher, 51: still
    def __init__(s,h=(128,96)):
        super().__init__(); s.a=torch.nn.Linear(289,h[0]); s.b=torch.nn.Linear(h[0],h[1]); s.c=torch.nn.Linear(h[1],52)
    def forward(s,x): return s.c(torch.relu(s.b(torch.relu(s.a(x)))))
def multi(p,w):
    n=p.shape[1]; tot=w.sum(0)+1e-14; on=np.isfinite(p)&(w>tot*10**(-2.4)); M=np.zeros((n,37),np.float32); q=np.round(p-40)
    for s in range(6): i=np.where(on[s]&(q[s]>=0)&(q[s]<37))[0]; M[i,q[s][i].astype(int)]=1
    return M
if __name__=='__main__':
    torch.set_num_threads(4); torch.manual_seed(1); fs_=sorted(glob.glob('lern/*.npz')); X=[];A=[];M=[];V=[]
    from concurrent.futures import ProcessPoolExecutor
    import lern_neu as L
    with ProcessPoolExecutor(4) as ex:
        for i,(F,p,m) in enumerate(ex.map(L.load,fs_,chunksize=4)): X.append(F);A.append(p);M.append(m);V.append(np.full(len(F),i%15==0))
    X=torch.tensor(np.concatenate(X));A=torch.tensor(np.concatenate(A));M=torch.tensor(np.concatenate(M));V=torch.tensor(np.concatenate(V)); tr=torch.where(~V)[0]; va=torch.where(V)[0]; print(X.shape,flush=True)
    net=Net(); ep=int(sys.argv[1]); bs=2048; opt=torch.optim.AdamW(net.parameters(),2e-3,weight_decay=1e-3); st=ep*(len(tr)//bs); sch=torch.optim.lr_scheduler.OneCycleLR(opt,6e-3,st); ce=torch.nn.CrossEntropyLoss(); bc=torch.nn.BCEWithLogitsLoss()
    for e in range(ep):
        pm=tr[torch.randperm(len(tr))]
        for i in range(0,len(tr)//bs*bs,bs):
            j=pm[i:i+bs]; o=net(X[j]+.03*torch.randn(bs,289)); l=ce(o[:,37:],A[j])+6*bc(o[:,:37],M[j]); opt.zero_grad(); l.backward(); opt.step(); sch.step()
        with torch.no_grad(): o=net(X[va]); pa=o[:,37:].argmax(1); lowT=A[va]<=4; lowP=pa<=4; mp=o[:,:37]>0; mt=M[va]>0; print(e,'Ton %.3f | tief erkannt %.3f, falsch tief %.4f | Toene gefunden %.3f, erfunden %.3f'%((pa==A[va]).float().mean(),(lowP&lowT).sum()/lowT.sum(),(lowP&~lowT).sum()/(~lowT).sum(),(mp&mt).sum()/mt.sum(),(mp&~mt).sum()/mp.sum()),flush=True)
    torch.save(net.state_dict(),'netz_neu.pt'); np.concatenate([q.detach().numpy().ravel() for m in (net.a,net.b,net.c) for q in (m.weight,m.bias)]).astype(np.float32).tofile('netz_neu.f32')
