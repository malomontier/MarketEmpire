from pathlib import Path
import wave
import numpy as np
ROOT=Path(__file__).resolve().parent
RATE=44100
rng=np.random.default_rng(20261130)

def save(name, y):
    y=np.asarray(y,dtype=float); y=np.clip(y,-.96,.96)
    with wave.open(str(ROOT/(name+'.wav')),'wb') as f:
        f.setnchannels(1); f.setsampwidth(2); f.setframerate(RATE); f.writeframes((y*32767).astype('<i2').tobytes())

def tone(freq,duration,amp=.45,decay=18):
    t=np.arange(int(RATE*duration))/RATE
    env=np.minimum(1,t/.008)*np.exp(-decay*t)*np.minimum(1,(duration-t)/.012)
    return amp*(np.sin(2*np.pi*freq*t)+.18*np.sin(4*np.pi*freq*t))*env

for i,f in enumerate((1280,1330,1240),1):save(f'S_Caisse{i:02}',tone(f,.18,.58,11))
save('S_Validation',np.concatenate((tone(587,.12,.35,12),tone(880,.23,.38,10))))
save('S_Porte',np.concatenate((tone(740,.19,.28,10),tone(980,.25,.24,10))))
t=np.arange(int(RATE*.35))/RATE
n=rng.normal(0,1,len(t)); smooth=np.convolve(n,np.ones(10)/10,mode='same')
env=np.minimum(1,t/.02)*np.minimum(1,(.35-t)/.06)*np.exp(-6*t)
save('S_Carton',.6*smooth*env+.09*np.sin(2*np.pi*95*t)*np.exp(-22*t)*env)
# Seamless low-level ventilation: integer cycle frequencies in a 12 s loop.
t=np.arange(RATE*12)/RATE
base=.06*np.sin(2*np.pi*50*t)+.025*np.sin(2*np.pi*100*t)+.018*np.sin(2*np.pi*125*t)
for k in range(75):
    f=rng.integers(300,3600)/12; phase=rng.uniform(0,2*np.pi)
    base+=.0026*np.sin(2*np.pi*f*t+phase)
save('S_Ambiance',base)
print('7 WAV sounds generated')
