"""Relevé et application des matériaux du réassort dans l'éditeur UE 5.8."""
import json
import math
import os
from pathlib import Path
import sys

import unreal as u


PROJECT_SCRIPTS = str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'Scripts')
if PROJECT_SCRIPTS not in sys.path:
    sys.path.insert(0, PROJECT_SCRIPTS)


ART = '/Game/MarketEmpire/Art/Reassort/'
PRINTS = {
    'EauSourceV2': 'T_ME_EauSourceV2_Label',
    'Cola_Archive': 'T_Archive_Cola_Imprime',
    'Orange_Archive': 'T_Archive_Orange_Imprime',
    'CitronVert_Archive': 'T_Archive_CitronVert_Imprime',
    'ThePeche_Archive': 'T_Archive_ThePeche_Imprime',
    'EauMinerale_Archive': 'T_Archive_EauMinerale_Imprime',
    'EauSourcePack6': 'T_ME_EauSourcePack_BottleLabel',
    'EauMineralePack6': 'T_Archive_EauMinerale_Imprime',
}
FILMS = {
    'EauSourcePack6': ('T_ME_EauSourcePack_Film', 'T_ME_EauSourcePack_Opacity'),
    'EauMineralePack6': ('T_Archive_MineralePack_Film', 'T_Archive_MineralePack_Opacity'),
}
SURFACES = {
    # Teinte sRGB, rugosité, spéculaire, opacité de face et à angle rasant.
    'PET': ('F0F7FF', .27, .38, .045, .18),
    'Eau': ('E6F5FF', .24, .24, .025, .065),
    'Cola': ('260903', .30, .25, .80, .88),
    'Orange': ('F57C00', .30, .25, .59, .69),
    'CitronVert': ('EBF7EE', .25, .24, .065, .13),
    'ThePeche': ('8C3B0C', .30, .25, .53, .65),
    'PoigneeSource': ('1F85E0', .25, .38, .80, .80),
    'PoigneeMinerale': ('176B3D', .25, .38, .80, .80),
}
LIQUID = {
    'EauSourceV2': 'Eau', 'EauMinerale_Archive': 'Eau', 'EauSourcePack6': 'Eau',
    'EauMineralePack6': 'Eau', 'Cola_Archive': 'Cola', 'Orange_Archive': 'Orange',
    'CitronVert_Archive': 'CitronVert', 'ThePeche_Archive': 'ThePeche',
}
HANDLE = {'EauSourcePack6': 'PoigneeSource', 'EauMineralePack6': 'PoigneeMinerale'}
PARAMS = {'Tint': 'BASE_COLOR', 'Roughness': 'ROUGHNESS', 'Specular': 'SPECULAR'}
FILM_POWER = 2.8
FILM_ROUGHNESS = .29
FILM_SPECULAR = .32
SOLID_MASTER = 'M_ME_Optique_Surface'
FILM_MASTER = 'M_ME_Optique_Film'
PROPERTIES = ('BASE_COLOR', 'ROUGHNESS', 'SPECULAR', 'OPACITY', 'REFRACTION', 'METALLIC')
M = u.MaterialEditingLibrary
A = u.EditorAssetLibrary


def load(name):
    obj = A.load_asset(ART + name)
    if obj is None:
        raise RuntimeError(ART + name)
    return obj


def slots(mesh):
    return [(str(s.get_editor_property('imported_material_slot_name')).lower(),
             s.get_editor_property('material_interface'))
            for s in mesh.get_editor_property('static_materials')]


def input_node(mat, prop):
    return M.get_material_property_input_node(mat, getattr(u.MaterialProperty, 'MP_' + prop))


def capture_node(node):
    if node is None:
        return None
    if isinstance(node, u.MaterialExpressionConstant):
        return round(node.get_editor_property('r'), 5)
    if isinstance(node, u.MaterialExpressionConstant3Vector):
        c = node.get_editor_property('constant')
        return [round(x, 5) for x in (c.r, c.g, c.b)]
    if isinstance(node, u.MaterialExpressionTextureSample):
        texture = node.get_editor_property('texture')
        return texture.get_name() if texture else None
    return node.get_class().get_name()


