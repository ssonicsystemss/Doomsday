# Mix a kick render and a melody render (both from RenderTest --midi) into one demo with a light sidechain.
# usage: python3 midi_demo.py kicks.wav melody.wav out.mp3 [melody dB vs kick, RMS, default -1]   (owner's test MIDI, 2026-11-16: bass line = 4GE kicks, melody = Fortune of Seekers)
import sys,subprocess,numpy as np
from scipy.io import wavfile
def ld(f):
    sr,x=wavfile.read(f); x=x.astype(float)
    if x.ndim==1: x=np.stack([x,x],1)
    return sr,x/max(1e-9,np.abs(x).max())
sr,k=ld(sys.argv[1]); msr,m=ld(sys.argv[2])
if msr!=sr:   # 4GE renders at 44.1 kHz, 4TUNE at 48 kHz: without this the melody plays slower and drifts off the kicks (2026-11-17)
    from scipy.signal import resample_poly
    from math import gcd
    g=gcd(int(sr),int(msr)); m=resample_poly(m,int(sr)//g,int(msr)//g,axis=0)
n=max(len(k),len(m))
K=np.zeros((n,2)); M=np.zeros((n,2)); K[:len(k)]=k[:,:2]; M[:len(m)]=m[:,:2]
env=np.abs(K.mean(1)); a=np.exp(-1/(sr*0.06)); e=np.zeros(n); v=0.0
for i in range(n): v=max(env[i],v*a); e[i]=v
rms=lambda z: np.sqrt((z**2).mean())+1e-12
off=float(sys.argv[4]) if len(sys.argv)>4 else -1.0                 # melody RMS vs kick RMS in dB (hardstyle: the lead about as loud as the kick)
M*=rms(K)/rms(M)*10**(off/20)
y=K+M*(1-0.35*np.clip(e,0,1))[:,None]; y*=10**(-1/20)/max(1e-9,np.abs(y).max())   # clean: the sum scaled to -1 dBFS peak, no saturation (owner 2026-12-04: the tanh made it distort, 'uszy mnie bola')
tmp=sys.argv[3].rsplit('.',1)[0]+'.wav'; wavfile.write(tmp,sr,(y*32767).astype(np.int16))
subprocess.run(['ffmpeg','-y','-loglevel','error','-i',tmp,'-b:a','192k',sys.argv[3]])
