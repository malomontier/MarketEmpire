from pathlib import Path
import math, struct, random, zlib, sys

OUT = Path(sys.argv[1])
OUT.mkdir(parents=True, exist_ok=True)
X = [-1900,-1730,-1530,-1280,-1170,-1164,-1157,-1149,-1080,-930,-780,-700]
Z = [1.2,2.4,2.8,1.3,0.2,0.5,10.5,11,7,2,2,0]
Y = [-700,-550,-405,-260,-175,-110,-65,0,65,110,175,260,405,550,700]
def height(j,y):
    # Lower the curb only at the pedestrian crossing, with flared ends.
    return Z[j] - ([0,0,0,0,0,0,8,8,3,0,0,0][j] * max(0,min(1,(175-abs(y))/65)))
def mesh(name, vs, uv, faces):
    lines=['o '+name]
    lines += ['v %.5f %.5f %.5f'%v for v in vs]
    lines += ['vt %.6f %.6f'%v for v in uv]
    lines += ['f '+' '.join(str(i)+'/'+str(i) for i in f) for f in faces]
    (OUT/(name+'.obj')).write_text('\n'.join(lines)+'\n',encoding='ascii')
verts=[(x+1300,y,height(j,y)) for y in Y for j,x in enumerate(X)]
uv=[((x+600)/1200,(y+700)/1400) for x,y,z in verts]
n=len(X)
faces=[(i,i+1,i+1+n,i+n) for row in range(len(Y)-1) for j in range(n-1) for i in [1+row*n+j]]
mesh('SM_ME_ApresPluie_Sol',verts,uv,faces)
r=random.Random(49)
for name, moving in [('SM_ME_ApresPluie_Feuille',True),('SM_ME_ApresPluie_FeuilleSol',False)]:
    vv=[(0,-4,0),(2,-2,.25),(2.3,.8,.42),(.3,4,0),(-2.2,1.4,.15),(-2,-1,.1),(0,0,1.05)]
    mesh(name,vv,[(.5+x/5,.5+y/8) for x,y,z in vv],[(1+i,1+(i+1)%6,7) for i in range(6)])
def png(name,w,h,raw):
    def chunk(t,d):
        return struct.pack('!I',len(d))+t+d+struct.pack('!I',zlib.crc32(t+d)&0xffffffff)
    (OUT/(name+'.png')).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('!2I5B',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw,7))+chunk(b'IEND',b''))
def clamp(x):
    return int(max(0,min(255,x)))
size=2048
base=bytearray(); rough=bytearray(); norm=bytearray()
patches=[(-1250,-350,70,100),(-1230,325,57,125),(-1640,-278,155,100),(-1370,178,83,60),(-1030,-290,85,47),(-1000,460,55,33)]
for row in range(size):
    y=-700+1400*(row+.5)/size
    base.append(0);rough.append(0);norm.append(0)
    for col in range(size):
        x=-1900+1200*(col+.5)/size
        wave=math.sin(.051*x+.074*y)+.45*math.sin(.103*x-.081*y)
        micro=(r.random()-.5)
        water=0.
        for cx,cy,sx,sy in patches:
            if abs(x-cx)>1.4*sx or abs(y-cy)>1.4*sy: continue
            d=((x-cx)/sx)**2+((y-cy)/sy)**2
            water=max(water,max(0.,min(1.,(1.05-d+.14*wave)*5)))
        drain = -1197<x<-1171 and min(abs(y-v) for v in [-355,355])<21
        if x<-1164:
            g=60+4*wave+21*micro+2*math.cos(.013*x+.03*y)
            marks=(-1815<x<-1320 and min(abs(y-v) for v in [-540,-270,0,270,540])<4)
            if marks and r.random()>.13: g+=87+8*micro
            rgb=(g,g+2,g+4); ru=158
            if drain:
                dy=min(abs(y-v) for v in [-355,355]); inner=-1194<x<-1174 and dy<17
                rib=((y+5)%6.5)<2.7
                g=(19 if inner and not rib else 86)+10*micro
                rgb=(g,g+2,g+3); ru=135 if inner and not rib else 84; water=0
        elif x<-1149:
            g=108+10*micro+3*wave
            if (y+710)%81<1.6:g*=.7
            rgb=(g+4,g+2,g);ru=154
        else:
            dx=(x+1148)%63
            dy=(y+718+(30 if int((x+1148)//63)%2 else 0))%60
            g=130+3*wave+11*micro+5*math.sin(1.8*int((y+718)//60)+2.73*int((x+1148)//63))
            if dx<1.65 or dy<1.65:g*=.70
            rgb=(g+3,g+1,g-3);ru=182
        base.extend(clamp(c*(1-.18*water)) for c in rgb)
        v=clamp(ru +9*wave+12*micro-water*(ru-28))
        rough.extend((v,v,v))
        relief=(1-water*.94)*(1 if x<-1164 else .6)
        norm.extend((clamp(128+(r.random()-.5)*53*relief),clamp(128+micro*53*relief),254))
for name,raw in [('BaseColor',base),('Roughness',rough),('Normal',norm)]:
    png('T_ME_ApresPluie_'+name,size,size,raw)