def audit():
    materials = {}
    for key in list(PRINTS) + ['CartonLivraison_Archive', 'Benne_Cartons']:
        name = 'SM_' + ('ME_' if key != 'Benne_Cartons' else '') + key
        assignments = {}
        for slot, mat in slots(load(name)):
            assignments[slot] = mat.get_name()
            materials[mat.get_name()] = mat
        u.log('MARKET_PBR_SLOTS ' + name + ' ' + json.dumps(assignments, sort_keys=True))
    materials['M_PilotVitrage'] = load('M_PilotVitrage')
    if A.does_asset_exist(ART + 'MI_ME_Optique_VitreFrigo'):
        materials['MI_ME_Optique_VitreFrigo'] = load('MI_ME_Optique_VitreFrigo')
    for name, assigned in sorted(materials.items()):
        mat = assigned.get_base_material()
        data = {prop: capture_node(input_node(mat, prop)) for prop in PROPERTIES}
        data.update(base=mat.get_name(), blend=str(mat.get_editor_property('blend_mode')),
                    mode=str(mat.get_editor_property('translucency_lighting_mode')),
                    refraction=str(mat.get_editor_property('refraction_method')))
        if isinstance(assigned, u.MaterialInstanceConstant):
            for prop in ('scalar_parameter_values', 'vector_parameter_values', 'texture_parameter_values'):
                data[prop] = str(assigned.get_editor_property(prop))
        u.log('MARKET_PBR_INPUTS ' + name + ' ' + json.dumps(data, sort_keys=True))
    for _, mask in FILMS.values():
        u.log('MARKET_PBR_MASK ' + mask + ' srgb=' + str(load(mask).get_editor_property('srgb')))
    u.log('MARKET_PBR_AUDIT_OK')


def check(condition, message):
    if not condition:
        raise RuntimeError(message)


def save(obj):
    check(A.save_loaded_asset(obj, only_if_is_dirty=False), 'Save ' + obj.get_path_name())


def make(name, cls, factory):
    if A.does_asset_exist(ART + name):
        obj = load(name)
    else:
        obj = u.AssetToolsHelpers.get_asset_tools().create_asset(name, ART.rstrip('/'), cls, factory())
    check(isinstance(obj, cls), name)
    return obj


def linear(rgb):
    r, g, b = bytes.fromhex(rgb)
    return u.MathLibrary.conv_color_to_linear_color(u.Color(r=r, g=g, b=b, a=255))


def verify_rgb(color, expected_hex, name):
    channels = [v / 255. for v in bytes.fromhex(expected_hex)]
    expected = [v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4 for v in channels]
    actual = (color.r, color.g, color.b)
    check(all(abs(a - b) < .0001 for a, b in zip(actual, expected)),
          f'{name} attendu sRGB #{expected_hex}, reçu RGB linéaire {actual}')
    u.log(f'MARKET_PBR_COLOR {name} srgb=#{expected_hex} linear={actual}')


def values(spec):
    color, roughness, specular, opacity, grazing = spec
    return dict(Tint=linear(color), Roughness=roughness, Specular=specular,
                Opacity=opacity, GrazingOpacity=grazing)


def link(mat, node, prop, output=''):
    pin = getattr(u.MaterialProperty, 'MP_' + prop)
    check(M.connect_material_property(node, output, pin), mat.get_name() + '.' + prop)


