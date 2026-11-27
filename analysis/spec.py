import sys, numpy as np, scipy.io.wavfile as w, matplotlib
matplotlib.use('Agg'); import matplotlib.pyplot as plt
from scipy.signal import spectrogram
for f in sys.argv[1:]:
    sr,x=w.read(f); x=x.astype(np.float64)/2147483648.0; m=x.mean(1)
    fr,t,S=spectrogram(m,sr,nperseg=4096,noverlap=3072)
    plt.figure(figsize=(16,6)); plt.pcolormesh(t,fr,10*np.log10(S+1e-14),vmin=-130,vmax=-40,shading='auto',cmap='magma')
    plt.yscale('symlog',linthresh=500); plt.ylim(50,20000); plt.title(f); plt.colorbar()
    plt.savefig(f.replace('.wav','.png'),dpi=70,bbox_inches='tight'); plt.close()
    # rms par seconde
    hop=sr//2; r=[20*np.log10(np.sqrt(np.mean(m[i:i+hop]**2))+1e-9) for i in range(0,len(m)-hop,hop)]
    print(f, ' '.join(f'{v:.0f}' for v in r))
