import json, struct, io, math, pathlib, random
from PIL import Image, ImageDraw, ImageFont
import numpy as np
ROOT=pathlib.Path(__file__).resolve().parent
ROOT.mkdir(exist_ok=True,parents=True)
# The artwork is generated with geometric motifs and text rendered into original labels.
FONT='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
SMALL='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
def tex(name, title, sub, base, accent, kind):
    im=Image.new('RGB',(1024,512),base); d=ImageDraw.Draw(im)
    random.seed(name)
    for i in range(4500):
        x=random.randrange(1024);y=random.randrange(512);c=tuple(max(0,min(255,v+random.randint(-4,4))) for v in base);d.point((x,y),fill=c)
    d.rectangle((0,0,1024,48),fill=accent);d.rectangle((0,457,1024,512),fill=accent)
    for left in (0,512):
        d.rounded_rectangle((left+22,72,left+490,441),radius=34,fill=(245,241,222),outline=accent,width=6)
        d.text((left+256,108),'M A R C H É  /  0 1',font=ImageFont.truetype(SMALL,22),fill=(43,55,49),anchor='mm')
        d.text((left+256,158),title,font=ImageFont.truetype(FONT,54 if len(title)<8 else 44),fill=accent,anchor='mm')
        if kind=='water':
            for k in range(3):
                d.arc((left+100+k*45,184,left+340+k*20,328),15,160,fill=(75,157,187),width=7)
            d.polygon([(left+224,300),(left+256,210),(left+288,300)],fill=(72,147,178)); d.ellipse((left+224,272,left+288,335),fill=(72,147,178))
        elif kind=='milk':
            d.ellipse((left+170,198,left+342,326),fill=(222,234,216)); d.ellipse((left+215,215,left+297,310),fill=(248,248,241));d.arc((left+194,224,left+319,298),15,160,fill=accent,width=8)
        else:
            for dx,dy in [(0,0),(55,-18),(-55,18)]:
                d.ellipse((left+195+dx,216+dy,left+290+dx,311+dy),fill=(202,75,47),outline=(150,52,36),width=3)
                d.line((left+244+dx,218+dy,left+265+dx,198+dy),fill=(53,99,66),width=8)
        d.text((left+256,365),sub,font=ImageFont.truetype(FONT,23),fill=(43,55,49),anchor='mm')
        d.text((left+256,405),'PRODUIT DU QUOTIDIEN',font=ImageFont.truetype(SMALL,16),fill=(43,55,49),anchor='mm')
    im.save(ROOT/(name+'.png'))
    b=io.BytesIO();im.save(b,format='PNG');return b.getvalue()
class Mesh:
    def __init__(self): self.prims=[]
    def primitive(self, material, vertices, normals, uv, indices):
        self.prims.append((material,np.asarray(vertices,np.float32),np.asarray(normals,np.float32),np.asarray(uv,np.float32),np.asarray(indices,np.uint32)))
    def lathe(self, profile, mat, seg=48, uv=True):
        # Profile in cm, from bottom to top. glTF uses metres and Y up.
        v=[];n=[];t=[];idx=[]
        for j,(r,z) in enumerate(profile):
            a=profile[max(0,j-1)]; b=profile[min(len(profile)-1,j+1)]; dr=b[0]-a[0]; dz=b[1]-a[1]; norm=math.hypot(dr,dz) or 1
            for i in range(seg+1):
                ang=2*math.pi*i/seg; c=math.cos(ang);s=math.sin(ang)
                v.append((r*c/100,z/100,r*s/100));n.append((dz*c/norm,-dr/norm,dz*s/norm));t.append((i/seg,1-j/(len(profile)-1)))
        for j in range(len(profile)-1):
            for i in range(seg):
                a=j*(seg+1)+i;b=a+1;c=a+seg+1;d=c+1;idx.extend([a,c,b,b,c,d])
        self.primitive(mat,v,n,t,idx)
    def face(self,points,mat):
        p=np.array(points,dtype=np.float32); normal=np.cross(p[1]-p[0],p[2]-p[0]);normal/=np.linalg.norm(normal);uv=[(0,1),(1,1),(1,0),(0,0)] if len(p)==4 else [(0,1),(1,1),(.5,0)]
        self.primitive(mat,p/100,np.repeat(normal[None,:],len(p),axis=0),uv,[0,1,2,0,2,3] if len(p)==4 else [0,1,2])
    def box(self,lo,hi,mat):
        x,y,z=lo;X,Y,Z=hi
        for f in [[(x,y,Z),(X,y,Z),(X,Y,Z),(x,Y,Z)],[(X,y,z),(x,y,z),(x,Y,z),(X,Y,z)],[(X,y,Z),(X,y,z),(X,Y,z),(X,Y,Z)],[(x,y,z),(x,y,Z),(x,Y,Z),(x,Y,z)],[(x,Y,Z),(X,Y,Z),(X,Y,z),(x,Y,z)],[(x,y,z),(X,y,z),(X,y,Z),(x,y,Z)]]:self.face(f,mat)
