"""After-rain street details in StoreV02. UE 5.8 editor Python; no automatic execution.
install(Path(...source...)): saves only owned assets, stages actors in the already-open
store map, leaves map saving / renderer validation to the caller. No runtime scripts,
external content, particles, controller tick or changes to sun/exposure/menu/gameplay.
Wind uses one inexpensive native material WPO shared by three opaque folded leaves.
"""
import math
from pathlib import Path
import unreal as u
from StoreRenderProfile import apply_to_exterior_light

DEST = '/Game/MarketEmpire/Art/AfterRain/Details'
WORLD = '/Game/MarketEmpire/Maps/StoreV02'
TAG = 'ME_AfterRainArt'
X = (-1900,-1730,-1530,-1280,-1170,-1164,-1157,-1149,-1080,-930,-780,-700)
Z = (1.2,2.4,2.8,1.3,0.2,0.5,10.5,11,7,2,2,0)
RAMP = (0,0,0,0,0,0,8,8,3,0,0,0)
# Deliberate accumulations against the gutter and beside the planters,
# with a quiet loading/pedestrian route. Each angle/scale is authored.
FALLEN = (
    (-1181,-393,18,.98),(-1178,-385,-46,.78),(-1174,-371,66,1.02),
    (-1184,-359,21,.81),(-1192,-405,-32,.63),(-1203,-430,25,.89),
    (-1181,299,38,.85),(-1173,307,-64,1.05),(-1186,314,63,.95),
    (-1181,329,-78,.71),(-1173,351,26,.90),(-1208,281,-30,.79),
    (-941,-514,23,1.02),(-952,-505,111,.81),(-958,-528,-56,.93),
    (-947,517,-43,.78),(-960,509,101,.97),(-980,527,75,.86),
    (-1454,-386,-34,.80),(-1477,-365,85,1.04),(-1014,172,-27,.90))
AIR = ((-1240,-219,8, 24,.95),(-1103,295,13,-37,.85),(-1432,119,6,56,1.06))
GROUND_MESH = 'SM_ME_ApresPluie_FeuilleSol'
AIR_MESH = 'SM_ME_ApresPluie_Feuille'
A=u.EditorAssetLibrary
M=u.MaterialEditingLibrary

def must(value, label):
    if not value:
        raise RuntimeError('AfterRainArt: '+label)
    return value

def surface(x,y):
    # cm; lower lip along the walk-in ramp. All authored positions avoid steep triangles.
    ramp = max(0.,min(1.,(175.-abs(y))/65.))
    for j in range(len(X)-1):
        if X[j] <= x <= X[j+1]:
            a=(x-X[j])/(X[j+1]-X[j])
            return (Z[j]-RAMP[j]*ramp)*(1-a)+(Z[j+1]-RAMP[j+1]*ramp)*a
    raise ValueError('Leaf outside authored ground')

def store(obj):
    must(A.save_loaded_asset(obj,only_if_is_dirty=False),'save '+obj.get_name())
    return obj

def leaf_mesh(src,name):
    ap=DEST+'/'+name
    if A.does_asset_exist(ap):
        return must(u.StaticMesh.cast(A.load_asset(ap)),name)
    task=u.AssetImportTask()
    for k,v in dict(filename=str(src/(name+'.obj')),destination_path=DEST,destination_name=name,automated=True,replace_existing=False,save=False).items():
        task.set_editor_property(k,v)
    options=u.FbxImportUI()
    for k,v in dict(import_mesh=True,import_materials=False,import_textures=False).items():
        options.set_editor_property(k,v)
    for k,v in dict(combine_meshes=True,auto_generate_collision=False,generate_lightmap_u_vs=False,import_uniform_scale=1.).items():
        options.static_mesh_import_data.set_editor_property(k,v)
    task.set_editor_property('factory',u.FbxFactory())
    task.set_editor_property('options',options)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh=must(next((o for o in task.get_objects() if isinstance(o,u.StaticMesh)),None),'OBJ '+name)
    e=mesh.get_bounds().box_extent
    must(2.5<max(e.x,e.y)<6 and e.z<1.5,'leaf OBJ cm, XY-upward plane: '+str(e))
    return store(mesh)

def mat(name):
    if A.does_asset_exist(DEST+'/'+name):
        m=A.load_asset(DEST+'/'+name)
        must(isinstance(m,u.Material),'owned material '+name)
        M.delete_all_material_expressions(m)
    else:
        m=must(u.AssetToolsHelpers.get_asset_tools().create_asset(name,DEST,u.Material,u.MaterialFactoryNew()),'material '+name)
    return m

def prop(node,slot,out=''):
    must(M.connect_material_property(node,out,getattr(u.MaterialProperty,'MP_'+slot)),'material '+slot)

def scalar(m,x,slot,y=250):
    n=M.create_material_expression(m,u.MaterialExpressionConstant,-320,y)
    n.set_editor_property('r',x)
    prop(n,slot)

