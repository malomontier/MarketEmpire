from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter
ROOT=Path(__file__).resolve().parent
rng=np.random.default_rng(20261130)
size=512

def noise(scale):
    a=(rng.random((scale,scale))*255).astype('uint8')
    return np.asarray(Image.fromarray(a).resize((size,size),Image.Resampling.BICUBIC),dtype=float)/255-.5

def make(name,base,field):
    a=np.clip(np.asarray(base)[None,None,:]+field[:,:,None],0,255).astype('uint8')
    Image.fromarray(a,'RGB').save(ROOT/f'T_{name}.png')

fine=rng.normal(0,1.1,(size,size))
make('Carrelage',(194,189,176),noise(8)*8+noise(38)*3+fine)
make('Beton',(146,143,134),noise(12)*18+noise(60)*9+rng.normal(0,2,(size,size)))
make('Asphalte',(65,67,65),noise(20)*12+noise(120)*26+rng.normal(0,6,(size,size)))
y,x=np.mgrid[0:size,0:size]
wood=4*np.sin(y*.31+noise(10)*2)+2*np.sin(y*1.1+noise(16)*2)+noise(5)*17+rng.normal(0,1,(size,size))
make('Bois',(168,132,90),wood)
make('Kraft',(158,117,75),noise(8)*9+noise(80)*6+rng.normal(0,2.4,(size,size)))
