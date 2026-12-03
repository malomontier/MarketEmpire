"""Import the supplied checkout source art with Unreal Editor 5.8 Python."""
from pathlib import Path
import sys
import shutil
import wave
import unreal as ue

ROOT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
WORK = ROOT / "Saved/CheckoutImport/Geometry"
sys.path.insert(0, str(ROOT / "Scripts"))
from CheckoutKeycaps import write_atlas

DST = "/Game/MarketEmpire/Checkout"
A = ue.EditorAssetLibrary
M = ue.MaterialEditingLibrary
T = ue.AssetToolsHelpers.get_asset_tools()
P = ue.MaterialProperty


def require(result, message):
    if not result:
        raise RuntimeError(message)
    return result


def save(asset):
    require(A.save_loaded_asset(asset, only_if_is_dirty=False), asset.get_path_name())


def import_asset(file, destination, mesh=False, sound=False):
    task = ue.AssetImportTask()
    task.set_editor_properties(dict(filename=str(file), destination_path=destination, destination_name=file.stem,
                                   automated=True, replace_existing=True, replace_existing_settings=True, save=False))
    if mesh:
        options = ue.FbxImportUI()
        options.set_editor_properties(dict(import_materials=False, import_textures=False, import_mesh=True,
                                           reset_to_fbx_on_material_conflict=True))
        options.static_mesh_import_data.set_editor_properties(dict(
            combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False,
            import_uniform_scale=1., normal_import_method=ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS))
        task.set_editor_properties(dict(factory=ue.FbxFactory(), options=options))
    T.import_asset_tasks([task])
    cls = ue.StaticMesh if mesh else (ue.SoundWave if sound else ue.Texture2D)
    objects = [obj for obj in task.get_objects() if isinstance(obj, cls)]
    require(len(objects) == 1, f"{file.name}: {objects}")
    return objects[0]


def node(material, cls, x, y, **properties):
    expression = M.create_material_expression(material, cls, x, y)
    expression.set_editor_properties(properties)
    return expression


def connect(source, target, pin, output=""):
    require(M.connect_material_expressions(source, output, target, pin), str(pin))


def channel(source, prop, output=""):
    require(M.connect_material_property(source, output, prop), str(prop))


def linear(rgb):
    vals = [int(rgb[i:i + 2], 16) / 255. for i in (0, 2, 4)]
    return ue.LinearColor(*[v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4 for v in vals], 1.)


# Color (sRGB), metallic, roughness, optional archive print, opacity and display gain.
SURFACES = {
    "M_Counter_Body": ("213042", .65, .36),
    "M_Stainless_Steel": ("C7CCD4", .92, .24),
    "M_Metal_Dark": ("242933", .82, .35),
    "M_Conveyor_Belt": ("1A1C20", 0., .68),
    "M_Lane_Sign": ("FFFFFF", 0., .28, "T_Caisse_Enseigne_BaseColor"),
    "M_Glass_Guard": ("E0F2FF", 0., .03, None, .15),
    "M_Scanner_Glass": ("CBE8F3", 0., .02, None, .22),
    "M_Scanner_Laser": ("FF1515", 0., .25),
    "M_Monitor_Screen": ("FFFFFF", 0., .15, "T_Caisse_Monitor_BaseColor", None, .6),
    "M_Plastic_Tray": ("1C2129", 0., .52),
    "M_TPE_Body": ("212936", 0., .42),
    "M_TPE_Screen": ("FFFFFF", 0., .18, "T_TPE_Screen_BaseColor", None, .5),
    "M_Key_Num": ("3D4757", 0., .35),
    "M_Key_Red": ("D92429", 0., .35),
    "M_Key_Yellow": ("ECAE18", 0., .35),
    "M_Key_Green": ("24A847", 0., .35),
    "M_Card_Front": ("FFFFFF", 0., .22, "T_CarteBancaire_BaseColor"),
    "M_Card_Core": ("152D56", 0., .22),
    "M_Money_Atlas": ("FFFFFF", 0., .65, "T_Monnaie_Atlas_BaseColor"),
    "M_Bag_Kraft": ("CCA87B", 0., .86),
    "M_Bag_Print": ("FFFFFF", 0., .86, "T_Sac_Papier_BaseColor"),
}


