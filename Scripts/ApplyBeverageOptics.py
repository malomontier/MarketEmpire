from pathlib import Path
import math
import unreal as u

A = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
T = u.AssetToolsHelpers.get_asset_tools()
P = u.MaterialProperty
ROOT = '/Game/MarketEmpire/Art/Reassort/'
MAP = '/Game/MarketEmpire/Maps/StoreV02'

def check(value, label):
    if not value:
        raise RuntimeError(label)
    return value

def load(name):
    return check(A.load_asset(ROOT + name), name)

def create(name, cls, factory):
    return load(name) if A.does_asset_exist(ROOT + name) else check(T.create_asset(name, ROOT.rstrip('/'), cls, factory()), name)

def save(obj):
    check(A.save_loaded_asset(obj, only_if_is_dirty=False), 'save ' + obj.get_name())

def link(node, output, matprop):
    check(M.connect_material_property(node, output, getattr(P, 'MP_' + matprop)), matprop)

def scalar(mat, key, val, prop, y):
    cls = u.MaterialExpressionScalarParameter if key else u.MaterialExpressionConstant
    n = M.create_material_expression(mat, cls, -440, y)
    if key:
        n.set_editor_property('parameter_name', key)
    n.set_editor_property('default_value' if key else 'r', val)
    link(n, '', prop)
    return n

def tint(mat, val):
    n = M.create_material_expression(mat, u.MaterialExpressionVectorParameter, -480, -350)
    n.set_editor_property('parameter_name', 'Tint')
    n.set_editor_property('default_value', val)
    link(n, 'RGB', 'BASE_COLOR')

