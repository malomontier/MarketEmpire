import json, math, struct, wave
from pathlib import Path
from PIL import Image
import numpy as np
import trimesh
ROOT=Path(__file__).resolve().parents[1]
layout=json.loads((ROOT/'Scripts/Data/StoreLayout.json').read_text(encoding='utf-8'))
assert layout['version']==2
assert sorted(station['kind'] for station in layout['stations']) == [0, 1, 2, 3]
assert len(layout['lights'])==6
assert layout['door']==[-718,0,0]
assert len(layout['blocks']) == 220
assert all(b['material'] in layout['materials'] and all(s>0 for s in b['size']) for b in layout['blocks'])
# Sample all fixed customer routes against static geometry and conservative fixture envelopes.
obstacles=[]
for b in layout['blocks']:
    x,y,z=b['at'];sx,sy,sz=b['size']
    if b['collision'] and z+sz/2>5 and z-sz/2<180:
        obstacles.append((b['name'],x-sx/2,x+sx/2,y-sy/2,y+sy/2))
for s in layout['stations']:
    x,y,_=s['at'];ex,ey=[(44,75),(68,70),(41,121),(52,97),(44,75)][s['kind']]
    obstacles.append((s['name'],x-ex,x+ex,y-ey,y+ey))
paths=[ [(-1010,-65),(-550,-65),(-200,-65),(115,-65)],[(115,-65),(145,65),(145,300),(-230,300)],[(115,-65),(80,65),(-550,65),(-1010,65)] ]
for x in [-230,-105,20]:paths.append([(x,300),(x,150),(-490,150),(-550,65),(-1010,65)])
checks=0
for path in paths:
    for a,b in zip(path,path[1:]):
        n=max(1,math.ceil(math.dist(a,b)/5))
        for i in range(n+1):
            x=a[0]+(b[0]-a[0])*i/n;y=a[1]+(b[1]-a[1])*i/n
            for name,l,r,t,d in obstacles:
                distance=math.hypot(max(l-x,0,x-r),max(t-y,0,y-d))
                assert distance>=30-1e-8,(name,(x,y),distance)
                checks+=1
models=list((ROOT/'ArtDirection/source3d').glob('*.glb')); triangles=0
for p in models:
    raw=p.read_bytes(); magic,version,length=struct.unpack_from('<4sII',raw)
    assert magic==b'glTF' and version==2 and length==len(raw)
    jlen,jtype=struct.unpack_from('<I4s',raw,12);assert jtype==b'JSON'
    data=json.loads(raw[20:20+jlen]);blen,btype=struct.unpack_from('<I4s',raw,20+jlen);assert btype==b'BIN\0'
    binary=raw[28+jlen:28+jlen+blen]
    assert len(binary)==blen==data['buffers'][0]['byteLength']
    assert len(data['meshes'])==1 and len(data['meshes'][0]['primitives'])<=3
    for view in data['bufferViews']:assert view['byteOffset']%4==0 and view['byteOffset']+view['byteLength']<=blen
    def read(idx):
        a=data['accessors'][idx];v=data['bufferViews'][a['bufferView']];n={'SCALAR':1,'VEC2':2,'VEC3':3}[a['type']]
        dtype={5125:'<u4',5126:'<f4'}[a['componentType']]
        return np.frombuffer(binary,dtype=dtype,count=a['count']*n,offset=v['byteOffset']).reshape(-1,n)
    for prim in data['meshes'][0]['primitives']:
        pos=read(prim['attributes']['POSITION']);normal=read(prim['attributes']['NORMAL']);uv=read(prim['attributes']['TEXCOORD_0']);idx=read(prim['indices']).reshape(-1,3)
        assert len(pos)==len(normal)==len(uv) and idx.max()<len(pos) and np.isfinite(pos).all() and np.isfinite(normal).all()
        assert np.allclose(np.linalg.norm(normal,axis=1),1,atol=1e-4)
        assert (np.linalg.norm(np.cross(pos[idx[:,1]]-pos[idx[:,0]],pos[idx[:,2]]-pos[idx[:,0]]),axis=1)>1e-12).all()
        triangles+=len(idx)
    scene=trimesh.load(p,force='scene',process=False)
    assert len(scene.geometry)>0 and np.isfinite(scene.bounds).all()
    h=scene.extents[1];assert .12<=h<=.34,(p,h)
    print(p.name,tuple(round(float(v)*100,1) for v in scene.extents),'cm glTF XYZ')
assert len(models)==5 and triangles==3426
textures=list((ROOT/'ArtDirection/source3d').glob('*.png'))
assert len(textures)==8
for p in textures:
    with Image.open(p) as im:im.verify()
sample_rates = {
    'S_Ambiance': 44100, 'S_Caisse01': 44100, 'S_Caisse02': 44100, 'S_Caisse03': 44100,
    'S_Carton': 44100, 'S_Porte': 44100, 'S_Validation': 44100,
    'S_Billet': 48000, 'S_Piece': 48000, 'S_Refus': 48000,
    'S_TiroirFermeture': 48000, 'S_TiroirOuverture': 48000,
}
sounds = list((ROOT / 'ArtDirection/sourceaudio').glob('*.wav'))
names = {path.stem for path in sounds}
assert names == sample_rates.keys(), (sample_rates.keys() - names, names - sample_rates.keys())
for path in sounds:
    with wave.open(str(path)) as track:
        assert track.getnchannels() == 1 and track.getsampwidth() == 2, path
        assert track.getframerate() == sample_rates[path.stem] and track.getnframes() > 0, path
print(f'Layout: {checks} distance checks, {len(models)} GLB ({triangles} triangles), {len(textures)} PNG, {len(sounds)} WAV validated.')
