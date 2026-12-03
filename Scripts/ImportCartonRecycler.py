from pathlib import Path
import sys
import unreal as u

A=u.EditorAssetLibrary
M=u.MaterialEditingLibrary
T=u.AssetToolsHelpers.get_asset_tools()
P=u.MaterialProperty
ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(ROOT / 'Scripts'))
from StoreRenderProfile import apply_to_exterior_light
SRC=ROOT/'ArtDirection/SourceAssets/Reassort/BenneCartons'
DST='/Game/MarketEmpire/Art/Reassort'
BIN_TAG=u.Name('MarketRecycleBin')

def require(val, label):
    if not val: raise RuntimeError(label)
    return val

def save(obj):
    require(A.save_loaded_asset(obj,only_if_is_dirty=False),'save '+obj.get_name())

mesh_source = SRC / 'SM_Benne_Cartons.obj'
material_source = SRC / 'SM_Benne_Cartons.mtl'
texture_source = SRC / 'T_Benne_Cartons_BaseColor.png'
for path in (mesh_source, material_source, texture_source):
    require(path.is_file() and path.stat().st_size > 0, 'Source de la benne manquante ou vide : ' + str(path))

source=mesh_source.read_text(encoding='utf-8')
geometry=[]
faces=[]
for line in source.splitlines():
    if line.startswith(('v ','vt ','vn ')):
        geometry.append(line)
    elif line.startswith('usemtl '):
        faces.append(line)
    elif line.startswith('f '):
        original=line.split()[1:]
        unique=list(dict.fromkeys(original))
        if len(unique)>=3: faces.append('f '+' '.join(unique))
normalized='SM_Benne_Cartons_Import.obj'
require(geometry and any(line.startswith('f ') for line in faces), 'Géométrie OBJ de la benne absente')
import_text = 'mtllib SM_Benne_Cartons.mtl\no Benne_Cartons\n'+'\n'.join(geometry+faces)+'\n'
import_path = SRC / normalized
if not import_path.is_file() or import_path.read_text(encoding='utf-8') != import_text:
    import_path.write_text(import_text, encoding='utf-8')

def asset(name):
    return require(A.load_asset(DST+'/'+name),name)

def load_or_import(file,name,mesh=False):
    if A.does_asset_exist(DST+'/'+name): return asset(name)
    t=u.AssetImportTask()
    for k,v in dict(filename=str(SRC/file),destination_path=DST,destination_name=name,automated=True,replace_existing=False,save=False).items(): t.set_editor_property(k,v)
    if mesh:
        o=u.FbxImportUI()
        for k,v in dict(import_mesh=True,import_materials=False,import_textures=False).items(): o.set_editor_property(k,v)
        for k,v in dict(combine_meshes=True,auto_generate_collision=True,generate_lightmap_u_vs=False,import_uniform_scale=1.).items(): o.static_mesh_import_data.set_editor_property(k,v)
        t.set_editor_property('factory',u.FbxFactory())
        t.set_editor_property('options',o)
    T.import_asset_tasks([t])
    return require(next((x for x in t.get_objects() if isinstance(x,u.StaticMesh if mesh else u.Texture2D)),None),name)

def link(n,out,prop):
    require(M.connect_material_property(n,out,getattr(P,'MP_'+prop)),prop)

def scalar(m,val,prop,y):
    n=M.create_material_expression(m,u.MaterialExpressionConstant,-385,y)
    n.set_editor_property('r',val)
    link(n,'',prop)

def make_bin_material(name,rgb,metal,rough,texture):
    m=asset(name) if A.does_asset_exist(DST+'/'+name) else T.create_asset(name,DST,u.Material,u.MaterialFactoryNew())
    M.delete_all_material_expressions(m)
    if texture:
        n=M.create_material_expression(m,u.MaterialExpressionTextureSample,-510,-200)
        n.set_editor_property('texture',texture)
    else:
        n=M.create_material_expression(m,u.MaterialExpressionConstant3Vector,-510,-200)
        n.set_editor_property('constant',u.LinearColor(*[c/3294.6 if c<=10 else ((c/255.+.055)/1.055)**2.4 for c in rgb],1.))
    link(n,'RGB' if texture else '', 'BASE_COLOR')
    scalar(m,metal,'METALLIC',0)
    scalar(m,rough,'ROUGHNESS',160)
    M.recompile_material(m); save(m)
    return m

logo=load_or_import(texture_source.name,'T_ME_Benne_Cartons_BaseColor')
save(logo)
mats={name.lower():make_bin_material(name,rgb,metal,rough,logo if name=='M_Benne_Sign' else None) for name,rgb,metal,rough in (
    ('M_Benne_Body',(33,48,66),0.,.42),('M_Benne_Lid',(236,174,24),0.,.38),('M_Benne_Sign',(255,255,255),0.,.28),
    ('M_Metal_Galva',(184,191,199),.90,.30),('M_Wheel_Rubber',(23,25,28),0.,.78))}
