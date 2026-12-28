#!/usr/bin/env python3
"""Instruments and room for the Starlight music. Everything is synthesised; no samples."""
import numpy as np, sys, os, subprocess, json, re
from scipy.signal import lfilter, butter, sosfilt, fftconvolve
from scipy.io import wavfile
SR=48000; BPM=int(os.environ.get('SONG_BPM',112)); BARS=int(os.environ.get('SONG_BARS',32)); E8=SR*60/BPM/2; L=int(round(BARS*8*SR*60/BPM/2)); rng=np.random.default_rng(7); OUT=sys.argv[1]; os.makedirs(OUT,exist_ok=True)
NOTE={n:i for i,n in enumerate(['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'])}
def m(n): n=n.replace('Bb','A#').replace('Db','C#').replace('Ab','G#').replace('Eb','D#'); return 12*(int(n[-1])+1)+NOTE[n[:-1]]
hz=lambda k:440*2**((k-69)/12)
at=lambda bar,e:int((bar*8+e+(0.07 if e%2==1 else 0))*E8)            # a little swing
class Track:
    def __init__(s): s.b=np.zeros((L,2))
    def add(s,x,p,vol=1,pan=0):
        p=int(p+rng.normal(0,90)); i=(p+np.arange(len(x)))%L; a=(pan+1)*np.pi/4
        np.add.at(s.b[:,0],i,x*vol*np.cos(a)*1.2); np.add.at(s.b[:,1],i,x*vol*np.sin(a)*1.2)
T=lambda d:np.arange(int(d*SR))/SR
def ends(x,a=.004,r=.03): n=int(a*SR); q=int(r*SR); x[:n]*=np.linspace(0,1,n); x[-q:]*=np.linspace(1,0,q); return x
def lp(x,f,o=2): return sosfilt(butter(o,f,'low',fs=SR,output='sos'),x)
def hp(x,f,o=2): return sosfilt(butter(o,f,'high',fs=SR,output='sos'),x)
def epiano(k,d,v=1):
    f=hz(k); t=T(d+.35); e=np.exp(-t*(1.1+f/900)); mod=np.sin(2*np.pi*f*t)*(1.15*v)*np.exp(-t*3.2); tine=np.sin(2*np.pi*f*14*t)*.10*v*np.exp(-t*16)
    x=(np.sin(2*np.pi*f*t+mod+tine)+.22*np.sin(2*np.pi*f*1.003*t))*e; g=np.ones_like(t); q=int(.35*SR); g[-q:]=np.linspace(1,0,q)**2; return ends(x*g)
