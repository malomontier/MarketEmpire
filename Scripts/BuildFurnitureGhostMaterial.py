"""Create the material used by the instanced furniture preview in Unreal Editor."""
import unreal as u


def build_placement_material():
    folder = "/Game/MarketEmpire/Art/Reassort"
    name = "M_FurniturePlacement"
    assets = u.EditorAssetLibrary
    edit = u.MaterialEditingLibrary
    path = f"{folder}/{name}"
    material = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if material is None:
        material = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    if not isinstance(material, u.Material):
        raise RuntimeError(f"Matériau d’aperçu introuvable : {path}")
    material.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    edit.set_base_material_usage(material, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
    emissive = u.MaterialProperty.MP_EMISSIVE_COLOR
    opacity_pin = u.MaterialProperty.MP_OPACITY
    output = edit.get_material_property_input_node(material, emissive)
    if isinstance(output, u.MaterialExpressionEyeAdaptationInverse):
        inverse = output
        color = next((node for node in edit.get_inputs_for_material_expression(material, inverse)
                      if isinstance(node, u.MaterialExpressionVectorParameter)), None)
    else:
        color = output
        inverse = edit.create_material_expression(material, u.MaterialExpressionEyeAdaptationInverse, -240, 0)
    if color is None:
        color = edit.create_material_expression(material, u.MaterialExpressionVectorParameter, -480, 0)
    opacity = edit.get_material_property_input_node(material, opacity_pin)
    if opacity is None:
        opacity = edit.create_material_expression(material, u.MaterialExpressionScalarParameter, -240, 180)
    if not isinstance(color, u.MaterialExpressionVectorParameter) or not isinstance(opacity, u.MaterialExpressionScalarParameter):
        raise RuntimeError("Paramètres de placement inattendus")
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", u.LinearColor(.025, .9, .61, 1))
    opacity.set_editor_property("parameter_name", "Opacity")
    opacity.set_editor_property("default_value", .41)
    names = edit.get_material_expression_input_names(inverse)
    light = next((n for n in names if n.casefold().replace(' ', '').removesuffix('input') == 'lightvalue'), None)
    if not light or not edit.connect_material_expressions(color, "", inverse, light):
        raise RuntimeError(f"Entrée de compensation introuvable : {names}")
    if not edit.connect_material_property(inverse, "", emissive) or not edit.connect_material_property(opacity, "", opacity_pin):
        raise RuntimeError("Connexion des sorties du matériau impossible")
    inputs = [node for node in edit.get_inputs_for_material_expression(material, inverse) if node is not None]
    if (inputs != [color] or edit.get_material_property_input_node(material, emissive) != inverse or
            edit.get_material_property_input_node(material, opacity_pin) != opacity or
            not edit.has_material_usage(material, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)):
        raise RuntimeError("Graphe du fantôme ou usage ISM invalide")
    edit.recompile_material(material)
    if not assets.save_loaded_asset(material, False):
        raise RuntimeError(f"Enregistrement impossible : {path}")
    u.log(f"MARKET_PLACEMENT_MATERIAL_SAVED {path} Color -> EyeAdaptationInverse.{light} -> Emissive; Opacity; ISM")


build_placement_material()