def translucent(mat):
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('translucency_lighting_mode', u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    mat.set_editor_property('refraction_method', u.RefractionMode.RM_NONE)
    mat.set_editor_property('two_sided', False)
    mat.set_editor_property('screen_space_reflections', False)
    mat.set_editor_property('allow_front_layer_translucency', False)


def compile_and_save(mat):
    M.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
    M.recompile_material(mat)
    save(mat)


def connect(node, output, target, pin):
    check(M.connect_material_expressions(node, output, target, pin), str(pin))


def surface_graph(mat):
    M.delete_all_material_expressions(mat)
    translucent(mat)
    coverage = M.create_material_expression(mat, u.MaterialExpressionLinearInterpolate, -200, 520)
    edge = M.create_material_expression(mat, u.MaterialExpressionFresnel, -620, 760)
    edge.set_editor_property('exponent', 3.)
    edge.set_editor_property('base_reflect_fraction', 0.)
    connect(edge, '', coverage, 'Alpha')
    link(mat, coverage, 'OPACITY')
    for row, (name, value) in enumerate(values(SURFACES['PET']).items()):
        cls = u.MaterialExpressionVectorParameter if name == 'Tint' else u.MaterialExpressionScalarParameter
        expr = M.create_material_expression(mat, cls, -620, row * 150)
        expr.set_editor_property('parameter_name', name)
        expr.set_editor_property('default_value', value)
        if name in PARAMS:
            link(mat, expr, PARAMS[name], 'RGB' if name == 'Tint' else '')
        else:
            connect(expr, '', coverage, 'A' if name == 'Opacity' else 'B')
    compile_and_save(mat)


def uniform(mat, prop, value, row):
    vector = isinstance(value, u.LinearColor)
    cls = u.MaterialExpressionConstant3Vector if vector else u.MaterialExpressionConstant
    node = input_node(mat, prop)
    if not isinstance(node, cls):
        node = M.create_material_expression(mat, cls, -460, row * 140)
    node.set_editor_property('constant' if vector else 'r', value)
    link(mat, node, prop)


def film_graph(mat):
    M.delete_all_material_expressions(mat)
    translucent(mat)
    color_name, mask_name = FILMS['EauSourcePack6']
    for row, (key, tex, sampler, output, prop) in enumerate((
            ('Print', color_name, u.MaterialSamplerType.SAMPLERTYPE_COLOR, 'RGB', 'BASE_COLOR'),
            ('Mask', mask_name, u.MaterialSamplerType.SAMPLERTYPE_MASKS, 'R', 'OPACITY'))):
        expr = M.create_material_expression(mat, u.MaterialExpressionTextureSampleParameter2D, -500, row * 180)
        expr.set_editor_property('texture', load(tex))
        expr.set_editor_property('sampler_type', sampler)
        expr.set_editor_property('parameter_name', key)
        if key == 'Mask':
            coverage = M.create_material_expression(mat, u.MaterialExpressionPower, -225, 180)
            coverage.set_editor_property('const_exponent', FILM_POWER)
            connect(expr, output, coverage, 'Base')
            link(mat, coverage, prop)
        else:
            link(mat, expr, prop, output)
    uniform(mat, 'ROUGHNESS', FILM_ROUGHNESS, 3)
    uniform(mat, 'SPECULAR', FILM_SPECULAR, 4)
    compile_and_save(mat)


def match(actual, expected, what):
    if isinstance(expected, u.LinearColor):
        ok = isinstance(actual, u.LinearColor) and all(math.isclose(a, b, abs_tol=.0001)
              for a, b in zip((actual.r, actual.g, actual.b), (expected.r, expected.g, expected.b)))
    elif isinstance(expected, float):
        ok = isinstance(actual, (float, int)) and math.isclose(actual, expected, abs_tol=.0001)
    else:
        ok = actual == expected
    check(ok, f'{what}: {actual} / {expected}')


def instance_name(surface):
    return 'MI_ME_Optique_' + surface


def parameter_value(mi, name, expected):
    if isinstance(expected, u.Texture):
        return M.get_material_instance_texture_parameter_value(mi, name)
    if isinstance(expected, u.LinearColor):
        return M.get_material_instance_vector_parameter_value(mi, name)
    return M.get_material_instance_scalar_parameter_value(mi, name)


def graph_is_current(verify, obj):
    try:
        verify(obj)
        return True
    except RuntimeError as error:
        u.log(f'MARKET_OPTICS_UPDATE {obj.get_name()} {error}')
        return False


def instance(name, parent, overrides):
    mi = make(instance_name(name), u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew)
    changed = mi.get_editor_property('parent') != parent
    if changed:
        M.set_material_instance_parent(mi, parent)
    for param, val in overrides.items():
        try:
            match(parameter_value(mi, param, val), val, name + '.' + param)
            continue
        except RuntimeError:
            changed = True
        if isinstance(val, u.Texture):
            M.set_material_instance_texture_parameter_value(mi, param, val)
        elif isinstance(val, u.LinearColor):
            M.set_material_instance_vector_parameter_value(mi, param, val)
        else:
            M.set_material_instance_scalar_parameter_value(mi, param, val)
    if changed:
        M.update_material_instance(mi)
        save(mi)
    return mi


def check_source_assets():
    for key, texture in PRINTS.items():
        pairs = slots(load('SM_ME_' + key))
        expected = {'m_label', 'm_bottle_pet',
                    'm_water' if key in FILMS or key == 'EauSourceV2' else 'm_liquid',
                    ('m_cap_blue' if key in ('EauSourceV2', 'EauSourcePack6') else
                     'm_cap_green' if key == 'EauMineralePack6' else 'm_cap')}
        if key in FILMS:
            expected.update(('m_shrinkwrap_film', 'm_carryhandle'))
        match({name for name, _ in pairs}, expected, key)
        check(len(pairs) == len(expected), key + ' sections')
        label = dict(pairs)['m_label']
        node = input_node(label, 'BASE_COLOR')
        check(isinstance(node, u.MaterialExpressionTextureSample), key + ' étiquette')
        match(node.get_editor_property('texture'), load(texture), key + ' texture étiquette')
    for color, mask in FILMS.values():
        check(load(color).get_editor_property('srgb'), color)
        check(not load(mask).get_editor_property('srgb'), mask)
    load('M_PilotVitrage')


def apply():
    from FridgeOptics import apply as apply_glass
    check_source_assets()
    main = make(SOLID_MASTER, u.Material, u.MaterialFactoryNew)
    if not graph_is_current(verify_surface_graph, main):
        surface_graph(main)
    surfaces = {name: instance(name, main, values(spec)) for name, spec in SURFACES.items()}
    wrap = make(FILM_MASTER, u.Material, u.MaterialFactoryNew)
    if not graph_is_current(verify_film_graph, wrap):
        film_graph(wrap)
    films = {key: instance('Film' + key, wrap, dict(Print=load(color), Mask=load(mask)))
             for key, (color, mask) in FILMS.items()}
    glass = load('M_PilotVitrage')
    pane = make(instance_name('VitreFrigo'), u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew)
    apply_glass(glass, pane)
    for sku in ('Cola', 'Orange', 'ThePeche'):
        mat = make('M_ME_LiquideRayon_' + sku, u.Material, u.MaterialFactoryNew)
        configure_shelf_liquid(mat, sku)

    for key in PRINTS:
        mesh = load('SM_ME_' + key)
        targets = {'m_bottle_pet': surfaces['PET'], 'm_water': surfaces[LIQUID[key]],
                   'm_liquid': surfaces[LIQUID[key]]}
        if key in FILMS:
            targets.update(m_shrinkwrap_film=films[key], m_carryhandle=surfaces[HANDLE[key]])
        changed = False
        for i, (name, assigned) in enumerate(slots(mesh)):
            if name in targets and assigned != targets[name]:
                mesh.set_material(i, targets[name])
                changed = True
        if changed:
            save(mesh)
    verify()
    u.log('MARKET_PBR_APPLIED')


def verify_mode(mat):
    match(mat.get_editor_property('blend_mode'), u.BlendMode.BLEND_TRANSLUCENT, mat.get_name())
    match(mat.get_editor_property('refraction_method'), u.RefractionMode.RM_NONE, mat.get_name())
    for prop in ('two_sided', 'allow_front_layer_translucency', 'screen_space_reflections'):
        check(not mat.get_editor_property(prop), mat.get_name() + '.' + prop)
    check(input_node(mat, 'REFRACTION') is None, mat.get_name() + ' déplacement écran')
    check(input_node(mat, 'NORMAL') is None, mat.get_name() + ' normales géométriques')
    match(mat.get_editor_property('translucency_lighting_mode'),
          u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING, mat.get_name())


def typed(node, cls, label):
    check(isinstance(node, cls), label)
    return node


def verify_surface_graph(mat):
    verify_mode(mat)
    nodes = {param: input_node(mat, prop) for param, prop in PARAMS.items()}
    mix = typed(input_node(mat, 'OPACITY'), u.MaterialExpressionLinearInterpolate, 'Fresnel du PET')
    a, b, edge = M.get_inputs_for_material_expression(mat, mix)
    nodes.update(Opacity=a, GrazingOpacity=b)
    typed(edge, u.MaterialExpressionFresnel, 'Incidence de la paroi')
    match(edge.get_editor_property('exponent'), 3., 'Fresnel')
    match(edge.get_editor_property('base_reflect_fraction'), 0., 'Fresnel de face')
    check(not any(M.get_inputs_for_material_expression(mat, edge)), 'Fresnel géométrique')
    for param, val in values(SURFACES['PET']).items():
        node = typed(nodes[param], u.MaterialExpressionVectorParameter if param == 'Tint'
                     else u.MaterialExpressionScalarParameter, param)
        match(str(node.get_editor_property('parameter_name')), param, param)
        match(node.get_editor_property('default_value'), val, param)


def film_mask_node(mat):
    coverage = typed(input_node(mat, 'OPACITY'), u.MaterialExpressionPower, 'Courbe d’opacité du film')
    mask, exponent = M.get_inputs_for_material_expression(mat, coverage)
    check(exponent is None, 'Exposant externe du film')
    match(coverage.get_editor_property('const_exponent'), FILM_POWER, 'Exposant du film')
    typed(mask, u.MaterialExpressionTextureSampleParameter2D, 'Masque optique du film')
    match(str(M.get_input_node_output_name_for_material_expression(coverage, mask)), 'R', 'Canal du masque')
    return mask


def verify_film_graph(mat):
    verify_mode(mat)
    paint = typed(input_node(mat, 'BASE_COLOR'), u.MaterialExpressionTextureSampleParameter2D, 'Imprimé du film')
    mask = film_mask_node(mat)
    for node, param, tex, sampler in (
            (paint, 'Print', FILMS['EauSourcePack6'][0], u.MaterialSamplerType.SAMPLERTYPE_COLOR),
            (mask, 'Mask', FILMS['EauSourcePack6'][1], u.MaterialSamplerType.SAMPLERTYPE_MASKS)):
        match(str(node.get_editor_property('parameter_name')), param, param)
        match(node.get_editor_property('texture'), load(tex), param)
        match(node.get_editor_property('const_coordinate'), 0, 'UV0 du film')
        match(node.get_editor_property('sampler_type'), sampler, param)
        check(not any(M.get_inputs_for_material_expression(mat, node)), param + ' UV0')
    match(capture_node(input_node(mat, 'ROUGHNESS')), FILM_ROUGHNESS, 'Rugosité du film')
    match(capture_node(input_node(mat, 'SPECULAR')), FILM_SPECULAR, 'Spéculaire du film')


def verify_shelf_liquid(mat, sku):
    tint, roughness, specular, _, _ = SURFACES[sku]
    match(mat.get_editor_property('blend_mode'), u.BlendMode.BLEND_OPAQUE, sku)
    node = typed(input_node(mat, 'BASE_COLOR'), u.MaterialExpressionConstant3Vector, sku)
    verify_rgb(node.get_editor_property('constant'), tint, sku)
    match(capture_node(input_node(mat, 'ROUGHNESS')), roughness, sku + ' rugosité')
    match(capture_node(input_node(mat, 'SPECULAR')), specular, sku + ' spéculaire')
    check(input_node(mat, 'REFRACTION') is None, sku)


def configure_shelf_liquid(mat, sku):
    if graph_is_current(lambda material: verify_shelf_liquid(material, sku), mat):
        return
    tint, roughness, specular, _, _ = SURFACES[sku]
    M.delete_all_material_expressions(mat)
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_OPAQUE)
    uniform(mat, 'BASE_COLOR', linear(tint), 0)
    uniform(mat, 'ROUGHNESS', roughness, 1)
    uniform(mat, 'SPECULAR', specular, 2)
    compile_and_save(mat)