def color(m,rgb,slot,y):
    n=M.create_material_expression(m,u.MaterialExpressionConstant3Vector,-320,y)
    n.set_editor_property('constant',u.LinearColor(*rgb,1))
    prop(n,slot)

def custom(m,title,code,args,y):
    n=M.create_material_expression(m,u.MaterialExpressionCustom,-255,y)
    n.set_editor_property('description',title)
    n.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs=[]
    for key,_ in args:
        inp=u.CustomInput()
        inp.set_editor_property('input_name',u.Name(key))
        inputs.append(inp)
    n.set_editor_property('inputs',inputs)
    n.set_editor_property('code',code)
    for key,source in args:
        must(M.connect_material_expressions(source,'',n,key),'graph input '+key)
    return n

# Narrow central rib, angled veins fading toward edges, pigmented tip and darker margin.
# Values are in linear space, not byte-space. The surface remains dieletric.
LEAF_COLOR = """
float x=Coord.x-0.5+0.026*sin(6.283*Coord.y);
float rib=1.0-smoothstep(0.008,0.029,abs(x));
float side=abs(frac(Coord.y*5.0-abs(x)*3.2)-0.50);
float veins=(1.0-smoothstep(0.018,0.10,side))*(1.0-smoothstep(0.21,0.49,abs(x)));
float seed=frac(sin(dot(floor(At.xy*0.33),float2(.075,.067)))*34.73);
float3 ochre=float3(.255,.108,.023);
float3 umber=float3(.103,.058,.017);
float3 c=lerp(ochre,umber,seed*.70+Coord.y*.25);
float margin=smoothstep(.22,.48,abs(x))*.14+smoothstep(.72,.99,Coord.y)*.18;
return c*(1.-margin)*(0.94+.06*sin(Coord.y*31.+4.*sin(12.*Coord.x)))+
       float3(.075,.045,.009)*(rib+.54*veins);
"""
# 18 cm drift with calm intervals and small pitch/roll across the folded blade.
# Phases are per world-position, not a row of perfectly synchronized leaves.
WIND = """
float phase=frac(dot(At.xy,float2(.017,.011)))*6.2831853;
float t=Seconds*.69+phase;
float gust=smoothstep(-.30,.90,sin(t*.83+.76*sin(t*.27+phase)));
float drift=sin(t+.44*sin(1.7*t));
float bend=sin(t*3.1+Coord.y*2.7+phase)*1.25;
float rise=1.-cos(1.6*t);
return float3(18.*drift+3.*sin(2.11*t),10.*sin(.81*t+phase),rise*4.+bend)*gust;
"""

def leaves_material(name,moving):
    m=mat(name)
    m.set_editor_property('two_sided',True)
    uv=M.create_material_expression(m,u.MaterialExpressionTextureCoordinate,-860,-300)
    pos=M.create_material_expression(m,u.MaterialExpressionObjectPositionWS,-850,-60)
    p=custom(m,'Nervures et pigment',LEAF_COLOR,(('Coord',uv),('At',pos)),-250)
    prop(p,'BASE_COLOR')
    scalar(m,.43 if moving else .50,'ROUGHNESS',10)
    if moving:
        t=M.create_material_expression(m,u.MaterialExpressionTime,-820,350)
        w=custom(m,'Brise au ras du sol (cm)',WIND,(('Coord',uv),('At',pos),('Seconds',t)),300)
        prop(w,'WORLD_POSITION_OFFSET')
    M.recompile_material(m)
    return store(m)

def hardware(name,rgb,rough,metal,glow=None):
    m=mat(name)
    color(m,rgb,'BASE_COLOR',-160)
    scalar(m,rough,'ROUGHNESS',80)
    scalar(m,metal,'METALLIC',220)
    if glow:
        color(m,glow,'EMISSIVE_COLOR',360)
    M.recompile_material(m)
    return store(m)

