#!/usr/bin/env python3
"""The Plaza song: 32 bars at 112 bpm (68.571 s), a circle, so it loops without a gap.
A short bouncy tune (A), the same with the full band (A2), a singing part (B), a quiet part (C). usage: plaza.py OUTDIR (make.py does it)"""
import sys, os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from instruments import *
def marimba(k,d,v=1):
    f=hz(k); t=T(.9); x=np.sin(2*np.pi*f*t)*np.exp(-t*(4.2+f/420))+.30*v*np.sin(2*np.pi*f*3.93*t)*np.exp(-t*19)+.09*v*np.sin(2*np.pi*f*9.6*t)*np.exp(-t*55)+lp(rng.normal(0,1,len(t)),1600)*np.exp(-t*150)*.22*v; return ends(x,.0015,.1)
def celesta(k,d,v=1):
    f=hz(k); t=T(1.5); x=(np.sin(2*np.pi*f*t)+.34*np.sin(2*np.pi*f*2*t)*np.exp(-t*2)+.12*v*np.sin(2*np.pi*f*5.4*t)*np.exp(-t*18))*np.exp(-t*3.1); return ends(x,.002,.2)
def pluck(k,d,v=1):                                                   # short, soft, round: the bounce
    f=hz(k); t=T(.34); x=sum(np.sin(2*np.pi*f*h*t)/h**1.25*np.exp(-t*(9+h*7)) for h in range(1,8)); return ends(x*.8,.003,.05)
def ocarina(k,d,v=1,frm=None):
    t=T(d+.10); f=hz(k)*np.ones_like(t)
    if frm: f=hz(k+(frm-k)*np.exp(-t*45))
    f=f*(1+.0042*np.sin(2*np.pi*5*t)*np.clip((t-.22)/.3,0,1)); ph=2*np.pi*np.cumsum(f)/SR; x=np.sin(ph)+.20*np.sin(2*ph)+.09*np.sin(3*ph)+.02*np.sin(4*ph); br=sosfilt(butter(2,[hz(k),min(hz(k)*3,14000)],'band',fs=SR,output='sos'),rng.normal(0,1,len(t)))*(.05+.16*np.exp(-t*30))
    return ends((x+br)*np.clip(t/.035,0,1)*np.clip((d+.10-t)/.10,0,1)*(.88+.12*np.clip(t/.3,0,1)))
def snap(): t=T(.12); return ends(sosfilt(butter(2,[1500,4200],'band',fs=SR,output='sos'),rng.normal(0,1,len(t)))*np.exp(-t*52),.001,.02)
def block(f): t=T(.1); return ends(np.sin(2*np.pi*f*t)*np.exp(-t*60)+.3*np.sin(2*np.pi*f*2.7*t)*np.exp(-t*95),.001,.02)
C={'F':((57,60,65),41),'C/E':((55,60,64),40),'Dm':((57,60,65),38),'Bb':((58,62,65),46),'Gm':((58,62,65),43),'Cs':((58,60,65),36),'C7':((58,60,64),36),'C':((55,60,64),36),'Am':((55,60,64),45),'F7':((57,60,63),41),'Bbm':((58,61,67),46)}
PA=['F','C/E','Dm','Bb','F','C/E','Gm','Cs']; H=PA+PA[:7]+['C7']+['Bb','C','Am','Dm','Gm','C7','F','F7']+['Bb','Am','Gm','F','Bb','Bbm','F','Cs']; assert len(H)==BARS
A=["0 C5 1,1 F5 2,3 A5 2,5 G5 3","2 E5 1,3 G5 3","0 D5 1,1 F5 2,3 A5 2,5 F5 3","3 D5 3","0 C5 1,1 F5 2,3 A5 2,5 C6 3","2 G5 1,3 E5 3","0 D5 1,1 G5 2,3 Bb5 2,5 A5 1,6 G5 2","0 F5 2,2 G5 4"]
A2=A[:7]+["0 G5 2,2 E5 2,4 C5 3"]
B=["0 D5 3,3 F5 3,6 Bb5 2","0 G5 5,6 E5 2","0 C5 3,3 E5 3,6 A5 2","0 F5 6","0 Bb4 3,3 D5 3,6 G5 2","0 E5 3,3 F5 1,4 G5 3","0 A5 4,4 G5 1,5 F5 3","2 C5 1,3 D5 1,4 Eb5 3"]
Q=["0 F5 2,4 A5 2","0 E5 2,4 G5 2","0 D5 2,4 F5 2","0 C5 5","0 D5 2,4 F5 2","0 Db5 2,4 G5 2","0 A5 2,4 C6 3","0 G5 2,2 F5 2,4 G5 3"]
par=lambda rows,o:[(b+o,int(x.split()[0]),m(x.split()[1]),int(x.split()[2])) for b,r in enumerate(rows) for x in r.split(',')]
s=E8/SR; NAMES=('marimba','ocarina','celesta','plucks','piano','guitar','bass','drums','strings'); tr={n:Track() for n in NAMES}
for b in range(BARS):
    part=b//8; ks,r=C[H[b]]; calm=part==3; nxt=C[H[(b+1)%BARS]][1]; hi=[k+12 if k<58 else k for k in ks]
    if not calm:                                                       # plucks: the bounce between the beats
        for e in((2,5,6) if b%2==0 else (2,6,7)):
            for k in hi: tr['plucks'].add(pluck(k,.3),at(b,e),.085*(1 if e in(2,6) else .62),-.35)
    f5=r+7 if r<44 else r-5
    if part==0 and b<4: line=((0,r,1.6,.8),)                           # the song starts light and fills up
    elif calm: line=((0,r,5,.8),)
    else: line=((0,r,1.5,1),(3,r,.7,.55),(4,f5,1.5,.85),(7,nxt+(1 if nxt<r else -1),.6,.45))
    for e,k,d,v in line: tr['bass'].add(bass(k,s*d,v),at(b,e),.46*v)
    arp=[ks[0],ks[1],ks[2],ks[1]+12,ks[2],ks[1],ks[0]+12,ks[1]]         # quiet broken chord, all the way through
    for e in range(0,8,1 if calm else 2): tr['guitar'].add(guitar(arp[e],s*2.2,.6,.3),at(b,e),(.13 if calm else .10)*(1 if e%4==0 else .75),.42)
    for e in((0,) if calm or b%2==0 else (0,4)):
        for k in ks: tr['piano'].add(epiano(k,s*(7 if e==0 else 3.4),.45),at(b,e),.06,.2)
    D=tr['drums']
    if part==0 and b>=4 or part in(1,2):
        for e in range(8): D.add(shaker(.05 if e%2==0 else .035),at(b,e),(.075 if e%4==2 else .045)*rng.uniform(.88,1.1),.4)
    if part in(1,2):
        for e,v in((0,.36),(4,.28)): D.add(kick(),at(b,e),v)
        for e in(2,6): D.add(snap(),at(b,e),.10,-.1)
        for e,f in(((3,880),(5,1175)) if b%2 else ((7,880),)): D.add(block(f),at(b,e),.05,-.5)
    if part==0 and b<4 or calm:
        for e in(2,6): D.add(shaker(.045),at(b,e),.035,.4)
    x=pad([k if k>=58 else k+12 for k in ks],s*8); i=(at(b,0)+np.arange(len(x[0])))%L
    for c in(0,1): np.add.at(tr['strings'].b[:,c],i,x[c]*(.10 if part<2 else .17))
