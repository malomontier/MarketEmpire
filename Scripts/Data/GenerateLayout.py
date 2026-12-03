import json
from pathlib import Path
HERE=Path(__file__).resolve().parent
P=HERE.parent.parent
materials={
 'Wall':{'color':'#E3E2D9','roughness':.72},'Ceiling':{'color':'#F2F1E9','roughness':.82},
 'Floor':{'color':'#C2BDB0','roughness':.27,'texture':'Carrelage'},'FloorWarm':{'color':'#C1BCAD','roughness':.31,'texture':'Carrelage'},
 'Concrete':{'color':'#928F86','roughness':.83,'texture':'Beton'},'Asphalt':{'color':'#414341','roughness':.96,'texture':'Asphalte','uv':8},
 'Wood':{'color':'#A8845A','roughness':.55,'texture':'Bois'},'Kraft':{'color':'#9E754B','roughness':.88,'texture':'Kraft'},
 'Steel':{'color':'#ADB6B5','roughness':.32,'metallic':.8},'Black':{'color':'#252B2B','roughness':.5},
 'White':{'color':'#F4F4EF','roughness':.46},'Paper':{'color':'#F5F0DC','roughness':.85},
 'Green':{'color':'#236347','roughness':.45},'Orange':{'color':'#C9823A','roughness':.52},'Blue':{'color':'#3B7792','roughness':.53},
 'Cream':{'color':'#C9BA99','roughness':.82},'Burgundy':{'color':'#733C40','roughness':.82},'Denim':{'color':'#414D62','roughness':.87},
 'Hair':{'color':'#312620','roughness':.88},'SkinLight':{'color':'#D8AE91','roughness':.65},'SkinMedium':{'color':'#AD7858','roughness':.65},'SkinDark':{'color':'#76503C','roughness':.65},
 'Glass':{'color':'#B7D6D5','roughness':.12,'opacity':.19},'Screen':{'color':'#3EAA99','roughness':.28,'emissive':.8},
 'Light':{'color':'#FFF3D8','roughness':.35,'emissive':5.0},'Soil':{'color':'#55453B','roughness':.95},'Leaf':{'color':'#526E41','roughness':.89},
}
blocks=[];lights=[];signs=[]
def b(name,at,size,mat,col=True,shape='Cube',rot=(0,0,0)):
    blocks.append({'name':name,'at':at,'size':size,'material':mat,'collision':col,'shape':shape,'rotation':rot})
def sign(name,at,size,rotation=(0,180,0),color=(248,248,241)):
    signs.append({'label':name,'at':at,'size':size,'rotation':rotation,'color':color})
# Local 14 m x 10 m shop with a 2.8 m opening centred on the street facade.
b('Dalle principale',(0,0,-12.5),(1400,1000,25),'Concrete')
for i in range(14):
    for j in range(10):
        b(f'Dalle carrelage {i:02}-{j:02}',(-650+i*100,-450+j*100,-.7),(99.3,99.3,2),'Floor' if (i+j)%3 else 'FloorWarm',False)
b('Mur du fond',(700,0,180),(20,1000,360),'Wall')
for y in [-500,500]:
    b(f'Mur latéral {y}',(0,y,180),(1400,20,360),'Wall')
    b(f'Plinthe {y}',(0,y*.976,7),(1380,4,14),'Black',False)
b('Plinthe arrière',(686,0,7),(4,980,14),'Black',False)
b('Plafond',(0,0,370),(1400,1000,20),'Ceiling')
for side in [-1,1]:
    y=side*320
    b(f'Façade basse {side}',(-700,y,40),(20,360,80),'Wall')
    b(f'Vitrine {side}',(-700,y,192),(5,345,222),'Glass')
    b(f'Façade haute {side}',(-700,y,334),(20,360,52),'Wall')
    for edge in [140,320,500]: b(f'Montant vitrine {side}-{edge}',(-703,side*edge,193),(14,10,226),'Black')
    b(f'Rail vitrine bas {side}',(-703,y,81),(13,360,6),'Steel')
    b(f'Rail vitrine haut {side}',(-703,y,302),(13,360,6),'Steel')
    b(f'Cadre porte {side}',(-718,side*145,110),(9,7,220),'Black')
