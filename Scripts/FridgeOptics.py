"""Vitrage mince des portes froides, partagé entre le frigo et le congélateur."""
import math

import unreal as u


M = u.MaterialEditingLibrary
P = u.MaterialProperty
TRANSMISSION = (.985, .993, .990)
SPECULAR = .25  # F0 = .02 pour un diélectrique traité antireflet.
ROUGHNESS = .035
OPTIONS = {
    'blend_mode': u.BlendMode.BLEND_TRANSLUCENT,
    'shading_model': u.MaterialShadingModel.MSM_THIN_TRANSLUCENT,
    'translucency_lighting_mode': u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING,
    'refraction_method': u.RefractionMode.RM_NONE,
    'allow_front_layer_translucency': True,
    'two_sided': True,
}


def _close(value, expected):
    return math.isclose(value, expected, abs_tol=.0001)


def _valid(glass):
    if any(glass.get_editor_property(k) != val for k, val in OPTIONS.items()):
        return False
    for prop, expected in ((P.MP_OPACITY, 0.), (P.MP_SPECULAR, SPECULAR), (P.MP_ROUGHNESS, ROUGHNESS)):
        node = M.get_material_property_input_node(glass, prop)
        if not isinstance(node, u.MaterialExpressionConstant) or not _close(node.get_editor_property('r'), expected):
            return False
    if any(M.get_material_property_input_node(glass, prop) for prop in (P.MP_REFRACTION, P.MP_EMISSIVE_COLOR)):
        return False
    outputs = [e for e in M.get_material_expressions(glass)
               if isinstance(e, u.MaterialExpressionThinTranslucentMaterialOutput)]
    if len(outputs) != 1:
        return False
    sources = list(M.get_inputs_for_material_expression(glass, outputs[0]))
    if not sources or not isinstance(sources[0], u.MaterialExpressionConstant3Vector) or any(sources[1:]):
        return False
    color = sources[0].get_editor_property('constant')
    return all(_close(a, b) for a, b in zip((color.r, color.g, color.b), TRANSMISSION))


def _inherits(glass, pane):
    return pane.get_editor_property('parent') == glass and not any(
        pane.get_editor_property(prop) for prop in (
            'scalar_parameter_values', 'vector_parameter_values', 'texture_parameter_values'))


def verify(glass, pane):
    if not _valid(glass) or not _inherits(glass, pane):
        raise RuntimeError('Graphe ou instance de vitrage froid non conforme')
    u.log('MARKET_FRIDGE_GLASS_OK thin_translucent=1 flat_distortion=0 f0=0.02 '
          f'transmission={TRANSMISSION} roughness={ROUGHNESS} front_layer=1')


def verify_shaders(glass, pane):
    verify(glass, pane)
    # GetStatistics obtient la ressource du RHI courant et attend sa compilation.
    # Une ressource sans shader map ne renvoie aucune instruction de base pass.
    for asset in (glass, pane):
        stats = M.get_statistics(asset)
        pixel = stats.get_editor_property('num_pixel_shader_instructions')
        vertex = stats.get_editor_property('num_vertex_shader_instructions')
        if pixel <= 0 or vertex <= 0:
            raise RuntimeError(f'{asset.get_name()} : base pass du RHI actif incomplet (VS={vertex}, PS={pixel})')
        u.log(f'MARKET_FRIDGE_GLASS_SHADERS {asset.get_name()} vs={vertex} ps={pixel}')


def apply(glass, pane):
    changed = False
    if not _valid(glass):
        if glass.get_editor_property('shading_model') == u.MaterialShadingModel.MSM_THIN_TRANSLUCENT:
            glass.set_editor_property('shading_model', u.MaterialShadingModel.MSM_DEFAULT_LIT)
        M.delete_all_material_expressions(glass)
        for key, value in OPTIONS.items():
            if key != 'shading_model':
                glass.set_editor_property(key, value)
        # Opacity porte seulement la couche diffusante dans le modèle Thin Translucent.
        # Le verre lui-même conserve une couverture de 1 et reçoit les reflets de Fresnel.
        for row, (prop, value) in enumerate(((P.MP_OPACITY, 0.), (P.MP_SPECULAR, SPECULAR),
                                             (P.MP_ROUGHNESS, ROUGHNESS))):
            scalar = M.create_material_expression(glass, u.MaterialExpressionConstant, -350, row * 100)
            scalar.set_editor_property('r', value)
            if not M.connect_material_property(scalar, '', prop):
                raise RuntimeError('Entrée de vitrage : ' + str(prop))
        tint = M.create_material_expression(glass, u.MaterialExpressionConstant3Vector, -650, 400)
        tint.set_editor_property('constant', u.LinearColor(*TRANSMISSION, 1.))
        output = M.create_material_expression(glass, u.MaterialExpressionThinTranslucentMaterialOutput, -300, 400)
        if not M.connect_material_expressions(tint, '', output, ''):
            raise RuntimeError('Branchement de la transmission du verre')
        # L'éditeur recompile à chaque setter. Le custom output doit déjà être connecté.
        glass.set_editor_property('shading_model', OPTIONS['shading_model'])
        M.recompile_material(glass)
        if not u.EditorAssetLibrary.save_loaded_asset(glass, only_if_is_dirty=False):
            raise RuntimeError('Enregistrement ' + glass.get_name())
        changed = True
    if not _inherits(glass, pane):
        M.set_material_instance_parent(pane, glass)
        M.clear_all_material_instance_parameters(pane)
        M.update_material_instance(pane)
        if not u.EditorAssetLibrary.save_loaded_asset(pane, only_if_is_dirty=False):
            raise RuntimeError('Enregistrement ' + pane.get_name())
        changed = True
    verify(glass, pane)
    return changed