mel=par(A,0)+par(A2,8); sing=par(B,16); quiet=par(Q,24); lead=Track()
for b,e,k,d in mel:
    tr['marimba'].add(marimba(k,s*d,1 if e in(0,1,3) else .8),at(b,e),.30,.08)
    if b>=8: tr['celesta'].add(celesta(k+12,s*d,.7),at(b,e),.055,-.3)
prev=None
for b,e,k,d in sing: tr['ocarina'].add(ocarina(k,s*d*.93,1,prev if prev and abs(prev-k)<5 else None),at(b,e),.125,.05); prev=k
for b,e,k,d in quiet: tr['celesta'].add(celesta(k,s*d,1),at(b,e),.17,-.05)
for b,e,k,d in mel+sing+quiet: lead.add(epiano(k,s*d*1.1,.55),at(b,e),.17,.05); lead.add(celesta(k,s*d,.4),at(b,e),.05,-.25)
for b,ns in((1,'G5 C6'),(3,'F5 Bb5 D6'),(5,'G5 C6'),(9,'G5 C6 E6'),(11,'F5 Bb5 D6'),(13,'G5 C6 E6'),(19,'A5 D6'),(27,'A5 C6 F6')):   # small answers in the gaps
    n=ns.split(); [tr['celesta'].add(celesta(m(q),.5,.8),at(b,8-len(n)+i),.062,.45) for i,q in enumerate(n)]
wet=dict(marimba=.20,ocarina=.30,celesta=.34,plucks=.14,piano=.22,guitar=.20,bass=.02,drums=.08,strings=.30); hpf=dict(marimba=200,ocarina=300,celesta=350,plucks=190,piano=170,guitar=150,bass=36,drums=34,strings=240)
def mixed(k,n,i): x=np.stack([wrap(lambda z:hp(z,hpf[n]),k.b[:,c]) for c in(0,1)],1); return x+room(x,1.4,i+3)*wet[n]
st={n:mixed(tr[n],n,i) for i,n in enumerate(NAMES)}; soft=mixed(lead,'piano',11)
DAY=dict(marimba=.9,ocarina=.9,celesta=1.05,plucks=2.3,piano=.9,guitar=1.6,bass=.72,drums=1.4,strings=1.15)
EVE=dict(marimba=0,ocarina=.45,celesta=.45,plucks=0,piano=1.2,guitar=1.9,bass=.4,drums=0,strings=1.4)
night=np.zeros((L,2)); chirp=np.concatenate([np.r_[np.hanning(int(.028*SR)),np.zeros(int(.022*SR))] for _ in range(3)])
for q in range(16): c=chirp*np.sin(2*np.pi*(4150+90*(q%3))*np.arange(len(chirp))/SR); i=(int((q*4.28+.7*(q%4))*SR)+np.arange(len(c)))%L; night[i,q%2]+=c*.007; night[i,1-q%2]+=c*.003
day=sum(st[n]*DAY[n] for n in st); eve=sum(st[n]*EVE[n] for n in st)+soft*1.15+night
if __name__=='__main__':
    finish(day,'Aurora menu',-18.5)
    os.remove(f'{OUT}/tmp.wav')