def verify_instance(mi, surface):
    match(mi, load(instance_name(surface)), surface)
    mat = mi.get_base_material()
    match(mat, load(SOLID_MASTER), surface)
    for param, val in values(SURFACES[surface]).items():
        value = parameter_value(mi, param, val)
        if param == 'Tint':
            verify_rgb(value, SURFACES[surface][0], surface)
        else:
            match(value, val, surface + '.' + param)


def verify():
    from FridgeOptics import verify as verify_glass
    check_source_assets()
    verify_surface_graph(load(SOLID_MASTER))
    verify_film_graph(load(FILM_MASTER))
    for sku in ('Cola', 'Orange', 'ThePeche'):
        verify_shelf_liquid(load('M_ME_LiquideRayon_' + sku), sku)
    for key in PRINTS:
        assignments = dict(slots(load('SM_ME_' + key)))
        verify_instance(assignments['m_bottle_pet'], 'PET')
        liquid = assignments.get('m_liquid') or assignments['m_water']
        verify_instance(liquid, LIQUID[key])
        if key in FILMS:
            verify_instance(assignments['m_carryhandle'], HANDLE[key])
            film = assignments['m_shrinkwrap_film']
            match(film, load(instance_name('Film' + key)), key + ' film')
            mat = film.get_base_material()
            match(mat, load(FILM_MASTER), key + ' film master')
            for param, prop, tex in zip(('Print', 'Mask'), ('BASE_COLOR', 'OPACITY'), FILMS[key]):
                node = film_mask_node(mat) if param == 'Mask' else input_node(mat, prop)
                match(str(node.get_editor_property('parameter_name')), param, key)
                match(M.get_material_instance_texture_parameter_value(film, param), load(tex), key)
        u.log('MARKET_PBR_VERIFIED_PRODUCT ' + key)
    glass = load('M_PilotVitrage')
    pane = load(instance_name('VitreFrigo'))
    verify_glass(glass, pane)
    u.log('MARKET_PBR_VERIFIED glass=MI_ME_Optique_VitreFrigo products=8 films=2')


def correct_colors():
    apply()
    u.log('MARKET_PBR_COLORS_CORRECTED')


if __name__ == '__main__':
    action = os.environ.get('ME_OPTICS_ACTION', 'audit')
    if action == 'audit':
        audit()
    elif action == 'apply':
        apply()
    elif action == 'verify':
        verify()
    elif action == 'verify_shaders':
        from FridgeOptics import verify_shaders
        verify_shaders(load('M_PilotVitrage'), load(instance_name('VitreFrigo')))
    elif action == 'correct_colors':
        correct_colors()
    elif action in ('shelf', 'verify_shelf', 'repair_sources', 'verify_sources'):
        from ShelfOptics import build, repair_sources, verify_shelf
        if action == 'shelf':
            build()
        elif action == 'repair_sources':
            repair_sources()
        else:
            verify_shelf(check_sources=action == 'verify_sources')
    else:
        raise ValueError(action)