mesh=load_or_import(normalized,'SM_Benne_Cartons',True)
keys=[str(s.get_editor_property('imported_material_slot_name')).lower() for s in mesh.get_editor_property('static_materials')]
require(len(keys)==5 and set(keys)==set(mats),'bin material slots '+str(keys))
for i,k in enumerate(keys): mesh.set_material(i,mats[k])
b=mesh.get_bounds()
extent=b.box_extent*2.
require(70.<extent.x<160. and 90.<extent.y<180. and 180.<extent.z<240. and abs(b.box_extent.z-b.origin.z)<.1,'bin is not in cm or ground pivot')
save(mesh)

def tune_film(name,print_name,mask_name):
    m=asset(name)
    mask=asset(mask_name)
    require(not mask.get_editor_property('srgb'),mask_name)
    M.delete_all_material_expressions(m)
    m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('translucency_lighting_mode',u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    m.set_editor_property('two_sided',False)
    m.set_editor_property('allow_front_layer_translucency',False)
    m.set_editor_property('refraction_method',u.RefractionMode.RM_NONE)
    paint=M.create_material_expression(m,u.MaterialExpressionTextureSample,-650,-250)
    paint.set_editor_property('texture',asset(print_name))
    link(paint,'RGB','BASE_COLOR')
    alpha=M.create_material_expression(m,u.MaterialExpressionTextureSample,-800,60)
    alpha.set_editor_property('texture',mask)
    alpha.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    band=M.create_material_expression(m,u.MaterialExpressionSmoothStep,-520,100)
    band.set_editor_property('const_min',.38)
    band.set_editor_property('const_max',.89)
    require(M.connect_material_expressions(alpha,'R',band,'Value'),'mask to band')
    op=M.create_material_expression(m,u.MaterialExpressionLinearInterpolate,-225,100)
    op.set_editor_property('const_a',.035)
    op.set_editor_property('const_b',.995)
    require(M.connect_material_expressions(band,'',op,'Alpha'),'band to opacity')
    link(op,'','OPACITY')
    scalar(m,.145,'ROUGHNESS',350)
    scalar(m,.43,'SPECULAR',500)
    M.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    M.recompile_material(m);save(m)
    u.log('ME_PACK_FILM '+name+' clear=0.035 paper=0.995 srgb=false')

tune_film('M_EauSourcePack_Film','T_ME_EauSourcePack_Film','T_ME_EauSourcePack_Opacity')
tune_film('M_Archive_MineralePack_Film','T_Archive_MineralePack_Film','T_Archive_MineralePack_Opacity')

level=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
require(level.load_level('/Game/MarketEmpire/Maps/StoreV02'),'StoreV02')
matches=[a for a in actors.get_all_level_actors() if a.actor_has_tag(BIN_TAG)]
require(len(matches)<=1,'duplicate bin')
position=u.Vector(-850,-350,2.)
rotation=u.Rotator(yaw=180.)
bin_actor=matches[0] if matches else require(actors.spawn_actor_from_class(u.StaticMeshActor,position,rotation),'spawn recycle bin')
bin_actor.set_actor_location_and_rotation(position,rotation,False,True)
bin_actor.set_actor_label('Benne a cartons - exterieur')
bin_actor.set_editor_property('tags',[BIN_TAG])
component=bin_actor.get_component_by_class(u.StaticMeshComponent)
component.set_static_mesh(mesh)
component.set_collision_profile_name('BlockAll')
light_tag=u.Name('MarketRecycleFill')
lighting=[a for a in actors.get_all_level_actors() if a.actor_has_tag(light_tag)]
primary=[a for a in lighting if a.get_actor_label()=='Eclairage du point de tri']
require(len(primary)<=1 and (not lighting or len(lighting)==1 or primary),'ambiguous primary bin light')
light_at=u.Vector(-1060,-375,275.)
light_rot=u.MathLibrary.find_look_at_rotation(light_at,position+u.Vector(0,0,85))
fill=(primary or lighting)[0] if lighting else require(actors.spawn_actor_from_class(u.RectLight,light_at,light_rot),'bin light')
fill.set_actor_location_and_rotation(light_at,light_rot,False,True)
fill.set_actor_label('Eclairage du point de tri')
fill.set_editor_property('tags',[light_tag])
lamp=fill.get_component_by_class(u.RectLightComponent)
apply_to_exterior_light(lamp)
lamp.set_mobility(u.ComponentMobility.MOVABLE)
lamp.set_intensity(1450.)
lamp.set_source_width(75.)
lamp.set_source_height(20.)
lamp.set_attenuation_radius(440.)
lamp.set_light_color(u.LinearColor(1.,.94,.83,1.))
require(level.save_current_level(),'Save StoreV02')
u.log('ME_BIN_PACK_READY '+str(extent)+' '+str(keys)+' '+str(bin_actor.get_actor_location()))

