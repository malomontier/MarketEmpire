"""Relevé et application des matériaux du réassort dans l'éditeur UE 5.8."""
import json
import math
import os
from pathlib import Path
import sys

import unreal as u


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
    # Teinte sRGB, rugosité, spéculaire, opacité, indice de réfraction.
    'PET': ('F0F7FF', .05, .85, .16, 1.57),
    'Eau': ('E6F5FF', .02, .90, .14, 1.33),
    'Cola': ('260903', .02, .50, .84, 1.33),
    'Orange': ('F57C00', .02, .50, .60, 1.33),
    'CitronVert': ('EBF7EE', .02, .50, .18, 1.33),
    'ThePeche': ('8C3B0C', .02, .50, .55, 1.33),
    'PoigneeSource': ('1F85E0', .20, .50, .80, 1.0),
    'PoigneeMinerale': ('176B3D', .20, .50, .80, 1.0),
}
LIQUID = {
    'EauSourceV2': 'Eau', 'EauMinerale_Archive': 'Eau', 'EauSourcePack6': 'Eau',
    'EauMineralePack6': 'Eau', 'Cola_Archive': 'Cola', 'Orange_Archive': 'Orange',
    'CitronVert_Archive': 'CitronVert', 'ThePeche_Archive': 'ThePeche',
}
HANDLE = {'EauSourcePack6': 'PoigneeSource', 'EauMineralePack6': 'PoigneeMinerale'}
GLASS = ('E0F2FF', .03, 1., .14, 1.52)
PARAMS = {'Tint': 'BASE_COLOR', 'Roughness': 'ROUGHNESS', 'Specular': 'SPECULAR',
          'Opacity': 'OPACITY', 'IOR': 'REFRACTION'}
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
    color, roughness, specular, opacity, ior = spec
    return dict(Tint=linear(color), Roughness=roughness, Specular=specular, Opacity=opacity, IOR=ior)


def link(mat, node, prop, output=''):
    pin = getattr(u.MaterialProperty, 'MP_' + prop)
    check(M.connect_material_property(node, output, pin), mat.get_name() + '.' + prop)


