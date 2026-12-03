"""StoreV02: install one authored after-rain exterior, on the loaded map only."""
from pathlib import Path
import math
import unreal as u

DEST = "/Game/MarketEmpire/Art/AfterRain"
MAP = "/Game/MarketEmpire/Maps/StoreV02"
TAG = "ME_AfterRain_Terrain_v1"
LABEL = "Abords du magasin - chaussée après la pluie"
MESH_NAME = "SM_ME_ApresPluie_Sol"
EXPECTED = {
    "Sol extérieur": ((-1300,0,-15),(1200,1400,30)),
    "Trottoir": ((-930,0,1),(460,1400,2)),
    "Rue": ((-1530,0,.8),(730,1400,1.6)),
    "Bordure": ((-1160,0,5),(12,1400,10)),
    **{"Marquage parking " + str(y): ((-1550,y,2),(520,8,2)) for y in (-540,-270,0,270,540)}
}
SAMPLES = (
    (-1814,-490,1.8), (-1530,389,2.8), (-1171,370,.21),
    (-1150,335,10.94), (-1150,0,2.94), (-935,400,2.17), (-710,20,.25)
)
A = u.EditorAssetLibrary
M = u.MaterialEditingLibrary

def req(condition, text):
    if not condition: raise RuntimeError("AfterRainTerrain: " + text)
    return condition

def props(obj, **settings):
    for k,v in settings.items(): obj.set_editor_property(k,v)

def xyz(v): return (v.x,v.y,v.z)
def near(a,b,t=.07): return all(abs(v-w)<t for v,w in zip(a,b))
def tag(actor,name): return name in map(str,actor.get_editor_property("tags"))
def get_or_import(source, cls, is_mesh=False):
    name = source.stem
    path = DEST + "/" + name
    if A.does_asset_exist(path):
        result=A.load_asset(path)
    else:
        task=u.AssetImportTask()
        props(task,filename=str(source),destination_path=DEST,destination_name=name,automated=True,replace_existing=False,save=False)
        if is_mesh:
            opts=u.FbxImportUI()
            props(opts,import_mesh=True,import_materials=False,import_textures=False)
            props(opts.static_mesh_import_data,combine_meshes=True,auto_generate_collision=True,
                  generate_lightmap_u_vs=False,import_uniform_scale=1.)
            props(task,factory=u.FbxFactory(),options=opts)
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        result=next((x for x in task.get_objects() if isinstance(x,cls)),None)
    req(isinstance(result,cls) and result.get_path_name().split(".")[0]==path, "asset absent, déplacé ou type inattendu : "+path)
    return result

def make_material(source):
    name="M_ME_ApresPluie_Sol"
    path=DEST+"/"+name
    m=A.load_asset(path) if A.does_asset_exist(path) else u.AssetToolsHelpers.get_asset_tools().create_asset(name,DEST,u.Material,u.MaterialFactoryNew())
    req(isinstance(m,u.Material),path)
    rows=(
        ("BaseColor",True,u.TextureCompressionSettings.TC_DEFAULT,u.MaterialSamplerType.SAMPLERTYPE_COLOR,"RGB",u.MaterialProperty.MP_BASE_COLOR),
        ("Roughness",False,u.TextureCompressionSettings.TC_MASKS,u.MaterialSamplerType.SAMPLERTYPE_MASKS,"R",u.MaterialProperty.MP_ROUGHNESS),
        ("Normal",False,u.TextureCompressionSettings.TC_NORMALMAP,u.MaterialSamplerType.SAMPLERTYPE_NORMAL,"RGB",u.MaterialProperty.MP_NORMAL)
    )
    texs=[]
    for suffix,srgb,compression,sampler,output,prop in rows:
        t=get_or_import(source/("T_ME_ApresPluie_"+suffix+".png"),u.Texture2D)
        props(t,compression_settings=compression,srgb=srgb)
        req(t.get_editor_property("srgb")==srgb and t.get_editor_property("compression_settings")==compression,suffix+" encoding")
        req(A.save_loaded_asset(t,only_if_is_dirty=False),"cannot save "+suffix)
        texs.append(t)
    M.delete_all_material_expressions(m)
    for i,(_,_,_,sampler,output,prop) in enumerate(rows):
        node=M.create_material_expression(m,u.MaterialExpressionTextureSample,-510,240*i-180)
        props(node,texture=texs[i],sampler_type=sampler)
        req(M.connect_material_property(node,output,prop),"PBR texture connection "+str(prop))
    # Dielectric asphalt/concrete/water; no reflection overlays or extra puddle planes.
    props(m,two_sided=True)
    M.recompile_material(m)
    req(A.save_loaded_asset(m,only_if_is_dirty=False),"cannot save terrain material")
    return m