def surface(name, rgb, metallic, roughness, texture=None, opacity=None, gain=None):
    path = DST + "/" + name
    material = A.load_asset(path) if A.does_asset_exist(path) else T.create_asset(name, DST, ue.Material, ue.MaterialFactoryNew())
    M.delete_all_material_expressions(material)
    if opacity is not None:
        material.set_editor_properties(dict(blend_mode=ue.BlendMode.BLEND_TRANSLUCENT, two_sided=True,
            translucency_lighting_mode=ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING,
            refraction_method=ue.RefractionMode.RM_INDEX_OF_REFRACTION))
        channel(node(material, ue.MaterialExpressionConstant, -350, 360, r=opacity), P.MP_OPACITY)
        channel(node(material, ue.MaterialExpressionConstant, -350, 470, r=1.52), P.MP_REFRACTION)
    if texture:
        base = node(material, ue.MaterialExpressionTextureSample, -480, -250, texture=A.load_asset(DST + "/" + texture))
        if name == "M_Money_Atlas":
            column = node(material, ue.MaterialExpressionScalarParameter, -1400, -180, parameter_name="AtlasColumn", default_value=0.)
            offset = node(material, ue.MaterialExpressionMultiply, -1160, -180, const_b=.2)
            connect(column, offset, "A")
            vector = node(material, ue.MaterialExpressionAppendVector, -960, -170)
            connect(offset, vector, "A")
            connect(node(material, ue.MaterialExpressionConstant, -1160, -65, r=0.), vector, "B")
            uv = node(material, ue.MaterialExpressionAdd, -750, -260)
            connect(node(material, ue.MaterialExpressionTextureCoordinate, -970, -360), uv, "A")
            connect(vector, uv, "B")
            connect(uv, base, "")
        channel(base, P.MP_BASE_COLOR, "RGB")
        if gain:
            glow = node(material, ue.MaterialExpressionMultiply, -220, -60, const_b=gain)
            connect(base, glow, "A", "RGB")
            channel(glow, P.MP_EMISSIVE_COLOR)
    else:
        color = node(material, ue.MaterialExpressionConstant3Vector, -760, -225, constant=linear(rgb))
        if name == "M_Conveyor_Belt":
            speed = node(material, ue.MaterialExpressionScalarParameter, -1500, -30, parameter_name="BeltSpeed", default_value=0.)
            phase = node(material, ue.MaterialExpressionMultiply, -1260, -90)
            connect(node(material, ue.MaterialExpressionTime, -1500, -150), phase, "A")
            connect(speed, phase, "B")
            panner = node(material, ue.MaterialExpressionPanner, -1040, -100, speed_y=.35)
            connect(phase, panner, "Time")
            # Subtle transverse ribs retain their spacing as the belt moves.
            axis = node(material, ue.MaterialExpressionComponentMask, -845, -70, g=True)
            connect(panner, axis, "")
            ribs = node(material, ue.MaterialExpressionMultiply, -655, -70, const_b=30.)
            connect(axis, ribs, "A")
            wave = node(material, ue.MaterialExpressionCosine, -470, -70)
            connect(ribs, wave, "")
            tint = node(material, ue.MaterialExpressionLinearInterpolate, -270, -70, const_a=.90, const_b=1.)
            connect(wave, tint, "Alpha")
            base = node(material, ue.MaterialExpressionMultiply, -100, -205)
            connect(color, base, "A")
            connect(tint, base, "B")
            color = base
        if name.startswith("M_Key_"):
            legend = node(material, ue.MaterialExpressionTextureSample, -740, -70, texture=A.load_asset(DST + "/T_TPE_Touches"))
            painted = node(material, ue.MaterialExpressionLinearInterpolate, -450, -230, const_b=.92)
            connect(color, painted, "A")
            connect(legend, painted, "Alpha", "R")
            color = painted
        channel(color, P.MP_BASE_COLOR)
    if name == "M_Scanner_Laser":
        laser = node(material, ue.MaterialExpressionVectorParameter, -340, 70, parameter_name="LaserColor", default_value=ue.LinearColor(8., .4, .4, 1.))
        channel(laser, P.MP_EMISSIVE_COLOR)
    for label, amount, prop, y in (("Metallic", metallic, P.MP_METALLIC, 120), ("Roughness", roughness, P.MP_ROUGHNESS, 240)):
        if name == "M_Money_Atlas":
            value = node(material, ue.MaterialExpressionScalarParameter, -340, y, parameter_name=label, default_value=amount)
        else:
            value = node(material, ue.MaterialExpressionConstant, -340, y, r=amount)
        channel(value, prop)
    M.recompile_material(material)
    save(material)
    return material


