"""Materials authored for the MarketEmpire test bay, with native Unreal nodes."""
import unreal as u

ROOT = "/Game/MarketEmpire/Art/Reassort"
ASSET = u.EditorAssetLibrary
MEL = u.MaterialEditingLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()

def make(name, color, roughness, metallic, specular):
    path = f"{ROOT}/{name}"
    if ASSET.does_asset_exist(path):
        return ASSET.load_asset(path), False
    mat = TOOLS.create_asset(name, ROOT, u.Material, u.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(path)
    rgb = MEL.create_material_expression(mat, u.MaterialExpressionConstant3Vector, -420, 0)
    rgb.set_editor_property("constant", u.LinearColor(*color, 1))
    connect(rgb, "MP_BASE_COLOR")
    for row, (value, target) in enumerate(((roughness, "MP_ROUGHNESS"), (metallic, "MP_METALLIC"), (specular, "MP_SPECULAR")), 1):
        node = MEL.create_material_expression(mat, u.MaterialExpressionConstant, -420, 120 * row)
        node.set_editor_property("r", value)
        connect(node, target)
    return mat, True

def connect(node, prop):
    if not MEL.connect_material_property(node, "", getattr(u.MaterialProperty, prop)):
        raise RuntimeError(f"Unable to connect {prop}")

def save(mat):
    MEL.recompile_material(mat)
    if not ASSET.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError(f"Unable to save {mat.get_path_name()}")

glass, created = make("M_PilotVitrage", (.79, .87, .92), .075, 0., .52)
if created:
    glass.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
    glass.set_editor_property("two_sided", True)
    glass.set_editor_property("translucency_lighting_mode", u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    facing = MEL.create_material_expression(glass, u.MaterialExpressionFresnel, -650, 540)
    facing.set_editor_property("exponent", 4.0)
    facing.set_editor_property("base_reflect_fraction", 0.0)
    amount = MEL.create_material_expression(glass, u.MaterialExpressionLinearInterpolate, -390, 540)
    amount.set_editor_property("const_a", .060)
    amount.set_editor_property("const_b", .43)
    if not MEL.connect_material_expressions(facing, "", amount, "Alpha"):
        raise RuntimeError("Unable to connect Fresnel")
    connect(amount, "MP_OPACITY")
    save(glass)

for name, color, roughness, metallic, specular in (
    ("M_PilotJoint", (.016, .020, .022), .78, 0., .30),
    ("M_PilotEmail", (.050, .065, .069), .44, 0., .50),
    ("M_PilotAlu", (.34, .39, .42), .34, .92, .50),
    ("M_PilotInterieur", (.62, .685, .70), .43, 0., .44),
):
    mat, created = make(name, color, roughness, metallic, specular)
    if created:
        save(mat)

u.log("MARKET_PILOT_MATERIALS_OK 5")
