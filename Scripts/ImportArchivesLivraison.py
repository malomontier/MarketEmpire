from pathlib import Path
import math
import sys
import unreal as u
A,M,T=u.EditorAssetLibrary,u.MaterialEditingLibrary,u.AssetToolsHelpers.get_asset_tools()
P=u.MaterialProperty
ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0,str(ROOT/'Scripts'))
from PackFilmPrints import existing_optics_film, textures as film_textures
SRC=ROOT/'ArtDirection/SourceAssets/Reassort/Livraison20261201'
DST='/Game/MarketEmpire/Art/Reassort'
def req(o,n):
    if not o: raise RuntimeError(n)
    return o
def old(name): return req(A.load_asset(DST+'/'+name),name)
def put(path,name,mesh=False,rotate=True):
    if A.does_asset_exist(DST+'/'+name): return old(name)
    t=u.AssetImportTask()
    for k,v in dict(filename=str(SRC/path),destination_path=DST,destination_name=name,automated=True,replace_existing=False,save=False).items(): t.set_editor_property(k,v)
    if mesh:
        o=u.FbxImportUI()
        for k,v in dict(import_mesh=True,import_materials=False,import_textures=False).items(): o.set_editor_property(k,v)
        for k,v in dict(combine_meshes=True,auto_generate_collision=False,generate_lightmap_u_vs=False,import_uniform_scale=1.,import_rotation=u.Rotator(yaw=90. if rotate else 0.)).items(): o.static_mesh_import_data.set_editor_property(k,v)
        t.set_editor_property('factory',u.FbxFactory())
        t.set_editor_property('options',o)
    T.import_asset_tasks([t])
    return req(next((x for x in t.get_objects() if isinstance(x,u.StaticMesh if mesh else u.Texture2D)),None),name)
def save(x): req(A.save_loaded_asset(x,only_if_is_dirty=False),x.get_name())
def mat(name,tex=None,opacity=None,color=None,rough=.44):
    f=DST+'/'+name
    m=old(name) if A.does_asset_exist(f) else T.create_asset(name,DST,u.Material,u.MaterialFactoryNew())
    M.delete_all_material_expressions(m)
    if opacity:
        m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property('two_sided',True)
        m.set_editor_property('translucency_lighting_mode',u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    if tex:
        n=M.create_material_expression(m,u.MaterialExpressionTextureSample,-510,0)
        n.set_editor_property('texture',tex)
        req(M.connect_material_property(n,'RGB',P.MP_BASE_COLOR),'color')
    elif color:
        n=M.create_material_expression(m,u.MaterialExpressionConstant3Vector,-450,0)
        n.set_editor_property('constant',u.LinearColor(*color,1.))
        req(M.connect_material_property(n,'',P.MP_BASE_COLOR),'solid')
    if opacity:
        n=M.create_material_expression(m,u.MaterialExpressionTextureSample,-510,150)
        n.set_editor_property('texture',opacity)
        n.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        req(M.connect_material_property(n,'R',P.MP_OPACITY),'opacity')
    n=M.create_material_expression(m,u.MaterialExpressionConstant,-390,310)
    n.set_editor_property('r',rough)
    req(M.connect_material_property(n,'',P.MP_ROUGHNESS),'roughness')
    M.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    M.recompile_material(m); save(m); return m
def tex(path,id,mask=False):
    a=put(path,id)
    if mask:
        a.set_editor_property('srgb',False)
        a.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
    save(a);return a
def fit(path,name,materials,height):
    mesh=put(path,name,True)
    b=mesh.get_bounds()
    assert math.isclose(b.box_extent.z*2,height,abs_tol=.16) and abs(b.box_extent.z-b.origin.z)<.16,(name,b)
    keys=[str(s.get_editor_property('imported_material_slot_name')).lower() for s in mesh.get_editor_property('static_materials')]
    assert len(keys)==len(materials) and set(keys)==set(materials),(name,keys)
    for i,k in enumerate(keys):mesh.set_material(i,materials[k])
    save(mesh)
    u.log('MARKET_REFRESH_ASSET_OK '+name+' '+str(b.box_extent*2)+' '+str(keys))
pet=old('M_EauSourceV2_PET')
water=old('M_EauMineraleLiquide')
mineral_label=None
for folder,stem,alias,cap,liquid,plastic in (
    ('Sodas','Soda_Cola','Cola','M_ColaBouchon','M_ColaLiquide','M_ColaPET'),
    ('Sodas','Soda_Orange','Orange','M_OrangeBouchon','M_OrangeLiquide','M_SodaPET'),
    ('Sodas','Soda_CitronVert','CitronVert','M_CitronVertBouchon','M_CitronVertLiquide','M_SodaPET'),
    ('Sodas','TheGlace_Peche','ThePeche','M_ThePecheBouchon','M_ThePecheLiquide','M_SodaPET'),
    ('Minerale','EauMinerale','EauMinerale','M_EauMineraleBouchon','M_EauMineraleLiquide','M_EauSourceV2_PET')):
    print_mat=mat('M_Archive_'+alias+'_Etiquette',tex(folder+'/T_'+stem+'_50cl_BaseColor.png','T_Archive_'+alias+'_Imprime'))
    fit(folder+'/SM_'+stem+'_50cl.obj','SM_ME_'+alias+'_Archive',
        dict(m_bottle_pet=old(plastic),m_label=print_mat,m_cap=old(cap),m_liquid=old(liquid)),20.5)
    if alias=='EauMinerale': mineral_label=print_mat
film=mat('M_Archive_MineralePack_Film',*film_textures('EauMineralePack6',True),rough=.33)
fit('Minerale/SM_Pack6_EauMinerale_50cl.obj','SM_ME_EauMineralePack6',dict(m_bottle_pet=pet,m_cap_green=old('M_EauMineraleBouchon'),
    m_label=mineral_label,m_water=water,m_shrinkwrap_film=existing_optics_film('EauMineralePack6',film),m_carryhandle=mat('M_Archive_MineralePack_Poignee',color=(.018,.17,.08))),22.965)
kraft=mat('M_Archive_Carton_Kraft',tex('Carton/T_Carton_Livraison_BaseColor.png','T_Archive_Carton_Kraft'),rough=.78)
label=mat('M_Archive_Carton_Imprime',tex('Carton/T_Carton_ShippingLabel_BaseColor.png','T_Archive_Carton_Imprime'),rough=.65)
tape=mat('M_Archive_Carton_Ruban',color=(.36,.18,.065),rough=.43)
fit('Carton/SM_Carton_Livraison.obj','SM_ME_CartonLivraison_Archive',
    dict(m_cardboard_kraft=kraft,m_shippinglabel=label,m_packingtape=tape),32.04)
u.log('MARKET_REFRESH_IMPORT_COMPLETE')
