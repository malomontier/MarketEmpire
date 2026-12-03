import json
from pathlib import Path
import unreal as u

ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC = ROOT / "ArtDirection/SourceAssets/Reassort"
DST = "/Game/MarketEmpire/Art/Reassort"
A = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
T = u.AssetToolsHelpers.get_asset_tools()
A.make_directory(DST)

def task(source, name, options=None):
    t = u.AssetImportTask()
    for k,v in dict(filename=str(source), destination_path=DST, destination_name=name, automated=True,
                    replace_existing=True, save=False).items():
        t.set_editor_property(k,v)
    if options:
        t.set_editor_property("factory",u.FbxFactory())
        t.set_editor_property("options",options)
    T.import_asset_tasks([t])
    o = A.load_asset(f"{DST}/{name}")
    if not o:
        raise RuntimeError(f"Unable to import {source} as {name}: {t.imported_object_paths}")
    return o

def texture(folder, filename, name, mode):
    o = task(SRC/folder/(filename+".png"),name)
    o.set_editor_property("srgb", mode=="color")
    if mode == "normal":
        o.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_NORMALMAP)
    if mode == "rough":
        o.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_MASKS)
    A.save_loaded_asset(o,only_if_is_dirty=False)
    return o

def material(name):
    o = A.load_asset(f"{DST}/{name}") if A.does_asset_exist(f"{DST}/{name}") else T.create_asset(name,DST,u.Material,u.MaterialFactoryNew())
    M.delete_all_material_expressions(o)
    return o

def constant(o, val, name, y):
    p=M.create_material_expression(o,u.MaterialExpressionConstant,-420,y)
    p.set_editor_property("r",val)
    M.connect_material_property(p,"",getattr(u.MaterialProperty,name))

def rgb(o, val, name, y):
    p=M.create_material_expression(o,u.MaterialExpressionConstant3Vector,-420,y)
    p.set_editor_property("constant",u.LinearColor(*val,1.0))
    M.connect_material_property(p,"",getattr(u.MaterialProperty,name))