def guitar(k,d,v=1,bright=.5):
    f=hz(k); P=SR/f-.5; N=int(P); fr=P-N; n=int((d+.25)*SR); ex=np.zeros(n); b=rng.uniform(-1,1,N); b=lp(b,1500+3200*bright*v,1); b-=b.mean(); ex[:N]=b
    ex=ex-.55*np.r_[np.zeros(max(1,N//6)),ex[:-max(1,N//6)]]                      # where the string is plucked
    g=.9965 if k<60 else .9945; a=np.zeros(N+3); a[0]=1; a[N]-=g*.5*(1-fr); a[N+1]-=g*.5; a[N+2]-=g*.5*fr; x=lfilter([1],a,ex); t=np.arange(n)/SR
    body=sosfilt(butter(2,[85,260],'band',fs=SR,output='sos'),x)*.8; x=x+body; q=int(.12*SR); x[-q:]*=np.linspace(1,0,q)**2; return ends(x/(np.abs(x).max()+1e-9),.001,.02)
def bass(k,d,v=1):
    f=hz(k); t=T(d+.1); x=sum(a*np.sin(2*np.pi*f*h*t+.3*h)*np.exp(-t*(1.3+h*1.1)) for h,a in((1,1),(2,.45),(3,.2),(4,.08))); th=lp(rng.normal(0,1,len(t)),900)*np.exp(-t*70)*.5; return ends(np.tanh((x+th)*1.1)*.8,.006,.07)
def vibes(k,d,v=1):
    f=hz(k); t=T(d+1.3); x=(np.sin(2*np.pi*f*t)+.20*v*np.sin(2*np.pi*f*3.98*t)*np.exp(-t*7)+.06*np.sin(2*np.pi*f*9.9*t)*np.exp(-t*22))*np.exp(-t*2.0)*(1+.16*np.sin(2*np.pi*5.1*t)); return ends(x,.002,.25)
def whistle(k,d,v=1,frm=None):
    t=T(d+.12); f=hz(k)*np.ones_like(t)
    if frm: f=hz(k+(frm-k)*np.exp(-t*32))
    f=f*(1+.0058*np.sin(2*np.pi*5.2*t)*np.clip((t-.18)/.35,0,1)); ph=2*np.pi*np.cumsum(f)/SR; x=np.sin(ph)+.13*np.sin(2*ph)+.05*np.sin(3*ph); br=sosfilt(butter(2,[hz(k)*.9,min(hz(k)*2.4,15000)],'band',fs=SR,output='sos'),rng.normal(0,1,len(t)))*.10
    e=np.clip(t/.055,0,1)*np.clip((d+.12-t)/.12,0,1); return ends((x+br)*e*(.9+.1*np.clip(t/.4,0,1)))
def pad(ks,d):
    t=T(d+1.2); L2=[]
    for side in(-1,1):
        x=np.zeros_like(t)
        for k in ks:
            for dt in(-.05,.0,.06):
                f=hz(k+dt*(1+.3*side)); p=rng.uniform(0,6.28); x+=sum(np.sin(2*np.pi*f*h*t+p*h)/h**1.7 for h in range(1,7))
        L2.append(x)
    e=np.clip(t/.9,0,1)**1.3*np.clip((d+1.2-t)/1.2,0,1); return [lp(x*e,1500)/len(ks)/3 for x in L2]
def kick(): t=T(.28); return ends(np.sin(2*np.pi*(48*t+9*(1-np.exp(-t*34))))*np.exp(-t*13))
def rim(): t=T(.09); return ends((np.sin(2*np.pi*1720*t)+.6*np.sin(2*np.pi*820*t))*np.exp(-t*85)+hp(rng.normal(0,1,len(t)),2500)*np.exp(-t*260)*.4,.0005,.01)
def shaker(l=.07): t=T(l+.03); return ends(sosfilt(butter(2,[5200,11500],'band',fs=SR,output='sos'),rng.normal(0,1,len(t)))*np.clip(t/.018,0,1)*np.exp(-t/l*2.6),.002,.01)
def brush(): t=T(.24); return ends(sosfilt(butter(2,[1300,7500],'band',fs=SR,output='sos'),rng.normal(0,1,len(t)))*np.exp(-t*20),.006,.03)
# room: a small warm hall, wrapped round the loop
def room(x,sec=1.7,seed=3):
    r=np.random.default_rng(seed); n=int(sec*SR); t=np.arange(n)/SR; o=np.zeros_like(x)
    for c in(0,1):
        ir=lp(hp(r.normal(0,1,n),220),4600)*np.exp(-t*3.9); ir[:int(.018*SR)]=0; ir/=np.sqrt((ir**2).sum()); y=fftconvolve(x[:,c],ir); w=y[:L].copy(); w[:len(y)-L]+=y[L:]; o[:,c]=w
    return o
def wrap(f,x): y=f(np.r_[x[-SR:],x]); return y[SR:]
def finish(x,name,target):
    x=np.stack([wrap(lambda z:lp(z+.45*hp(z,2200,1),15500),x[:,c]) for c in(0,1)],1)
    env=np.sqrt(wrap(lambda z:lp(z,6,1),(x**2).mean(1)).clip(1e-9)); th=np.percentile(env,70); x=x*(np.minimum(1,(th/env))**.45)[:,None]   # gentle compressor
    tmp=f'{OUT}/tmp{os.getpid()}.wav'
    def lufs(y): wavfile.write(tmp,SR,(np.clip(y,-1,1)*32767).astype(np.int16)); e=subprocess.run(['ffmpeg','-nostats','-i',tmp,'-af','ebur128','-f','null','-'],capture_output=True,text=True).stderr; return float(re.findall(r'I:\s+(-?[\d.]+) LUFS',e)[-1])
    x=x/np.abs(x).max()*.5; x*=10**((target-lufs(x))/20); pk=np.abs(x).max(); 
    if pk>.89: x=np.tanh(x/.89*1.0)*.89
    wavfile.write(f'{OUT}/{name}.wav',SR,(x*32767).astype(np.int16)); f=np.abs(np.fft.rfft(x.mean(1)))**2; fr=np.fft.rfftfreq(L,1/SR); B=lambda a,b:round(10*np.log10(f[(fr>=a)&(fr<b)].sum()/f.sum()),1)
    j=np.abs(np.diff(np.r_[x[-3:,0],x[:3,0]])).max(); print(name,'LUFS',lufs(x),'peak',round(np.abs(x).max(),2),'dB low/lowmid/mid/high/air',B(20,120),B(120,500),B(500,2000),B(2000,6000),B(6000,16000),'loop step',round(j,4)); os.remove(tmp); return x
