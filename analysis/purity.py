import numpy as np, scipy.io.wavfile as w, sys
sr,x=w.read(sys.argv[1]); m=x.astype(np.float64).mean(1)/2**31
a,b=float(sys.argv[2]),float(sys.argv[3]); seg=m[int(a*sr):int(b*sr)]
seg=seg*np.hanning(len(seg)); S=np.abs(np.fft.rfft(seg)); f=np.fft.rfftfreq(len(seg),1/sr)
S=20*np.log10(S/S.max()+1e-12)
pk=np.argmax(S); print('f0≈',f[pk])
for lo,hi in [(20,f[pk]*0.8),(f[pk]*1.2,f[pk]*1.8),(f[pk]*2.2,20000)]:
    sel=(f>lo)&(f<hi); i=np.argmax(S[sel]); print(f'max {lo:.0f}-{hi:.0f}Hz : {S[sel][i]:.1f} dB à {f[sel][i]:.0f} Hz')