def finish(o):
    M.set_base_material_usage(o,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    M.recompile_material(o)
    A.save_loaded_asset(o,only_if_is_dirty=False)
    return o

def printmat(name,folder,prefix,normal=False):
    o=material(name)
    for i,(tag,mode,prop,socket,sampler) in enumerate((
        ("BaseColor","color","MP_BASE_COLOR","RGB",u.MaterialSamplerType.SAMPLERTYPE_COLOR),
        ("Roughness","rough","MP_ROUGHNESS","R",u.MaterialSamplerType.SAMPLERTYPE_MASKS),
        ("Normal_DX","normal","MP_NORMAL","RGB",u.MaterialSamplerType.SAMPLERTYPE_NORMAL))):
        if mode=="normal" and not normal:
            continue
        tex=texture(folder,prefix+"_"+tag,"T_"+prefix+"_"+tag,mode)
        node=M.create_material_expression(o,u.MaterialExpressionTextureSample,-520,i*210)
        node.set_editor_property("texture",tex)
        node.set_editor_property("sampler_type",sampler)
        M.connect_material_property(node,socket,getattr(u.MaterialProperty,prop))
    constant(o,.32,"MP_SPECULAR",630)
    return finish(o)

carton=printmat("M_CartonKraft","Carton","Carton",True)
cereal=printmat("M_CerealesImpression","Cereales","ME_Cereales",True)
label=printmat("M_ColaEtiquette","Cola","ME_Cola")
fiber=material("M_CerealesTranche")
rgb(fiber,(.21,.145,.086),"MP_BASE_COLOR",0); constant(fiber,.84,"MP_ROUGHNESS",130)
finish(fiber)
red=material("M_ColaBouchon")
rgb(red,(.30,.008,.014),"MP_BASE_COLOR",0); constant(red,.30,"MP_ROUGHNESS",130)
finish(red)
liquid=material("M_ColaLiquide")
fresnel=M.create_material_expression(liquid,u.MaterialExpressionFresnel,-800,130)
fresnel.set_editor_property("exponent",4.)
lerp=M.create_material_expression(liquid,u.MaterialExpressionLinearInterpolate,-180,0)
for pos, col, inp in ((-10,(.012,.0030,.00120),"A"),(90,(.075,.023,.005),"B")):
    n=M.create_material_expression(liquid,u.MaterialExpressionConstant3Vector,-550,pos)
    n.set_editor_property("constant",u.LinearColor(*col,1.))
    M.connect_material_expressions(n,"",lerp,inp)
M.connect_material_expressions(fresnel,"",lerp,"Alpha")
M.connect_material_property(lerp,"",u.MaterialProperty.MP_BASE_COLOR)
constant(liquid,.14,"MP_ROUGHNESS",230); constant(liquid,.48,"MP_SPECULAR",360)
finish(liquid)
pet=material("M_ColaPET")
pet.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)
pet.set_editor_property("translucency_lighting_mode",u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
rgb(pet,(.83,.87,.91),"MP_BASE_COLOR",0)
constant(pet,.13,"MP_ROUGHNESS",115); constant(pet,.54,"MP_SPECULAR",225)
f=M.create_material_expression(pet,u.MaterialExpressionFresnel,-700,400)
f.set_editor_property("base_reflect_fraction",.08)
f.set_editor_property("exponent",3.3)
v=M.create_material_expression(pet,u.MaterialExpressionLinearInterpolate,-320,400)
v.set_editor_property("const_a",.045);v.set_editor_property("const_b",.36)
M.connect_material_expressions(f,"",v,"Alpha");M.connect_material_property(v,"",u.MaterialProperty.MP_OPACITY)
finish(pet)

def mesh(folder, filename, name, resolve):
    opts=u.FbxImportUI()
    for k,v in dict(automated_import_should_detect_type=False, mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
                    import_mesh=True, import_as_skeletal=False, import_materials=False, import_textures=False).items():
        opts.set_editor_property(k,v)
    d=opts.static_mesh_import_data
    for k,v in dict(combine_meshes=True,transform_vertex_to_absolute=True,auto_generate_collision=False,
                    generate_lightmap_u_vs=False, import_uniform_scale=1.).items():
        d.set_editor_property(k,v)
    o=task(SRC/folder/(filename+".fbx"),name,opts)
    slots=o.get_editor_property("static_materials")
    slotnames=[str(s.get_editor_property("imported_material_slot_name")) for s in slots]
    for i,s in enumerate(slotnames):
        o.set_material(i,resolve(s,i,len(slots)))
    A.save_loaded_asset(o,only_if_is_dirty=False)
    bounds=o.get_bounds()
    print("ME_MESH",name,slotnames,"origin",bounds.origin,"extent",bounds.box_extent)
    return o

def cereal_slots(n,i,count):
    assert count==2,(n,i,count)
    return fiber if "tranche" in n.lower() or (i==1 and "carton" not in n.lower()) else cereal

def cola_slots(n,i,count):
    assert count==4,(n,i,count)
    n=n.lower()
    for key,mat in (("pet",pet),("liquide",liquid),("film",label),("bouchon",red)):
        if key in n:return mat
    raise RuntimeError(f"Unexpected cola slot {n}")

for k,v in (("Corps","Base"),("Avant","Rabat_Avant"),("Arriere","Rabat_Arriere"),("Gauche","Rabat_Gauche"),("Droite","Rabat_Droite")):
    mesh("Carton","SM_ME_Carton_"+k,"SM_Carton_"+v,lambda n,i,c: carton)
mesh("Cereales","SM_ME_Cereales","SM_ME_Cereales",cereal_slots)
mesh("Cola","SM_ME_Cola_50cl","SM_ME_Cola",cola_slots)
print("ME_REASSORT_IMPORT_OK")

