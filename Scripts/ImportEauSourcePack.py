from pathlib import Path
import math
import sys
import unreal as u
A, M, T=u.EditorAssetLibrary,u.MaterialEditingLibrary,u.AssetToolsHelpers.get_asset_tools()
P=u.MaterialProperty
ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0,str(ROOT/'Scripts'))
from PackFilmPrints import existing_optics_film, textures as film_textures
SRC=ROOT/"ArtDirection/SourceAssets/Reassort/EauSourcePack"
DST="/Game/MarketEmpire/Art/Reassort"

def must(o,msg):
    if not o: raise RuntimeError(msg)
    return o

def imported(file,name,is_mesh=False):
    if A.does_asset_exist(DST+"/"+name):
        return must(A.load_asset(DST+"/"+name),name)
    t=u.AssetImportTask()
    for k,v in dict(filename=str(SRC/file),destination_path=DST,destination_name=name,automated=True,replace_existing=False,save=False).items():
        t.set_editor_property(k,v)
    if is_mesh:
        o=u.FbxImportUI()
        for k,v in dict(import_mesh=True,import_materials=False,import_textures=False).items(): o.set_editor_property(k,v)
        for k,v in dict(combine_meshes=True,auto_generate_collision=False,generate_lightmap_u_vs=False,import_uniform_scale=1.,import_rotation=u.Rotator(yaw=90.)).items(): o.static_mesh_import_data.set_editor_property(k,v)
        t.set_editor_property("factory",u.FbxFactory())
        t.set_editor_property("options",o)
    T.import_asset_tasks([t])
    return must(next((o for o in t.get_objects() if isinstance(o,u.StaticMesh if is_mesh else u.Texture2D)),None),name)

def mat(name,blend=None):
    path=DST+"/"+name
    m=A.load_asset(path) if A.does_asset_exist(path) else T.create_asset(name,DST,u.Material,u.MaterialFactoryNew())
    M.delete_all_material_expressions(m)
    if blend:
        m.set_editor_property("blend_mode",blend)
        m.set_editor_property("translucency_lighting_mode",u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    return m

def prop(m,value,target,row):
    if isinstance(value,tuple):
        n=M.create_material_expression(m,u.MaterialExpressionConstant3Vector,-430,row)
        n.set_editor_property("constant",u.LinearColor(*value,1.))
    else:
        n=M.create_material_expression(m,u.MaterialExpressionConstant,-430,row)
        n.set_editor_property("r",value)
    must(M.connect_material_property(n,"",getattr(P,target)),target)

def sample(m,tex,target,row,mask=False):
    n=M.create_material_expression(m,u.MaterialExpressionTextureSample,-510,row)
    n.set_editor_property("texture",tex)
    if mask: n.set_editor_property("sampler_type",u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    must(M.connect_material_property(n,"R" if mask else "RGB",getattr(P,target)),target)

def finish(m):
    M.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    M.recompile_material(m)
    must(A.save_loaded_asset(m,only_if_is_dirty=False),str(m))

paperTex=imported("Single/T_EauDeSource_50cl_BaseColor.png","T_ME_EauSourceV2_Label")
packTex=imported("Pack/T_EauDeSource_50cl_BaseColor.png","T_ME_EauSourcePack_BottleLabel")
filmTex,opacity=film_textures('EauSourcePack6',True)
opacity.set_editor_property("srgb",False)
opacity.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_MASKS)
for tex in (paperTex,packTex,filmTex,opacity): must(A.save_loaded_asset(tex,only_if_is_dirty=False),tex.get_name())

def make_label(n,tex):
    m=mat(n)
    sample(m,tex,"MP_BASE_COLOR",0)
    prop(m,.44,"MP_ROUGHNESS",150)
    prop(m,.33,"MP_SPECULAR",300)
    finish(m)
    return m
paper=make_label("M_EauSourceV2_Label",paperTex)
packPaper=make_label("M_EauSourcePack_BottleLabel",packTex)
blend=u.BlendMode.BLEND_TRANSLUCENT
pet=mat("M_EauSourceV2_PET",blend)
prop(pet,(.77,.84,.88),"MP_BASE_COLOR",0)
prop(pet,.17,"MP_ROUGHNESS",110)
prop(pet,.5,"MP_SPECULAR",225)
f=M.create_material_expression(pet,u.MaterialExpressionFresnel,-780,345)
f.set_editor_property("exponent",3.1)
edge=M.create_material_expression(pet,u.MaterialExpressionLinearInterpolate,-390,345)
edge.set_editor_property("const_a",.075)
edge.set_editor_property("const_b",.58)
must(M.connect_material_expressions(f,"",edge,"Alpha"),"PET fresnel")
must(M.connect_material_property(edge,"",P.MP_OPACITY),"PET opacity")
finish(pet)
film=mat("M_EauSourcePack_Film",blend)
sample(film,filmTex,"MP_BASE_COLOR",0)
sample(film,opacity,"MP_OPACITY",180,True)
prop(film,.33,"MP_ROUGHNESS",350)
prop(film,.5,"MP_SPECULAR",480)
film.set_editor_property("two_sided",True)
finish(film)
handle=mat("M_EauSourcePack_Poignee")
prop(handle,(.015,.17,.45),"MP_BASE_COLOR",0)
prop(handle,.42,"MP_ROUGHNESS",150)
finish(handle)
cap=must(A.load_asset(DST+"/M_EauSourceBouchon"),"cap")
water=must(A.load_asset(DST+"/M_EauSourceLiquide"),"water")

def setup(file,name,materials,height):
    mesh=imported(file,name,True)
    bounds=mesh.get_bounds()
    assert math.isclose(bounds.box_extent.z*2,height,abs_tol=.16),(bounds.origin,bounds.box_extent)
    assert abs(bounds.origin.z-bounds.box_extent.z)<.16
    keys=[str(s.get_editor_property("imported_material_slot_name")).lower() for s in mesh.get_editor_property("static_materials")]
    assert len(keys)==len(materials) and set(keys)==set(materials),keys
    for i,k in enumerate(keys): mesh.set_material(i,materials[k])
    must(A.save_loaded_asset(mesh,only_if_is_dirty=False),name)
    u.log(f"MARKET_EAU_ASSET_OK {name} {bounds.box_extent} {keys}")

def run():
    base={"m_bottle_pet":pet,"m_cap_blue":cap,"m_water":water}
    setup("Single/SM_EauDeSource_50cl.obj","SM_ME_EauSourceV2",dict(base,m_label=paper),20.50)
    setup("Pack/SM_Pack6_EauDeSource_50cl.obj","SM_ME_EauSourcePack6",dict(base,m_label=packPaper,m_shrinkwrap_film=existing_optics_film('EauSourcePack6',film),m_carryhandle=handle),22.965)
    u.log("MARKET_EAU_IMPORT_COMPLETE")
run()