def mat(name,c,rough=.6,metal=0,texture=False):
    p={'baseColorFactor':list(c)+[1],'metallicFactor':metal,'roughnessFactor':rough}
    if texture:p['baseColorTexture']={'index':0}
    return {'name':name,'pbrMetallicRoughness':p}
def glb(name,m,materials,texture=None):
    groups={}
    for mi,v,n,t,ix in m.prims:
        group=groups.setdefault(mi,[]); group.append((v,n,t,ix))
    merged=[]
    for mi,group in sorted(groups.items()):
        vv=[];nn=[];tt=[];ii=[];offset=0
        for v,n,t,ix in group:
            tri=ix.reshape(-1,3)
            keep=np.linalg.norm(np.cross(v[tri[:,1]]-v[tri[:,0]],v[tri[:,2]]-v[tri[:,0]]),axis=1)>1e-12
            vv.append(v);nn.append(n);tt.append(t);ii.append(tri[keep].reshape(-1)+offset);offset+=len(v)
        merged.append((mi,np.concatenate(vv),np.concatenate(nn),np.concatenate(tt),np.concatenate(ii).astype(np.uint32)))
    m.prims=merged
    buf=bytearray();views=[];access=[];prims=[]
    def view(data,target=None):
        while len(buf)%4:buf.append(0)
        o=len(buf);buf.extend(data);d={'buffer':0,'byteOffset':o,'byteLength':len(data)}
        if target:d['target']=target
        views.append(d);return len(views)-1
    def acc(a,typ,component,target):
        d={'bufferView':view(a.tobytes(),target),'componentType':component,'count':len(a),'type':typ}
        if typ=='VEC3' and target==34962:d.update(min=a.min(axis=0).astype(float).tolist(),max=a.max(axis=0).astype(float).tolist())
        access.append(d);return len(access)-1
    for mi,v,n,t,ix in m.prims:
        prims.append({'attributes':{'POSITION':acc(v,'VEC3',5126,34962),'NORMAL':acc(n,'VEC3',5126,34962),'TEXCOORD_0':acc(t,'VEC2',5126,34962)},'indices':acc(ix,'SCALAR',5125,34963),'material':mi,'mode':4})
    d={'asset':{'version':'2.0','generator':'Market Empire procedural art'},'scene':0,'scenes':[{'nodes':[0]}],'nodes':[{'name':name,'mesh':0}],'meshes':[{'name':name,'primitives':prims}],'materials':materials,'bufferViews':views,'accessors':access}
    if texture:
        d['images']=[{'bufferView':view(texture),'mimeType':'image/png'}];d['textures']=[{'source':0,'sampler':0}];d['samplers']=[{'magFilter':9729,'minFilter':9987,'wrapS':10497,'wrapT':10497}]
    while len(buf)%4:buf.append(0)
    d['buffers']=[{'byteLength':len(buf)}];js=json.dumps(d,separators=(',',':')).encode();js+=b' '*((-len(js))%4)
    file=ROOT/(name+'.glb');file.write_bytes(struct.pack('<4sII',b'glTF',2,12+8+len(js)+8+len(buf))+struct.pack('<I4s',len(js),b'JSON')+js+struct.pack('<I4s',len(buf),b'BIN\0')+buf)
    return {'file':file.name,'primitives':len(prims),'triangles':sum(len(i)//3 for _,_,_,_,i in m.prims),'bytes':file.stat().st_size}
results=[]
# Bottle: shaped shoulder, label wrap, screw cap and cap ridges.
m=Mesh(); m.lathe([(0,-12),(3.1,-12),(3.65,-11.6),(3.9,-10.7),(3.9,-7.2),(3.6,-6.8),(3.9,-6.5)],0);m.lathe([(3.92,-6.5),(3.92,5.5)],1);m.lathe([(3.92,5.5),(3.7,6.3),(3.2,7.3),(1.6,9.3),(1.5,10.2)],0);m.lathe([(1.65,10.0),(1.85,10.3),(1.85,12.0),(1.6,12.3),(0,12.3)],2)
for i in range(28):
    a=2*math.pi*i/28;r=1.89;x=r*math.cos(a);z=r*math.sin(a);m.box((x-.10,10.45,z-.10),(x+.10,11.9,z+.10),2)
results.append(glb('SM_Bouteille',m,[mat('ME_PET',(0.50,.72,.83),.2),mat('ME_Etiquette_Eau',(1,1,1),.47,texture=True),mat('ME_Bouchon',(.10,.30,.50),.45)],tex('T_Eau','EAU','SOURCE  •  50 cl',(112,181,203),(30,99,139),'water')))
# Carton with true gable top and narrow sealed ridge.
m=Mesh();m.box((-4,-11,-3.5),(4,7,3.5),0)
m.face([(-4,7,3.5),(4,7,3.5),(4,11,0),(-4,11,0)],1);m.face([(4,7,-3.5),(-4,7,-3.5),(-4,11,0),(4,11,0)],1);m.face([(4,7,3.5),(4,7,-3.5),(4,11,0)],1);m.face([(-4,7,-3.5),(-4,7,3.5),(-4,11,0)],1);m.box((-4,11,-.18),(4,12,.18),1)
results.append(glb('SM_Brique',m,[mat('ME_Etiquette_Lait',(1,1,1),.7,texture=True),mat('ME_Carton',(.87,.90,.83),.66)],tex('T_Lait','LAIT','DEMI-ÉCRÉMÉ  •  1 L',(116,163,113),(38,100,61),'milk')))
# Can: rolled metal edges, recessed lid and pull tab, textured cylindrical wrap.
m=Mesh();m.lathe([(0,-7.0),(4.1,-7),(4.25,-6.8),(4.25,-6.2),(4.0,-6.0)],0);m.lathe([(4,-6.0),(4,6.0)],1);m.lathe([(4,6),(4.25,6.2),(4.25,6.8),(4.1,7),(3.7,7),(3.55,6.7),(0,6.7)],0);m.box((-.4,6.7,-.6),(.4,7.15,.7),0);m.box((-1.4,6.8,-.25),(1.4,7.15,.25),0)
results.append(glb('SM_Conserve',m,[mat('ME_Aluminium',(.65,.68,.70),.26,.9),mat('ME_Etiquette_Tomate',(1,1,1),.62,texture=True)],tex('T_Tomate','TOMATES','CONCASSÉES  •  400 g',(221,137,88),(159,51,36),'tomato')))
# Shopping basket made of actual slats, rims, handles and base.
m=Mesh();m.box((-15,-10,-10),(15,-8.6,10),0)
for x in (-15,13.8):
    for z in range(-9,10,3):m.box((x,-8.6,z),(x+1.2,8,z+1.1),0)
for z in (-10,8.8):
    for x in range(-14,15,3):m.box((x,-8.6,z),(x+1.1,8,z+1.2),0)
for y in (-7.5,-1,5.5):
    for x in (-15,13.8):m.box((x,y,-10),(x+1.2,y+1.1,10),0)
    for z in (-10,8.8):m.box((-15,y,z),(15,y+1.1,z+1.2),0)
for x in (-15,13.8):m.box((x,8,-10),(x+1.2,10,10),0)
for z in (-10,8.8):m.box((-15,8,z),(15,10,z+1.2),0)
for x in (-7,7):
    m.box((x-.6,9,-9),(x+.6,20,-7.8),1);m.box((x-.6,9,7.8),(x+.6,20,9),1);m.box((x-.6,19,-9),(x+.6,20,9),1)
results.append(glb('SM_Panier',m,[mat('ME_Plastique_Vert',(.09,.30,.21),.55),mat('ME_Poignee',(.035,.045,.045),.6)]))
# Cardboard shipping carton with flaps and two strips of packing tape.
m=Mesh();m.box((-20,-13,-15),(20,13,15),0);m.box((-1,13,-15),(1,13.2,15),1);m.box((-20,13,-2),(20,13.2,2),1);m.box((-12,-4,15),(12,4,15.2),2)
results.append(glb('SM_CartonLivraison',m,[mat('ME_Kraft',(.49,.30,.15),.88),mat('ME_Adhesif',(.65,.44,.22),.35),mat('ME_Etiquette_Expedition',(.91,.88,.79),.75)]))
(ROOT/'manifest.json').write_text(json.dumps(results,indent=2),encoding='utf-8')
print(json.dumps(results,indent=2))