def identity(actors):
    original={}
    installed=[]
    for a in actors:
        if tag(a,TAG): installed.append(a)
        key=a.get_actor_label()
        if key not in EXPECTED: continue
        req(key not in original and isinstance(a,u.StaticMeshActor) and tag(a,"MarketV02Generated"),"unexpected legacy actor: "+key)
        component=a.static_mesh_component
        sm=component.get_editor_property("static_mesh")
        pos,size=EXPECTED[key]
        rot=a.get_actor_rotation()
        req(sm and sm.get_path_name()=="/Engine/BasicShapes/Cube.Cube"
            and near(xyz(a.get_actor_location()),pos) and near(xyz(a.get_actor_scale3d()),[v/100. for v in size])
            and near((rot.roll,rot.pitch,rot.yaw),(0,0,0)), "legacy shape or transform changed: "+key)
        original[key]=a
    req(len(installed)<=1,"duplicate tagged terrains")
    if installed:
        a=installed[0]
        req(isinstance(a,u.StaticMeshActor) and a.get_actor_label()==LABEL and not original, "partial or ambiguous previous install")
        sm=a.static_mesh_component.get_editor_property("static_mesh")
        req(sm and sm.get_path_name().split(".")[0]==DEST+"/"+MESH_NAME,"existing mesh ownership mismatch")
    else:
        req(set(original)==set(EXPECTED),"missing legacy actors: "+str(sorted(set(EXPECTED)-set(original))))
    return original, installed[0] if installed else None

def hit_z(comp,x,y):
    # Use the component itself, never a hit on the legacy cubes, pallet or a collision-only floor.
    result=comp.line_trace_component(u.Vector(x,y,55),u.Vector(x,y,-65),False,False,False)
    if result is None: return None
    if isinstance(result,(tuple,list)):
        for val in result:
            if isinstance(val,u.Vector): return float(val.z)
    return None

def check_footprint(actor):
    origin,extent=actor.get_actor_bounds(False)
    return near(xyz(origin)[:2],(-1300,0),.15) and near(xyz(extent),(600,700,5.5),.3) and abs(origin.z-5.5)<.2

def orient_and_verify(actor, comp):
    # The OBJ reader can choose a different coordinate system. Accept only the authored
    # footprint AND street-to-entrance heights (including the lowered pedestrian curb).
    for angles in [(0,0,0),(0,0,180),(0,0,90),(0,0,-90)]+[
            (pitch,roll,yaw) for pitch,roll in [(90,0),(-90,0),(0,90),(0,-90),(0,180)] for yaw in (0,90,180,-90)]:
        pitch,roll,yaw=angles
        actor.set_actor_rotation(u.Rotator(pitch=pitch,roll=roll,yaw=yaw),False)
        if not check_footprint(actor): continue
        probes=[hit_z(comp,x,y) for x,y,z in SAMPLES]
        if all(v is not None and abs(v-z)<.55 for v,(_,_,z) in zip(probes,SAMPLES)):
            return probes
    raise RuntimeError("AfterRainTerrain: no orientation with authored 1200x1400 cm footprint and seven blocking height samples")

def install(source):
    """Import PBR and geometry, replace only checked legacy actors. Caller saves level."""
    source=Path(source).resolve()
    for f in [MESH_NAME+".obj"]+["T_ME_ApresPluie_"+s+".png" for s in ("BaseColor","Roughness","Normal")]:
        req((source/f).is_file(),"missing source "+f)
    ed=u.get_editor_subsystem(u.UnrealEditorSubsystem)
    world=ed.get_editor_world()
    req(world and world.get_path_name().split(".")[0]==MAP,"load StoreV02 first")
    actors=u.get_editor_subsystem(u.EditorActorSubsystem)
    legacy,existing=identity(actors.get_all_level_actors())
    A.make_directory(DEST)
    mesh=get_or_import(source/(MESH_NAME+".obj"),u.StaticMesh,True)
    req(len(mesh.get_editor_property("static_materials"))==1,"unexpected terrain material slots")
    mat=make_material(source)
    mesh.set_material(0,mat)
    body=mesh.get_editor_property("body_setup")
    req(body,"missing BodySetup")
    props(body,collision_trace_flag=u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE,double_sided_geometry=True)
    req(body.get_editor_property("collision_trace_flag")==u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE, "complex as simple not active")
    req(A.save_loaded_asset(mesh,only_if_is_dirty=False),"cannot save terrain mesh")
    actor=existing or actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(-1300,0,0))
    req(actor,"cannot spawn ground")
    try:
        comp=actor.static_mesh_component
        comp.set_mobility(u.ComponentMobility.MOVABLE)
        comp.set_static_mesh(mesh)
        comp.set_material(0,mat)
        comp.set_collision_profile_name("BlockAll")
        comp.set_editor_property("generate_overlap_events",False)
        actor.set_actor_scale3d(u.Vector(1,1,1))
        actor.set_actor_location(u.Vector(-1300,0,0),False,True)
        heights=orient_and_verify(actor,comp)
        comp.set_mobility(u.ComponentMobility.STATIC)
        req(all(hit_z(comp,x,y) is not None for x,y,_ in SAMPLES),"collision not active after registration")
        actor.set_actor_label(LABEL)
        actor.set_editor_property("tags",[u.Name(TAG)])
    except Exception:
        if not existing: actors.destroy_actor(actor)
        raise
    for old in legacy.values(): req(actors.destroy_actor(old),"failed to remove validated legacy actor")
    return {"terrain":actor.get_path_name(),"old_removed":list(legacy.keys()),"footprint_cm":[1200,1400],
            "mesh":mesh.get_path_name(),"pbr_material":mat.get_path_name(),"collision":"complex_as_simple_BlockAll",
            "collision_z_cm":[round(z,3) for z in heights],"reused":bool(existing)}
