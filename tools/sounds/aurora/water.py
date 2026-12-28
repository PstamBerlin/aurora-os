#!/usr/bin/env python3
"""Starlight home music, calm: 20 bars at 75 bpm = exactly 64 s, a circle, so it loops without a gap.
Water drops tuned to the chords, slow pads, a few bells that hum the start of the bouncy song. usage: water.py OUTDIR (make.py does it)"""
import os,sys; os.environ['SONG_BPM']='75'; os.environ['SONG_BARS']='20'; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from instruments import *
s=E8/SR
def drop(k,v=1):                                                       # a drop rises quickly to its note, like real ones
    f0=hz(k); t=T(.55); f=f0*(1-.38*np.exp(-t*85)); ph=2*np.pi*np.cumsum(f)/SR; return ends((np.sin(ph)+.10*np.sin(2*ph))*np.exp(-t*(7.5+f0/500))*np.clip(t/.004,0,1),.003,.1)
def plop(k): f0=hz(k); t=T(.22); f=f0*(1+1.5*np.clip(t/.09,0,1)**2); return ends(np.sin(2*np.pi*np.cumsum(f)/SR)*np.exp(-t*26),.004,.05)
def bell(k,d=1): f=hz(k); t=T(2.6); return ends((np.sin(2*np.pi*f*t)+.25*np.sin(2*np.pi*f*2.003*t)*np.exp(-t*2)+.07*np.sin(2*np.pi*f*5.4*t)*np.exp(-t*14))*np.exp(-t*1.75)*np.clip(t/.008,0,1),.003,.4)
def kalimba(k): f=hz(k); t=T(1.1); return ends((np.sin(2*np.pi*f*t)+.2*np.sin(2*np.pi*f*2.9*t)*np.exp(-t*20))*np.exp(-t*4.6),.002,.2)
def sub(k,d): f=hz(k); t=T(d+.8); return ends((np.sin(2*np.pi*f*t)+.28*np.sin(4*np.pi*f*t)+.08*np.sin(6*np.pi*f*t))*np.clip(t/.5,0,1)*np.clip((d+.8-t)/1.1,0,1))
# every chord lasts two bars: bass, pad notes, notes the drops may use
CH=[(41,'F3 C4 G4 A4','F5 A5 C6 G5'),(38,'F3 C4 E4 A4','D5 F5 A5 C6'),(46,'F3 C4 D4 A4','D5 F5 A5 C6'),(36,'G3 D4 E4 A4','E5 G5 A5 D6'),(41,'A3 C4 G4','F5 G5 A5 C6'),
    (45,'G3 C4 E4 G4','E5 G5 A5 C6'),(46,'F3 D4 A4 C5','D5 F5 A5 C6'),(43,'F3 Bb3 D4 A4','D5 F5 G5 Bb5'),(46,'F3 Bb3 D4 G4','D5 F5 G5 C6'),(36,'F3 C4 D4 G4','D5 G5 A5 C6')]
CH=[(r,[m(x) for x in p.split()],[m(x) for x in d.split()]) for r,p,d in CH]
N=('pads','drops','low drops','bells','kalimba','bass','water','keys'); tr={n:Track() for n in N}
def echo(n,x,p,v,pan,times=4,gap=3,keep=.46):                          # each drop answers itself from the other side
    for i in range(times): tr[n].add(x,p+int(i*gap*E8),v*keep**i,pan*(-1)**i*(1 if i else .6))
for c,(r,p,dn) in enumerate(CH):
    b=c*2; x=pad([k+(12 if k<55 else 0) for k in p],s*16); i=(at(b,0)-int(.5*SR)+np.arange(len(x[0])))%L
    for q in(0,1): np.add.at(tr['pads'].b[:,q],i,x[q]*.30)
    tr['bass'].add(sub(r,s*13),at(b,0),.20); tr['bass'].add(sub(r+7 if r<43 else r-5,s*3),at(b+1,5),.09)
    for j,(e,z) in enumerate(((0,0),(3,2),(5,1),(10,3),(13,1)) if c%2==0 else ((2,1),(4,3),(9,0),(11,2),(14,3))):   # drops: five in two bars, never crowded
        echo('drops',drop(dn[z]+(12 if j==3 else 0)),at(b+e//8,e%8),.105*rng.uniform(.75,1.1),(-1)**(j+c)*.7)
    if c%2: echo('low drops',drop(dn[0]-12),at(b+1,1),.10,.3,3,4)
    echo('low drops',plop(m('A4') if c%3 else m('C5')),at(b,7),.035,(-1)**c*.8,3,2,.5)
    for e in(1,6,9,12): k=p[(e+c)%len(p)]+12; tr['kalimba'].add(kalimba(k),at(b+e//8,e%8),.05*rng.uniform(.8,1.1),.3*(-1)**e)
    for k in p: tr['keys'].add(epiano(k,s*13,.3),at(b,0)+int(rng.uniform(0,.05)*SR),.07,.15)
HUM=[(0,2,'C5 F5 A5 G5',(0,2,5,9)),(4,2,'D5 F5 A5',(0,2,5)),(8,2,'C5 F5 A5 C6',(0,2,5,9)),(12,2,'A5 G5 F5',(0,3,6)),(16,2,'D5 F5 G5',(0,2,5))]   # C F A G: the start of the bouncy song, very slow
for b,_,ns,es in HUM:
    for n,e in zip(ns.split(),es): e+=2; echo('bells',bell(m(n)),at(b+e//8,e%8),.075,.25,2,4,.35)
w=np.stack([sosfilt(butter(2,[350,1500],'band',fs=SR,output='sos'),np.r_[z[-SR:],z])[SR:] for z in rng.normal(0,1,(2,L))],1); tt=np.arange(L)/L
tr['water'].b+=w*(.55+.3*np.sin(2*np.pi*5*tt)+.15*np.sin(2*np.pi*13*tt+1))[:,None]*.010
hpf=dict(zip(N,(190,300,180,350,220,34,250,170))); wet=dict(zip(N,(.35,.62,.55,.60,.42,.02,.1,.4)))
st={}
for i,n in enumerate(N): x=np.stack([wrap(lambda z:hp(z,hpf[n]),tr[n].b[:,c]) for c in(0,1)],1); st[n]=x+room(x,2.6,i+5)*wet[n]
DAY=dict(zip(N,(.50,2.5,2.2,1.9,2.6,.32,2.6,.8))); EVE=dict(zip(N,(.80,.95,1.7,1.5,0,.30,2,1.7)))
finish(sum(st[n]*DAY[n] for n in N),'Aurora home',-21.5); finish(sum(st[n]*EVE[n] for n in N),'Aurora home evening',-22.5)
os.remove(f'{OUT}/tmp.wav')