def prepare_obj(file, work=WORK):
    """Preserve the supplied numerical axes in UE's left-handed coordinate system."""
    geo = []
    faces = ["s 1"]
    verts, uvs, normals = [], [], []
    slots = set()
    for line in file.read_text(encoding="utf-8").splitlines():
        key, _, value = line.partition(" ")
        if key == "v":
            verts.append(tuple(map(float, value.split())))
        elif key == "vn":
            normals.append(tuple(map(float, value.split())))
        elif key == "vt":
            uvs.append(tuple(map(float, value.split())))
        elif key == "usemtl":
            slot = value.strip()
            slots.add(slot)
            faces.extend(["g " + value.strip(), line])
        elif key == "f":
            corners = list(dict.fromkeys(value.split()))
            require(len(corners) >= 3, file.name)
            indices = [tuple(int(i) - 1 for i in c.split("/")) for c in corners]
            # Mirror each printed rectangle locally so letters stay readable.
            if slot in ("M_Lane_Sign", "M_Card_Front", "M_Bag_Print", "M_TPE_Screen", "M_Monitor_Screen"):
                us = [uvs[t][0] for _, t, _ in indices]
                for _, t, _ in indices:
                    uvs[t] = (max(us) + min(us) - uvs[t][0], uvs[t][1])
            if slot.startswith("M_Key_"):
                points = [verts[v] for v, _, _ in indices]
                xs, ys, zs = zip(*points)
                cell = 15
                if min(zs) == max(zs) == 3.85:
                    row = min(range(5), key=lambda r: abs((min(xs) + max(xs)) / 2 - (.2, 1.8, 3.4, 5., 6.8)[r]))
                    col = round(((min(ys) + max(ys)) * .5 + 2.5) / 2.5)
                    cell = row * 3 + col
                for v, t, _ in indices:
                    x, y, _ = verts[v]
                    if cell == 15:
                        s, h = uvs[t]
                        s, h = .2 + s * .2, .2 + h * .2
                    else:
                        s, h = (max(ys) - y) / 1.9, (x - min(xs)) / 1.1
                    uvs[t] = ((cell % 4 + s) / 4, 1 - (cell // 4 + h) / 4)
            faces.append("f " + " ".join(reversed(corners)))
    for i, (x, y, z) in enumerate(verts):
        if file.stem == "SM_Caisse_Billet" and abs(normals[i][2]) > .8:
            uvs[i] = (.1 - y / 6.8 * .19, .75 - x / 13.5 * .46)
        if file.stem == "SM_Caisse_Piece" and abs(normals[i][2]) > .8:
            uvs[i] = (.1 - y / 1.25 * .085, .25 - x / 1.25 * .215)
        geo.append(f"v {x} {-y} {z}")
    geo.extend(f"vt {s} {t}" for s, t in uvs)
    geo.extend(f"vn {x} {-y} {z}" for x, y, z in normals)
    shutil.copyfile(file.with_suffix(".mtl"), work / file.with_suffix(".mtl").name)
    normalized = work / file.name
    normalized.write_text("\n".join(["mtllib " + file.with_suffix(".mtl").name, "o " + file.stem] + geo + faces) + "\n", encoding="utf-8")
    return normalized, verts, slots


def set_surfaces(mesh, expected, materials):
    slots = [str(s.get_editor_property("imported_material_slot_name")) for s in mesh.static_materials]
    require(set(slots) == expected, f"{mesh.get_name()}: slots {slots}, expected {expected}")
    for index, slot in enumerate(slots):
        mesh.set_material(index, materials[slot])


def points_match(mesh, source):
    desc = mesh.get_static_mesh_description(0)
    def quantized(v):
        return tuple(round(x, 4) for x in v)
    actual = {quantized(desc.get_vertex_position(ue.VertexID(i)).to_tuple()) for i in range(desc.get_vertex_count())}
    expected = {quantized(p) for p in source}
    require(actual == expected, f"{mesh.get_name()}: geometry drift {list(actual - expected)[:3]} / {list(expected - actual)[:3]}")


def verify_key_caps(mesh):
    desc = mesh.get_static_mesh_description(0)
    # Position and UV together distinguish the printed top and blank side of each key.
    surface_corners = set()
    for i in range(desc.get_vertex_instance_count()):
        instance = ue.VertexInstanceID(i)
        position = desc.get_vertex_position(desc.get_vertex_instance_vertex(instance))
        if abs(position.z - 3.85) < .001:
            uv = desc.get_vertex_instance_uv(instance)
            surface_corners.add(tuple(round(v, 3) for v in (position.x, position.y, uv.x, uv.y)))
    for row, x in enumerate((.2, 1.8, 3.4, 5., 6.8)):
        for col, y in enumerate((-2.5, 0., 2.5)):
            cell = 3 * row + col
            for right in (0, 1):
                for down in (0, 1):
                    corner = (x + (down - .5) * 1.1, y + (.5 - right) * 1.9,
                              (cell % 4 + right) / 4, (cell // 4 + down) / 4)
                    require(tuple(round(v, 3) for v in corner) in surface_corners, f"TPE key {row},{col}: {corner}")


def create_display_material():
    """Keep the live Slate image legible as the store exposure changes."""
    name = "M_CheckoutDisplay"
    path = DST + "/" + name
    material = A.load_asset(path) if A.does_asset_exist(path) else T.create_asset(name, DST, ue.Material, ue.MaterialFactoryNew())
    M.delete_all_material_expressions(material)
    material.set_editor_properties(dict(blend_mode=ue.BlendMode.BLEND_OPAQUE, shading_model=ue.MaterialShadingModel.MSM_UNLIT))
    white = ue.load_object(None, "/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")
    slate = node(material, ue.MaterialExpressionTextureSampleParameter2D, -600, 0,
                 parameter_name="SlateUI", texture=require(white, "WhiteSquareTexture"))
    adapt = node(material, ue.MaterialExpressionEyeAdaptationInverse, -275, 0)
    # First input is LightValue. Leaving Alpha at its native default applies full compensation.
    connect(slate, adapt, "", "RGB")
    channel(adapt, P.MP_EMISSIVE_COLOR)
    M.recompile_material(material)
    require("SlateUI" in [str(v) for v in M.get_texture_parameter_names(material)], "SlateUI parameter missing")
    save(material)
    ue.log("CHECKOUT_DISPLAY_READY " + path)
    return material


def import_cues(sources):
    sfx = require(ue.load_object(None, "/Engine/EngineSounds/SFX.SFX"), "SFX SoundClass")
    for source in sources:
        name = source.stem
        with wave.open(str(source), "rb") as wav:
            seconds = wav.getnframes() / wav.getframerate()
        sound = import_asset(source, "/Game/MarketEmpire/Art/Generated/Audio", sound=True)
        require(abs(sound.get_editor_property("duration") - seconds) < .02, name)
        sound.set_editor_properties(dict(sound_class_object=sfx, looping=False))
        save(sound)
        ue.log(f"CHECKOUT_SOUND {name} {seconds:.3f}s")


def import_checkout(source_dir, work, surfaces, shared_materials, shared_textures):
    work.mkdir(exist_ok=True, parents=True)
    (source_dir / "FBX").mkdir(exist_ok=True)
    keycaps = source_dir / "Derived/T_TPE_Touches.png"
    keycaps.parent.mkdir(exist_ok=True)
    write_atlas(keycaps)
    for tex in sorted(source_dir.glob("*.png")) + [keycaps]:
        if tex.parent == source_dir:
            shutil.copyfile(tex, work / tex.name)
        if tex.stem in shared_textures:
            continue
        obj = import_asset(tex, DST)
        obj.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_SHARPEN4)
        save(obj)
    materials = {name: surface(name, *values) for name, values in surfaces.items()}
    materials.update(shared_materials)
    coin_name = "MI_Money_Piece"
    path = DST + "/" + coin_name
    coin = A.load_asset(path) if A.does_asset_exist(path) else T.create_asset(coin_name, DST, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
    M.set_material_instance_parent(coin, materials["M_Money_Atlas"])
    M.set_material_instance_scalar_parameter_value(coin, "Metallic", .88)
    M.set_material_instance_scalar_parameter_value(coin, "Roughness", .25)
    save(coin)
    for source in sorted(source_dir.glob("*.obj")):
        obj, verts, slots = prepare_obj(source, work)
        staged = import_asset(obj, "/Game/MarketEmpire/CheckoutImportTemp", mesh=True)
        # UE exports the material object's name as the FBX section name.
        export_materials = dict(materials)
        for slot in slots.intersection(shared_materials):
            export_materials[slot] = ue.new_object(ue.Material, outer=staged, name=slot)
        set_surfaces(staged, slots, export_materials)
        points_match(staged, verts)
        fbx = source_dir / "FBX" / source.with_suffix(".fbx").name
        task = ue.AssetExportTask()
        options = ue.FbxExportOption()
        options.set_editor_properties(dict(ascii=False, level_of_detail=False, collision=False, bake_material_inputs=ue.FbxMaterialBakeMode.DISABLED))
        task.set_editor_properties(dict(object=staged, filename=str(fbx), automated=True, prompt=False, replace_identical=True,
                                       exporter=ue.StaticMeshExporterFBX(), options=options))
        require(ue.Exporter.run_asset_export_task(task), str(fbx))
        mesh = import_asset(fbx, DST, mesh=True)
        points_match(mesh, verts)
        if source.stem == "SM_Caisse_TPE":
            verify_key_caps(mesh)
        set_surfaces(mesh, slots, dict(materials, M_Money_Atlas=coin) if source.stem == "SM_Caisse_Piece" else materials)
        # Mesh traces for the operator use the real surface. Player movement uses the fixture collision.
        mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", ue.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        save(mesh)
        ue.log(f"CHECKOUT_MESH {mesh.get_name()} {mesh.get_num_triangles(0)} triangles {mesh.get_bounds()} {sorted(slots)}")
    create_display_material()
    ue.log("CHECKOUT_IMPORT_OK")


def build():
    from ImportCheckoutNoirBois import run
    run("apply")
    names = ("S_TiroirOuverture", "S_TiroirFermeture", "S_Billet", "S_Piece", "S_Refus")
    sounds = [ROOT / "ArtDirection/sourceaudio" / (name + ".wav") for name in names]
    if all(source.is_file() for source in sounds):
        import_cues(sounds)


if __name__ == "__main__":
    build()
