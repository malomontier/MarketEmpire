
"""Make the three water and tea bottles from the game's 50 cl mesh without changing Cola."""
from pathlib import Path
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC = PROJECT / "ArtDirection/SourceAssets/Reassort/EauxThe"
DST = "/Game/MarketEmpire/Art/Reassort"
A, M, T = u.EditorAssetLibrary, u.MaterialEditingLibrary, u.AssetToolsHelpers.get_asset_tools()
P = u.MaterialProperty

def require(value, message):
    if not value:
        raise RuntimeError(message)
    return value

def put_tex(flavour):
    name = f"T_ME_{flavour}_BaseColor"
    t = u.AssetImportTask()
    for k,v in dict(filename=str(SRC / f"ME_{flavour}_BaseColor.png"), destination_path=DST,
                    destination_name=name, automated=True, replace_existing=True, save=True).items():
        t.set_editor_property(k,v)
    T.import_asset_tasks([t])
    return require(A.load_asset(f"{DST}/{name}"), name)

def material(name):
    path=f"{DST}/{name}"
    m=A.load_asset(path) if A.does_asset_exist(path) else T.create_asset(name,DST,u.Material,u.MaterialFactoryNew())
    M.delete_all_material_expressions(m)
    return m

def prop(mat, val, target, row):
    if isinstance(val,tuple):
        n=M.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-470,row)
        n.set_editor_property("constant",u.LinearColor(*val,1.))
    else:
        n=M.create_material_expression(mat,u.MaterialExpressionConstant,-470,row)
        n.set_editor_property("r",val)
    require(M.connect_material_property(n,"",getattr(P,target)),target)

def finish(mat):
    M.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    M.recompile_material(mat)
    require(A.save_loaded_asset(mat,only_if_is_dirty=False),str(mat))

def label(flavour,tex):
    m=material(f"M_{flavour}Etiquette")
    n=M.create_material_expression(m,u.MaterialExpressionTextureSample,-510,0)
    n.set_editor_property("texture",tex)
    n.set_editor_property("sampler_type",u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    require(M.connect_material_property(n,"",P.MP_BASE_COLOR),"label base")
    rough=M.create_material_expression(m,u.MaterialExpressionTextureSample,-510,220)
    rough.set_editor_property("texture",require(A.load_asset(f"{DST}/T_ME_Cola_Roughness"),"roughness"))
    rough.set_editor_property("sampler_type",u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    require(M.connect_material_property(rough,"R",P.MP_ROUGHNESS),"label roughness")
    prop(m,.34,"MP_SPECULAR",410)
    finish(m)
    return m

PET=require(A.load_asset(f"{DST}/M_SodaPET"),"shared PET material")

def create(flavour, cap_color, liquid_color, opacity):
    cap=material(f"M_{flavour}Bouchon")
    prop(cap,cap_color,"MP_BASE_COLOR",0); prop(cap,.30,"MP_ROUGHNESS",120)
    finish(cap)
    liquid=material(f"M_{flavour}Liquide")
    liquid.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)
    liquid.set_editor_property("translucency_lighting_mode",u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    prop(liquid,liquid_color,"MP_BASE_COLOR",0); prop(liquid,.11,"MP_ROUGHNESS",125)
    prop(liquid,opacity,"MP_OPACITY",250); prop(liquid,.48,"MP_SPECULAR",375)
    finish(liquid)
    paper=label(flavour,put_tex(flavour))
    source=require(A.load_asset(f"{DST}/SM_ME_Cola"),"existing 50 cl bottle")
    output=f"{DST}/SM_ME_{flavour}"
    mesh=require(A.load_asset(output) if A.does_asset_exist(output) else A.duplicate_asset(f"{DST}/SM_ME_Cola",output),output)
    slots=mesh.get_editor_property("static_materials")
    assert len(slots)==4
    expected={"pet":PET,"liquide":liquid,"film":paper,"bouchon":cap}
    assigned=set()
    for i,slot in enumerate(slots):
        name=str(slot.get_editor_property("imported_material_slot_name")).lower()
        match=next((k for k in expected if k in name),None)
        require(match,f"unknown section {i}: {name}")
        mesh.set_material(i,expected[match])
        assigned.add(match)
    assert assigned==set(expected)
    assert mesh.get_bounds().box_extent==source.get_bounds().box_extent
    require(A.save_loaded_asset(mesh,only_if_is_dirty=False),output)
    u.log(f"MARKET_SODA_OK {mesh.get_name()} sections={len(slots)} bounds={mesh.get_bounds().box_extent} texture={paper.get_name()}")

create("EauSource",(.010,.195,.51),(.50,.57,.60),.115)
create("ThePeche",(.88,.47,.02),(.26,.071,.008),.79)
create("EauMinerale",(.015,.13,.076),(.53,.58,.56),.115)
