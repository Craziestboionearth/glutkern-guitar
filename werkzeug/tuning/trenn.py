# Trennfehler im Zeitbereich, unabhaengig von der Aufloesung eines Spektrums: Energie von (herausgeloest - wahre tiefe Saite) gegen die der wahren tiefen Saite.
# 0 dB = so weit vom Richtigen weg wie gar nicht verschieben, darunter besser, darueber schlechter. Je Zeitabschnitt nach dem Anschlag.
import numpy as np, json, subprocess, os, sys
from concurrent.futures import ThreadPoolExecutor
SR=44100; meta=json.load(open('sig/meta.json')); W=[(0,15),(15,30),(30,60),(60,140),(140,500)]
def go(k,exe='./lauf'):
    o=f'tmp/{k}.{os.getpid()}.t'; subprocess.run([exe,f'sig/{k}.in',o,'-2','0','4'],check=True,stderr=subprocess.PIPE,env=dict(os.environ,TEIL='1')); p=np.fromfile(o,np.float32).astype(float); os.remove(o); t=np.fromfile(f'sig/{k}.tief',np.float32); r=[]
    for a,b in W:
        v=[]
        for e in meta[k]['ev']:
            if e[1]: continue
            i=int((e[0]+a/1000)*SR); j=int((e[0]+min(b/1000,e[3]-.008))*SR)
            if j-i>200: v.append(10*np.log10(((p-t)[i:j]**2).sum()/(t[i:j]**2).sum()+1e-6))
        r.append((np.median(v),np.mean(np.array(v)>0)*100) if v else (np.nan,0))
    return k,r
if __name__=='__main__':
    flt=sys.argv[2].split(',') if len(sys.argv)>2 else ['']; exe=sys.argv[1] if len(sys.argv)>1 else './lauf'; print('Trennfehler dB (%% der Toene schlechter als ohne) je Abschnitt ms',W)
    ks=[k for k in meta if any(f in k for f in flt) and '5bis12' not in k and any(e[1]==0 for e in meta[k]['ev'])]
    with ThreadPoolExecutor(4) as ex:
        for k,r in ex.map(lambda k:go(k,exe),ks): print('%-20s'%k,' '.join('%6.1f (%3.0f)'%q for q in r))
