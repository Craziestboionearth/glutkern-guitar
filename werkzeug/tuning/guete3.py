# Wie guete2, aber gerechter hinter Verzerrung: das Soll ist der Mittelwert ueber acht Phasenlagen zwischen tiefer Saite und Rest (tiefe Saite 0..14 ms versetzt).
# Sonst straft das Mass jedes Verfahren mit Laufzeit, sogar die perfekte Trennung. Dritte Spalte: wahre Spur durch den Transposer = bestmoegliches Ergebnis.
import numpy as np, json, subprocess, sys, os
from concurrent.futures import ProcessPoolExecutor
from guete import *
meta=json.load(open('sig/meta.json'))
def rf(f): return np.fromfile(f,np.float32).astype(float)
def late(y,ms): n=int(ms*SR/1000); return np.concatenate([np.zeros(n),y[:len(y)-n]])
def go(a):
    k,exe,net=a; y=f'tmp/{k}.{os.getpid()}'; subprocess.run([exe,f'sig/{k}.in',y,'-2','0','4'],check=True,stderr=subprocess.PIPE,env=dict(os.environ,**({'NETZ':net} if net else {}))); Y=rf(y); subprocess.run(['./verschieb',f'sig/{k}.in',f'sig/{k}.tief',y,'-2'],check=True); W=rf(y); os.remove(y)
    x=rf(f'sig/{k}.in'); tief=rf(f'sig/{k}.solltief'); st=rf(f'sig/{k}.saiten').reshape(6,-1); st[0]=tief; rest=st[1:].sum(0); D=[dist(rest+late(tief,m)) for m in range(0,16,2)]; N=notes(meta[k]['ev'],.03 if 'mute' in k else .06); r=[]
    for q in (x,Y,W): r.append(np.median([score2(q,st,*n) for n in N],0))
    d=[]
    for q in map(dist,(x,Y,W)):
        o=[]
        for t0,t1 in N:
            i,j=int(t0*SR),int(t1*SR); S=np.mean([spec(v,i,j) for v in D],0); Q=spec(q,i,j); w=int((2.2/(t1-t0)+5)/(SR/65536))*2+1; g=lambda A,B:10*np.log10(np.maximum(0,A-4*maximum_filter1d(B,w)).sum()/A.sum()+1e-6); o.append((g(Q,S),g(S,Q)))
        d.append(np.median(o,0))
    return k,r,d
def main(flt,exe='./lauf',net=''):
    ks=[k for k in meta if any(f in k for f in flt)]; print(exe,net,' Falsch/Fehlt dB: ohne | mit | perfekte Trennung   ||  verzerrt ebenso')
    with ProcessPoolExecutor(4) as ex:
        for k,r,d in ex.map(go,[(k,exe,net) for k in ks]): print('%-20s'%k,' | '.join('%5.1f %5.1f'%tuple(q) for q in r),' || ',' | '.join('%5.1f %5.1f'%tuple(q) for q in d))
if __name__=='__main__': main(sys.argv[3].split(',') if len(sys.argv)>3 else ['barre','e_power','offen','orgel'],sys.argv[1] if len(sys.argv)>1 else './lauf',sys.argv[2] if len(sys.argv)>2 else '')