def translucent(mat, two_sided=False):
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('translucency_lighting_mode', u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    mat.set_editor_property('refraction_method', u.RefractionMode.RM_INDEX_OF_REFRACTION)
    mat.set_editor_property('two_sided', two_sided)
    mat.set_editor_property('allow_front_layer_translucency', True)


def compile_and_save(mat):
    M.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
    M.recompile_material(mat)
    save(mat)


def surface_graph(mat, spec, two_sided=False):
    M.delete_all_material_expressions(mat)
    translucent(mat, two_sided)
    for row, (name, value) in enumerate(values(spec).items()):
        cls = u.MaterialExpressionVectorParameter if name == 'Tint' else u.MaterialExpressionScalarParameter
        expr = M.create_material_expression(mat, cls, -380, row * 150)
        expr.set_editor_property('parameter_name', name)
        expr.set_editor_property('default_value', value)
        link(mat, expr, PARAMS[name], 'RGB' if name == 'Tint' else '')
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
        link(mat, expr, prop, output)
    uniform(mat, 'ROUGHNESS', .08, 3)
    uniform(mat, 'REFRACTION', 1.51, 4)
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


def instance(name, parent, overrides):
    mi = make(instance_name(name), u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew)
    M.set_material_instance_parent(mi, parent)
    for param, val in overrides.items():
        if isinstance(val, u.Texture):
            M.set_material_instance_texture_parameter_value(mi, param, val)
        elif isinstance(val, u.LinearColor):
            M.set_material_instance_vector_parameter_value(mi, param, val)
        else:
            M.set_material_instance_scalar_parameter_value(mi, param, val)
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
    check_source_assets()
    main = make(SOLID_MASTER, u.Material, u.MaterialFactoryNew)
    surface_graph(main, SURFACES['PET'])
    surfaces = {name: instance(name, main, values(spec)) for name, spec in SURFACES.items()}
    wrap = make(FILM_MASTER, u.Material, u.MaterialFactoryNew)
    film_graph(wrap)
    films = {key: instance('Film' + key, wrap, dict(Print=load(color), Mask=load(mask)))
             for key, (color, mask) in FILMS.items()}
    glass = load('M_PilotVitrage')
    surface_graph(glass, GLASS, two_sided=True)
    instance('VitreFrigo', glass, values(GLASS))

    for key in PRINTS:
        mesh = load('SM_ME_' + key)
        targets = {'m_bottle_pet': surfaces['PET'], 'm_water': surfaces[LIQUID[key]],
                   'm_liquid': surfaces[LIQUID[key]]}
        if key in FILMS:
            targets.update(m_shrinkwrap_film=films[key], m_carryhandle=surfaces[HANDLE[key]])
        for i, (name, _) in enumerate(slots(mesh)):
            if name in targets:
                mesh.set_material(i, targets[name])
        save(mesh)
    verify()
    u.log('MARKET_PBR_APPLIED')


def verify_mode(mat):
    match(mat.get_editor_property('blend_mode'), u.BlendMode.BLEND_TRANSLUCENT, mat.get_name())
    match(mat.get_editor_property('refraction_method'), u.RefractionMode.RM_INDEX_OF_REFRACTION, mat.get_name())
    match(mat.get_editor_property('translucency_lighting_mode'),
          u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING, mat.get_name())


def verify_instance(mi, surface):
    match(mi, load(instance_name(surface)), surface)
    mat = mi.get_base_material()
    match(mat, load(SOLID_MASTER), surface)
    verify_mode(mat)
    for param, val in values(SURFACES[surface]).items():
        node = input_node(mat, PARAMS[param])
        match(str(node.get_editor_property('parameter_name')), param, surface)
        value = (M.get_material_instance_vector_parameter_value(mi, param) if param == 'Tint'
                 else M.get_material_instance_scalar_parameter_value(mi, param))
        if param == 'Tint':
            verify_rgb(value, SURFACES[surface][0], surface)
        else:
            match(value, val, surface + '.' + param)


def verify():
    check_source_assets()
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
            verify_mode(mat)
            for param, prop, tex in zip(('Print', 'Mask'), ('BASE_COLOR', 'OPACITY'), FILMS[key]):
                node = input_node(mat, prop)
                match(str(node.get_editor_property('parameter_name')), param, key)
                match(M.get_material_instance_texture_parameter_value(film, param), load(tex), key)
                if param == 'Mask':
                    match(node.get_editor_property('sampler_type'), u.MaterialSamplerType.SAMPLERTYPE_MASKS, tex)
                    match(str(M.get_material_property_input_node_output_name(mat, u.MaterialProperty.MP_OPACITY)), 'R', tex)
            match(capture_node(input_node(mat, 'REFRACTION')), 1.51, key)
            match(capture_node(input_node(mat, 'ROUGHNESS')), .08, key)
        u.log('MARKET_PBR_VERIFIED_PRODUCT ' + key)
    glass = load('M_PilotVitrage')
    verify_mode(glass)
    check(glass.get_editor_property('two_sided'), 'frigo double face')
    pane = load(instance_name('VitreFrigo'))
    match(pane.get_editor_property('parent'), glass, 'parent du vitrage')
    for param, value in values(GLASS).items():
        actual = input_node(glass, PARAMS[param]).get_editor_property('default_value')
        if param == 'Tint':
            verify_rgb(actual, GLASS[0], 'vitrage')
            verify_rgb(M.get_material_instance_vector_parameter_value(pane, param), GLASS[0], pane.get_name())
        else:
            match(actual, value, 'vitrage.' + param)
            match(M.get_material_instance_scalar_parameter_value(pane, param), value, pane.get_name() + '.' + param)
    verify_rgb(input_node(load(SOLID_MASTER), 'BASE_COLOR').get_editor_property('default_value'),
               SURFACES['PET'][0], SOLID_MASTER)
    u.log('MARKET_PBR_VERIFIED glass=MI_ME_Optique_VitreFrigo products=8 films=2')


def correct_colors():
    check_source_assets()
    for mat_name, rgb in ((SOLID_MASTER, SURFACES['PET'][0]), ('M_PilotVitrage', GLASS[0])):
        mat = load(mat_name)
        node = input_node(mat, 'BASE_COLOR')
        check(isinstance(node, u.MaterialExpressionVectorParameter), mat_name + ' Tint')
        node.set_editor_property('default_value', linear(rgb))
        compile_and_save(mat)
    instance('VitreFrigo', load('M_PilotVitrage'), values(GLASS))
    for name, spec in SURFACES.items():
        mi = load(instance_name(name))
        M.set_material_instance_vector_parameter_value(mi, 'Tint', linear(spec[0]))
        M.update_material_instance(mi)
        save(mi)
    for sku in ('Cola', 'Orange', 'ThePeche'):
        mat = load('M_ME_LiquideRayon_' + sku)
        expr = input_node(mat, 'BASE_COLOR')
        check(isinstance(expr, u.MaterialExpressionConstant3Vector), mat.get_name())
        expr.set_editor_property('constant', linear(SURFACES[sku][0]))
        compile_and_save(mat)
    verify()
    u.log('MARKET_PBR_COLORS_CORRECTED')


if __name__ == '__main__':
    action = os.environ.get('ME_OPTICS_ACTION', 'audit')
    if action == 'audit':
        audit()
    elif action == 'apply':
        apply()
    elif action == 'verify':
        verify()
    elif action == 'correct_colors':
        correct_colors()
    elif action in ('shelf', 'verify_shelf', 'repair_sources', 'verify_sources'):
        sys.path.insert(0, str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'Scripts'))
        from ShelfOptics import build, repair_sources, verify_shelf
        if action == 'shelf':
            build()
        elif action == 'repair_sources':
            repair_sources()
        else:
            verify_shelf(check_sources=action == 'verify_sources')
    else:
        raise ValueError(action)