b('Linteau entrée',(-700,0,305),(20,280,110),'Wall')
b('Rail portes coulissantes',(-718,0,227),(18,500,12),'Steel',False)
b('Enseigne de façade',(-724,0,315),(14,410,62),'Green',False)
sign('MARCHÉ 01',(-733,0,315),42)
b('Paillasson',(-615,0,1.8),(150,250,2),'Black',False)
# Street, curb, facade canopy and protected edge of the playable environment.
b('Sol extérieur',(-1300,0,-15),(1200,1400,30),'Concrete')
b('Trottoir',(-930,0,1),(460,1400,2),'Concrete',False)
b('Rue',(-1530,0,.8),(730,1400,1.6),'Asphalt',False)
b('Bordure',(-1160,0,5),(12,1400,10),'Concrete',False)
b('Auvent entrée',(-790,0,310),(175,470,13),'Green')
for y in [-220,220]:
    b(f'Structure auvent {y}',(-810,y,155),(8,8,310),'Steel')
    b(f'Borne {y}',(-820,y,47),(17,17,94),'Steel',True,'Cylinder')
for y in [-530,530]:
    b(f'Bac végétal {y}',(-860,y,26),(115,70,52),'Concrete')
    b(f'Terre {y}',(-860,y,53),(106,62,3),'Soil',False)
    for off in [-24,0,24]: b(f'Vegetal {y}-{off}',(-860,y+off,75),(45,42,55),'Leaf',False,'Sphere')
for y in [-540,-270,0,270,540]:
    b(f'Marquage parking {y}',(-1550,y,2),(520,8,2),'White',False)
for y in [-695,695]: b(f'Limite rue {y}',(-1300,y,70),(1200,20,140),'Concrete')
b('Limite rue fond',(-1890,0,70),(20,1400,140),'Concrete')
# Refrigerated display mockup, not an operational product category yet.
b('Vitrine froide caisse',(620,0,92),(115,220,180),'White')
b('Vitrine froide façade',(558,0,113),(5,212,120),'Glass',False)
b('Vitrine froide grille',(555,0,22),(8,210,35),'Black',False)
b('Vitrine froide bandeau',(558,0,180),(8,218,24),'Green',False)
sign('PROCHAINEMENT',(553,0,181),16)
# Interior visual language: painted beams, ceiling luminaires, category boards.
for x in [-450,-50,350]:
    for y in [-250,250]:
        b(f'Luminaire {x}-{y}',(x,y,354),(170,46,8),'Black',False)
        b(f'Diffuseur {x}-{y}',(x,y,348),(160,38,5),'Light',False)
        lights.append({'at':[x,y,340],'intensity':4200,'width':160,'height':42,'radius':950})
for x in [-500,0,500]:
    b(f'Poutre plafond {x}',(x,0,357),(12,980,10),'Steel',False)
# Checkout lane dividers positioned outside the customer route.
b('Panneau file caisse',(-360,415,230),(7,130,48),'Green',False)
sign('CAISSE 01',(-365,415,230),27)
for x in [-230,-105,20]:
    b(f'Repère file {x}',(x,300,1.7),(75,6,1.5),'Green',False)
stations=[
 {'kind':0,'name':'Bureau des commandes','at':[-350,-330,0]},
 {'kind':1,'name':'Zone de livraison','at':[0,-330,0]},
 {'kind':2,'name':'Rayon épicerie','at':[250,-20,0]},
 {'kind':3,'name':'Caisse 01','at':[-360,310,0]},
]
layout={'version':2,'materials':materials,'blocks':blocks,'lights':lights,'signs':signs,'stations':stations,'player_start':[-480,-170,100],'menu_start':[-490,-75,100],'door':[-718,0,0]}
(HERE/'StoreLayout.json').write_text(json.dumps(layout,ensure_ascii=False,indent=2),encoding='utf-8')
# C++ fallback for the two original, empty v0.0.1 maps.
def vec(v):return 'FVector('+','.join(str(x) for x in v)+')'
def rot(v):return 'FRotator('+','.join(str(x) for x in v)+')'
# Full room except repeated floor tiles; fallback uses a single polished floor slab.
lines=[]
for item in blocks:
    if item['name'].startswith('Dalle carrelage'):continue
    mat='Floor' if item['name']=='Dalle principale' else item['material']
    lines.append(f'Block({vec(item["at"])},{vec(item["size"])},TEXT("{mat}"),{str(item["collision"]).lower()},TEXT("{item["shape"]}"),{rot(item["rotation"])});')
lines.append('GetWorld()->SpawnActor<AMarketDoor>(FVector(-718,0,0),FRotator::ZeroRotator);')
for light in lights:lines.append(f'RoomLight({vec(light["at"])},{light["intensity"]}.f,{light["width"]}.f,{light["height"]}.f,{light["radius"]}.f);')
for item in stations:lines.append(f'Fixture(EMarketStation::{["Order","Delivery","Shelf","Checkout","Upgrade"][item["kind"]]},{vec(item["at"])});')
(P/'Source/MarketEmpire/Private/MarketLayout.inl').write_text('\n'.join(lines)+'\n')
print(f'{len(blocks)} blocs, {len(lights)} lumières, {len(stations)} stations, {len(signs)} enseignes')
