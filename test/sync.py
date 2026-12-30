"""Where do kick, clap, hat, the screen's flash and the tracker's beat fall? arg: sync.exe recording"""
import sys, struct, subprocess, numpy as np
d=open(sys.argv[1],'rb').read(); rn,ne,rat=struct.unpack('<iid',d[:16]); ed=np.frombuffer(d[16:16+8*ne]); x=np.frombuffer(d[16+8*ne:],np.int16).astype(float); fs=48000; x-=x.mean()
X=np.fft.rfft(x); f=np.fft.rfftfreq(len(x),1/fs); B={'sub 40-70':(40,70),'bass 70-110':(70,110),'kick 110-200':(110,200),'click 200-1500':(200,1500),'hats 5k+':(5000,16000)}
E={}
for n,(a,b) in B.items():
    Y=X.copy(); Y[(f<a)|(f>b)]=0; y=np.abs(np.fft.irfft(Y,len(x))); y=y[:len(y)//48*48].reshape(-1,48).mean(1); E[n]=np.convolve(y,np.ones(6 if b>150 else 16)/(6 if b>150 else 16),'same')
t=np.arange(len(E['hats 5k+']))/1000+rat
def con(q): h=np.histogram((t*q/60)%1,40,(0,1),weights=E['hats 5k+'])[0]; g=np.histogram((t*q/60)%1,40,(0,1),weights=E['click 200-1500'])[0]; return h.std()/h.mean()+g.std()/g.mean()
q=max(np.arange(110,140,.02),key=con); print('tempo %.2f, a beat is %.0f ms'%(q,60e3/q))
def circ(a): z=np.exp(2j*np.pi*a).mean(); return (np.angle(z)/2/np.pi)%1,abs(z)
fl,r=circ(ed*q/60); print('flashes %d, regularity %.2f'%(ne,r))
T=np.loadtxt(subprocess.run([sys.argv[2],sys.argv[1]],capture_output=True,text=True).stdout.splitlines()); m=T[:,0]>10; bt,r2=circ(T[m,0]*q/60-T[m,1]); print('tracker rerun here: regularity %.2f, bpm %.2f conf %.2f'%(r2,T[m,2].mean(),T[m,3].mean()))
print('20 steps of one beat, 0 = the flash on the screen; tracker beat (no lead) at step %.1f'%(((bt-fl)%1)*20))
for n,e in E.items():
    h=np.histogram((t*q/60-fl)%1,20,(0,1),weights=e)[0]; h-=h.min(); print('%15s'%n,(h/h.max()*9).round().astype(int))