def translucency(mat):
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('two_sided', False)
    mat.set_editor_property('translucency_lighting_mode', u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    mat.set_editor_property('refraction_method', u.RefractionMode.RM_INDEX_OF_REFRACTION)
    mat.set_editor_property('allow_front_layer_translucency', True)

def finish(mat):
    M.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
    M.recompile_material(mat)
    save(mat)

def linear(rgb):
    return u.MathLibrary.conv_color_to_linear_color(u.Color(*rgb, 255))

def master(name, color, rough, metallic, spec, alpha):
    mat = create(name, u.Material, u.MaterialFactoryNew)
    M.delete_all_material_expressions(mat)
    translucency(mat)
    tint(mat, color)
    if name == 'M_Liquide_Master' or name.startswith('M_ME_Liquide_'):
        mat.set_editor_property('allow_front_layer_translucency', False)
    scalar(mat, 'Roughness', rough, 'ROUGHNESS', -130)
    scalar(mat, 'Metallic', metallic, 'METALLIC', 0)
    scalar(mat, 'Specular', spec, 'SPECULAR', 130)
    op = scalar(mat, 'Opacity', alpha, 'OPACITY', 260)
    if name == 'M_Plastique_Transparent':
        fresnel = M.create_material_expression(mat, u.MaterialExpressionFresnel, -670, 440)
        fresnel.set_editor_property('exponent', 4.)
        fresnel.set_editor_property('base_reflect_fraction', 0.)
        gain = M.create_material_expression(mat, u.MaterialExpressionLinearInterpolate, -200, 300)
        gain.set_editor_property('const_b', .37)
        check(M.connect_material_expressions(op, '', gain, 'A'), 'PET base')
        check(M.connect_material_expressions(fresnel, '', gain, 'Alpha'), 'PET fresnel')
        link(gain, '', 'OPACITY')
    # Nested transparent sections share one mesh, so scene-color refraction here
    # replaces the already composited liquid. Keep the PET reflection, not the warp.
    mat.set_editor_property('refraction_method', u.RefractionMode.RM_NONE)
    finish(mat)
    return mat

def instance(name, parent, tint_rgb, alpha):
    obj = create(name, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew)
    M.set_material_instance_parent(obj, parent)
    M.update_material_instance(obj)
    rgb = linear(tint_rgb)
    M.set_material_instance_vector_parameter_value(obj, 'Tint', rgb)
    M.set_material_instance_scalar_parameter_value(obj, 'Opacity', alpha)
    actual = M.get_material_instance_vector_parameter_value(obj, 'Tint')
    current_alpha = M.get_material_instance_scalar_parameter_value(obj, 'Opacity')
    if max(abs(x-y) for x,y in zip((rgb.r,rgb.g,rgb.b),(actual.r,actual.g,actual.b))) > .002 or abs(current_alpha-alpha) > .002:
        return master('M_ME_Liquide_' + name.removeprefix('MI_ME_Liquide_'), rgb, .02, 0., .38, alpha)
    M.update_material_instance(obj)
    save(obj)
    return obj

def film_master(source, mask, name='M_ShrinkWrap_Master_ME'):
    mat = create(name, u.Material, u.MaterialFactoryNew)
    M.delete_all_material_expressions(mat)
    translucency(mat)
    mat.set_editor_property('two_sided', True)
    for key, base, mode, channel, prop, y in (
            ('Print', source, u.MaterialSamplerType.SAMPLERTYPE_COLOR, 'RGB', 'BASE_COLOR', -200),
            ('Mask', mask, u.MaterialSamplerType.SAMPLERTYPE_MASKS, 'R', 'OPACITY', 0)):
        node = M.create_material_expression(mat, u.MaterialExpressionTextureSampleParameter2D, -700, y)
        node.set_editor_property('parameter_name', key)
        node.set_editor_property('texture', base)
        node.set_editor_property('sampler_type', mode)
        link(node, channel, prop)
    scalar(mat, None, .10, 'ROUGHNESS', 160)
    scalar(mat, None, .55, 'SPECULAR', 240)
    # The outer wrap is a third transparent layer: no second screen warp.
    mat.set_editor_property('refraction_method', u.RefractionMode.RM_NONE)
    finish(mat)
    return mat

def film_instance(name, parent, source, mask):
    obj = create(name, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew)
    M.set_material_instance_parent(obj, parent)
    M.update_material_instance(obj)
    M.set_material_instance_texture_parameter_value(obj, 'Print', source)
    M.set_material_instance_texture_parameter_value(obj, 'Mask', mask)
    if M.get_material_instance_texture_parameter_value(obj, 'Print') != source or M.get_material_instance_texture_parameter_value(obj, 'Mask') != mask:
        return film_master(source, mask, 'M_ME_Film_' + name.removeprefix('MI_ME_Film_'))
    M.update_material_instance(obj)
    save(obj)
    return obj

BOTTLES = {
    'Cola_Archive': ((38, 9, 3), .82),
    'Orange_Archive': ((245, 124, 0), .60),
    'CitronVert_Archive': ((213, 235, 159), .20),
    'ThePeche_Archive': ((140, 59, 12), .55),
    'EauMinerale_Archive': ((230, 245, 255), .15),
    'EauSourceV2': ((230, 245, 255), .15),
}
PACKS = {
    'EauMineralePack6': ('T_Archive_MineralePack_Film', 'T_Archive_MineralePack_Opacity', 'EauMinerale_Archive'),
    'EauSourcePack6': ('T_ME_EauSourcePack_Film', 'T_ME_EauSourcePack_Opacity', 'EauSourceV2'),
}
experimental_pet = master('M_Plastique_Transparent', u.LinearColor(.94,.97,1.,1.), .085, 0., .62, .05)
liquid = master('M_Liquide_Master', linear((230,245,255)), .12, 0., .40, .15)
film = film_master(load(PACKS['EauMineralePack6'][0]), load(PACKS['EauMineralePack6'][1]))
instances = {k:instance('MI_ME_Liquide_' + k, liquid, rgb, alpha) for k,(rgb,alpha) in BOTTLES.items()}


ACTIVE = {
    'Cola_Archive': ('M_ColaPET', 'M_ColaLiquide'),
    'Orange_Archive': ('M_SodaPET', 'M_OrangeLiquide'),
    'CitronVert_Archive': ('M_SodaPET', 'M_CitronVertLiquide'),
    'ThePeche_Archive': ('M_SodaPET', 'M_ThePecheLiquide'),
    'EauMinerale_Archive': ('M_EauSourceV2_PET', 'M_EauMineraleLiquide'),
    'EauSourceV2': ('M_EauSourceV2_PET', 'M_EauSourceLiquide'),
    'EauSourcePack6': ('M_EauSourceV2_PET', 'M_EauSourceLiquide'),
    'EauMineralePack6': ('M_EauSourceV2_PET', 'M_EauMineraleLiquide'),
}
for name in set(n for pair in ACTIVE.values() for n in pair):
    asset = load(name)
    asset.set_editor_property('allow_front_layer_translucency', False)
    finish(asset)

edited = set()
def opaque(mat, roughness, metallic=0.):
    if mat.get_path_name() in edited:
        return
    check(isinstance(mat,u.Material), mat.get_name())
    for name,val,y in (('ROUGHNESS',roughness,560),('METALLIC',metallic,680)):
        pin=getattr(P,'MP_'+name)
        n=M.get_material_property_input_node(mat,pin)
        if isinstance(n,u.MaterialExpressionConstant):
            n.set_editor_property('r',val)
        else:
            scalar(mat,None,val,name,y)
    finish(mat)
    edited.add(mat.get_path_name())

for key in list(BOTTLES) + list(PACKS) + ['CartonLivraison_Archive']:
    mesh = load('SM_ME_' + key)
    slots = mesh.get_editor_property('static_materials')
    seen = set()
    for i, slot in enumerate(slots):
        name = str(slot.get_editor_property('imported_material_slot_name')).lower()
        assigned = slot.get_editor_property('material_interface')
        seen.add(name)
        if name == 'm_bottle_pet':
            mesh.set_material(i, load(ACTIVE[key][0]))
        elif name in ('m_water', 'm_liquid'):
            mesh.set_material(i, load(ACTIVE[key][1]))
        elif name == 'm_shrinkwrap_film':
            a,b,_ = PACKS[key]
            tex, mask = load(a), load(b)
            check(not mask.get_editor_property('srgb'), b + ' linear')
            mesh.set_material(i, load('M_EauSourcePack_Film' if key == 'EauSourcePack6' else 'M_Archive_MineralePack_Film'))
        elif name in ('m_label', 'm_shippinglabel'):
            opaque(assigned, .22)
        elif name.startswith('m_cap'):
            opaque(assigned, .35)
        elif name == 'm_cardboard_kraft':
            opaque(assigned, .85)
    if key in BOTTLES or key in PACKS:
        check('m_bottle_pet' in seen and bool(seen & {'m_water','m_liquid'}) and 'm_label' in seen, key + ' slots')
    save(mesh)
    u.log('ME_LOOK_ASSET_OK ' + key + ' ' + str(sorted(seen)))

for key in ('M_EauSourcePack_Film','M_Archive_MineralePack_Film'):
    layer = load(key)
    layer.set_editor_property('allow_front_layer_translucency', False)
    n=M.get_material_property_input_node(layer,P.MP_ROUGHNESS)
    if isinstance(n,u.MaterialExpressionConstant):
        n.set_editor_property('r',.16)
    else:
        scalar(layer,None,.16,'ROUGHNESS',560)
    finish(layer)

vitrage = load('M_PilotVitrage')
translucency(vitrage)
scalar(vitrage, None, 1.01, 'REFRACTION', 620)
finish(vitrage)
opaque(load('M_PilotAlu'), .32, .85)

level = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
check(level.load_level(MAP), MAP)
volumes = [a for a in actors.get_all_level_actors() if isinstance(a, u.PostProcessVolume) and a.get_editor_property('unbound')]
check(len(volumes) == 1, 'Expected one active exposure volume, got ' + str(len(volumes)))
settings = volumes[0].get_editor_property('settings')
for prop, val in (('lumen_front_layer_translucency_reflections', True), ('lumen_reflection_quality', 2.)):
    settings.set_editor_property('override_' + prop, True)
    settings.set_editor_property(prop, val)
volumes[0].set_editor_property('settings', settings)
all_actors = actors.get_all_level_actors()
panels = [a.get_component_by_class(u.RectLightComponent) for a in all_actors if isinstance(a,u.RectLight)]
sky = [a.get_component_by_class(u.SkyLightComponent) for a in all_actors if isinstance(a,u.SkyLight)]
check(len(panels) >= 2 and any(c.get_editor_property('real_time_capture') for c in sky), 'existing lighting rig')
u.log('ME_LOOK_LIGHT_RIG ' + str([(p.get_editor_property('source_width'),p.get_editor_property('source_height')) for p in panels]))
check(level.save_current_level(), MAP + ' save')
u.log('ME_LOOK_APPLIED')