def install(source):
    src=Path(source).resolve()
    if not (src/(GROUND_MESH+'.obj')).is_file() and (src/'source').is_dir():
        src=src/'source'
    world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    must(world and world.get_path_name().split('.')[0]==WORLD,'expected StoreV02')
    for s in (GROUND_MESH,AIR_MESH):
        must((src/(s+'.obj')).is_file(),'source/'+s+'.obj')
    if not A.does_directory_exist(DEST):
        must(A.make_directory(DEST),'asset directory')
    ground_mesh=leaf_mesh(src,GROUND_MESH)
    air_mesh=leaf_mesh(src,AIR_MESH)
    rest=leaves_material('M_ME_AR_Feuille_Humide',False)
    wind=leaves_material('M_ME_AR_Feuille_Brise',True)
    shell=hardware('M_ME_AR_Luminaire_Laque',(.033,.043,.047),.43,.34)
    lens=hardware('M_ME_AR_Diffuseur_Auvent',(.77,.68,.53),.34,0.,(3.2,2.15,1.24))
    steel=must(A.load_asset('/Engine/BasicShapes/Cube.Cube'),'native cube')
    actors=u.get_editor_subsystem(u.EditorActorSubsystem)
    prior=[a for a in actors.get_all_level_actors() if a.actor_has_tag(u.Name(TAG))]
    used=set()
    def actor(key,label,cls,xyz,rot):
        unique=TAG+'_'+key
        must(key not in used,'duplicate request '+key)
        used.add(key)
        matches=[a for a in prior if a.actor_has_tag(u.Name(unique))]
        must(len(matches)<2,'duplicate existing actor '+key)
        a=matches[0] if matches else must(actors.spawn_actor_from_class(cls,u.Vector(*xyz),rot),'spawn '+key)
        must(isinstance(a,cls),'class '+key)
        a.set_actor_label(label)
        a.set_editor_property('tags',[u.Name(TAG),u.Name(unique)])
        a.set_actor_location_and_rotation(u.Vector(*xyz),rot,False,True)
        return a
    def static(key,label,mesh,material,xyz,rot,scale,bounds=1.,shadow=True):
        a=actor(key,label,u.StaticMeshActor,xyz,rot)
        c=a.get_component_by_class(u.StaticMeshComponent)
        c.set_static_mesh(mesh)
        c.set_material(0,material)
        c.set_collision_profile_name('NoCollision')
        c.set_editor_property('generate_overlap_events',False)
        c.set_editor_property('cast_shadow',shadow)
        c.set_editor_property('bounds_scale',bounds)
        a.set_actor_scale3d(u.Vector(*scale))
        return c
    for i,(x,y,angle,size) in enumerate(FALLEN):
        static('Depot%02d'%i,'Feuille humide %02d'%(i+1),ground_mesh,rest,
               (x,y,surface(x,y)+.32),u.Rotator(yaw=angle),(size,size,size))
    for i,(x,y,h,angle,size) in enumerate(AIR):
        static('Brise%02d'%i,'Feuille dans la brise %02d'%(i+1),air_mesh,wind,
               (x,y,surface(x,y)+h),u.Rotator(pitch=12+i*7,yaw=angle,roll=-16+i*19),
               (size,size,size),bounds=14.,shadow=False)
    # Light strips in the down-facing seat of the existing canopy: UE cube is 100 cm.
    # Side toward entrance rather than bins, and outside pallet/door volumes.
    for i,y in enumerate((-106.,106.)):
        static('Corps%d'%i,'Reglette sous auvent : chassis '+str(i+1),steel,shell,(-811,y,301.8),
               u.Rotator(),(.093,.89,.032))
        static('Diffuseur%d'%i,'Reglette sous auvent : opaline '+str(i+1),steel,lens,(-811,y,299.8),
               u.Rotator(),(.058,.83,.009),shadow=False)
    def rect(key,label,point,target,rgb,lm,width,height,radius,spec,shadows):
        p=u.Vector(*point)
        a=actor(key,label,u.RectLight,point,u.MathLibrary.find_look_at_rotation(p,u.Vector(*target)))
        c=a.get_component_by_class(u.RectLightComponent)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        c.set_intensity_units(u.LightUnits.LUMENS)
        c.set_intensity(lm)
        c.set_source_width(width)
        c.set_source_height(height)
        c.set_attenuation_radius(radius)
        c.set_light_color(u.LinearColor(*rgb,1),False)
        c.set_editor_property('specular_scale',spec)
        c.set_editor_property('cast_shadows',shadows)
        apply_to_exterior_light(c)
    # Local lighting only. One warm lobe approximates the two strips; two broad
    # low-specular cool fills keep the road legible without mirror-like panels or a global grade.
    rect('Porche','Lueur chaude du porche',(-818,0,297),(-1150,5,0),
         (1.,.72,.45),1800.,184.,15.,830.,.88,True)
    rect('Rue','Ciel couvert : chaussee',(-1600,-435,595),(-1420,-80,0),
         (.56,.72,1.),13600.,510.,260.,1380.,.20,False)
    rect('RetourRue','Ciel couvert : bordure',(-1470,625,455),(-1300,280,2),
         (.54,.73,.96),7500.,360.,200.,1030.,.28,False)
    expected=len(FALLEN)+len(AIR)+7
    must(len(used)==expected,'detail count')
    unknown=[a.get_actor_label() for a in prior if not any(a.actor_has_tag(u.Name(TAG+'_'+k)) for k in used)]
    must(not unknown,'unexpected owned actors: '+str(unknown))
    return {'authoring':'local direct facade + road, opaque leaf WPO, no global post process',
            'ground_leaves':len(FALLEN),'wind_leaves':len(AIR),'lights':3,'actors':len(used),
            'asset_root':DEST,'controls_or_collision_changed':False}
