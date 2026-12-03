"""Caisse NoirBois. Modes sources (Python), apply et verify (éditeur UE 5.8)."""
from hashlib import md5
import json
from pathlib import Path
import sys


SOURCE = Path("ArtDirection/SourceAssets/NoirBois/Caisse")
COMMON = "/Game/MarketEmpire/Art/NoirBois/"
MESHES = {
    "SM_Caisse_Comptoir_Base": 340, "SM_Caisse_Tiroir": 304,
    "SM_Caisse_Moniteur": 106, "SM_Caisse_TPE": 206, "SM_Caisse_Scanner": 84,
    "SM_Caisse_CarteBancaire": 14, "SM_Sac_Courses_Papier": 136,
    "SM_Caisse_Billet": 14, "SM_Caisse_Piece": 112,
}
COMMON_SLOTS = {"M_Oak_Wood": "M_NB_CheneClair", "M_Matte_Black": "M_NB_NoirMat"}
OAK = "T_Chene_Clair_BaseColor"
PRINTS = {
    "M_Card_Front": "T_CarteBancaire_BaseColor", "M_Bag_Print": "T_Sac_Papier_BaseColor",
    "M_Lane_Sign": "T_Caisse_Enseigne_BaseColor", "M_Monitor_Screen": "T_Caisse_Monitor_BaseColor",
    "M_TPE_Screen": "T_TPE_Screen_BaseColor", "M_Money_Atlas": "T_Monnaie_Atlas_BaseColor",
}
PBR = {
    "M_Card_Core": ("1A1C21", 0., .22),
    "M_Lane_Sign": ("FFFFFF", .05, .48, "T_Caisse_Enseigne_BaseColor"),
    "M_Stainless_Steel": ("C7CCD4", .88, .26),
    "M_Scanner_Glass": ("D1F5FF", 0., .02, None, .25),
}


def check(ok, message):
    if not ok:
        raise ValueError(message)


def read_mesh(file):
    vertices, uv, normals, faces = [], [], [], {}
    slot = None
    for line in file.read_text(encoding="utf-8").splitlines():
        key, _, arg = line.partition(" ")
        if key in ("v", "vt", "vn"):
            {"v": vertices, "vt": uv, "vn": normals}[key].append(tuple(map(float, arg.split())))
        elif key == "usemtl":
            slot = arg.strip()
        elif key == "f":
            corners = [tuple(int(i) - 1 for i in v.split("/")) for v in dict.fromkeys(arg.split())]
            check(slot and len(corners) >= 3, file.name + " face sans surface")
            for v, t, n in corners:
                check(0 <= v < len(vertices) and 0 <= t < len(uv) and 0 <= n < len(normals), file.name)
            faces.setdefault(slot, []).append(corners)
    return vertices, uv, faces


def source_contract(root):
    folder = root / SOURCE
    check({f.stem for f in folder.glob("*.obj")} == set(MESHES), "Neuf OBJ attendus")
    check({f.stem for f in folder.glob("*.png")} == set(PRINTS.values()) | {OAK}, "Sept PNG attendus")
    meshes = {}
    for name, count in MESHES.items():
        vertices, uv, faces = read_mesh(folder / (name + ".obj"))
        declared = set()
        for line in (folder / (name + ".mtl")).read_text(encoding="utf-8").splitlines():
            if line.startswith("newmtl "):
                declared.add(line.split()[1])
            elif line.startswith("map_Kd "):
                check((folder / line.split()[1]).is_file(), name + " texture absente")
        check(set(faces) == declared, name + " matériaux OBJ/MTL")
        triangles = {s: sum(len(f) - 2 for f in polys) for s, polys in faces.items()}
        check(sum(triangles.values()) == count, name + " triangles")
        meshes[name] = (vertices, uv, faces, triangles)
    for name, slot, center in (
        ("SM_Caisse_Moniteur", "M_Monitor_Screen", (4.7283, 0., 31.50405)),
        ("SM_Caisse_TPE", "M_TPE_Screen", (-4.8, 0., 5.24)),
    ):
        vs, _, faces, _ = meshes[name]
        corners = [vs[p[0]] for p in faces[slot][0]]
        check(len(corners) == 4 and all(abs(sum(p[i] for p in corners) / 4 - center[i]) < .001
              for i in range(3)), name + " ancrage du widget")
    # Les 10 centres de monnaie sont ceux des compartiments du jeu.
    vs, _, faces, _ = meshes["SM_Caisse_Tiroir"]
    tray = [vs[c[0]] for f in faces["M_Plastic_Tray"] for c in f]
    check(all(min(p[i] for p in tray) < v < max(p[i] for p in tray)
              for i, v in ((0, -7.2), (0, 9.85), (1, -11.2), (1, 11.2))), "Compartiments du tiroir")
    return meshes


def shared_assets(base):
    from FridgeOptics import verify as verify_glass
    u, A, M, P = base.ue, base.A, base.M, base.P
    shared = {slot: A.load_asset(COMMON + name) for slot, name in COMMON_SLOTS.items()}
    pane = A.load_asset("/Game/MarketEmpire/Art/Reassort/MI_ME_Optique_VitreFrigo")
    check(isinstance(pane, u.MaterialInstanceConstant), "Protection transparente du comptoir")
    verify_glass(pane.get_editor_property("parent"), pane)
    shared["M_Glass_Guard"] = pane
    for slot, values in {"M_Oak_Wood": (0., .72, .30), "M_Matte_Black": (.15, .58, .32)}.items():
        mat = shared[slot]
        check(isinstance(mat, u.Material), "Importer les étals NoirBois avant la caisse : " + COMMON_SLOTS[slot])
        for prop, expected in zip((P.MP_METALLIC, P.MP_ROUGHNESS, P.MP_SPECULAR), values):
            node = M.get_material_property_input_node(mat, prop)
            check(isinstance(node, u.MaterialExpressionConstant) and abs(node.get_editor_property("r") - expected) < .001,
                  slot + " " + str(prop))
    wood = M.get_material_property_input_node(shared["M_Oak_Wood"], P.MP_BASE_COLOR)
    tex = A.load_asset(COMMON + "T_NB_CheneClair")
    check(isinstance(tex, u.Texture2D) and tex.get_editor_property("srgb") and
          isinstance(wood, u.MaterialExpressionTextureSample) and wood.get_editor_property("texture") == tex, "Chêne commun")
    verify_color(base, shared["M_Matte_Black"], "1A1D22")
    return shared


def verify_color(base, mat, rgb):
    node = base.M.get_material_property_input_node(mat, base.P.MP_BASE_COLOR)
    check(isinstance(node, base.ue.MaterialExpressionConstant3Vector), mat.get_name() + " teinte")
    actual, expected = node.get_editor_property("constant"), base.linear(rgb)
    check(all(abs(getattr(actual, c) - getattr(expected, c)) < .0001 for c in "rgb"), mat.get_name() + " #" + rgb)


def verify_source(base, asset, file):
    data = asset.get_editor_property("asset_import_data")
    check(Path(data.get_first_filename()).resolve() == file.resolve(), asset.get_name() + " source " + str(file))
    tag = base.ue.AssetRegistryHelpers.create_asset_data(asset).get_tag_value("AssetImportData")
    entries = json.loads(tag or "[]")
    check(len(entries) == 1 and not Path(entries[0]["RelativeFilename"]).is_absolute() and
          entries[0]["FileMD5"].lower() == md5(file.read_bytes()).hexdigest(), asset.get_name() + " source relative et MD5")


def verify_prints(base, mesh, vs, uv, faces):
    printed = set(faces).intersection(PRINTS).difference({"M_Money_Atlas"})
    if not printed:
        return
    desc = mesh.get_static_mesh_description(0)
    def key(pos, s, t):
        return tuple(round(x, 3) for x in (*pos, s, t))
    actual = set()
    for i in range(desc.get_vertex_instance_count()):
        corner = base.ue.VertexInstanceID(i)
        p = desc.get_vertex_position(desc.get_vertex_instance_vertex(corner))
        st = desc.get_vertex_instance_uv(corner)
        actual.add(key(p.to_tuple(), st.x, st.y))
    for slot in printed:
        for face in faces[slot]:
            us = [uv[t][0] for _, t, _ in face]
            for v, t, _ in face:
                # prepare_obj inverse U dans chaque rectangle et le FBX UE inverse V.
                corner = key(vs[v], min(us) + max(us) - uv[t][0], 1 - uv[t][1])
                check(corner in actual, f"{mesh.get_name()}.{slot} position/UV {corner}")


def verify_checkout(base, meshes, shared):
    u, A, M, P = base.ue, base.A, base.M, base.P
    folder = base.ROOT / SOURCE
    for slot, texture_name in PRINTS.items():
        tex = A.load_asset(base.DST + "/" + texture_name)
        mat = A.load_asset(base.DST + "/" + slot)
        sample = M.get_material_property_input_node(mat, P.MP_BASE_COLOR)
        check(isinstance(tex, u.Texture2D) and isinstance(sample, u.MaterialExpressionTextureSample)
              and sample.get_editor_property("texture") == tex and tex.get_editor_property("srgb"), slot)
        verify_source(base, tex, folder / (texture_name + ".png"))
    verify_source(base, A.load_asset(base.DST + "/T_TPE_Touches"), folder / "Derived/T_TPE_Touches.png")
    for name in ("M_Lane_Sign", "M_Stainless_Steel"):
        mat = A.load_asset(base.DST + "/" + name)
        for prop, expected in zip((P.MP_METALLIC, P.MP_ROUGHNESS), PBR[name][1:3]):
            node = M.get_material_property_input_node(mat, prop)
            check(isinstance(node, u.MaterialExpressionConstant) and abs(node.get_editor_property("r") - expected) < .001,
                  name + " " + str(prop))
    verify_color(base, A.load_asset(base.DST + "/M_Stainless_Steel"), "C7CCD4")
    for surface, param, query in (
        ("M_Conveyor_Belt", "BeltSpeed", M.get_scalar_parameter_names),
        ("M_Scanner_Laser", "LaserColor", M.get_vector_parameter_names),
        ("M_Money_Atlas", "AtlasColumn", M.get_scalar_parameter_names),
    ):
        check(param in {str(n) for n in query(A.load_asset(base.DST + "/" + surface))}, surface + "." + param)
    for name, (vs, uv, faces, triangles) in meshes.items():
        mesh = A.load_asset(base.DST + "/" + name)
        check(isinstance(mesh, u.StaticMesh) and mesh.get_num_triangles(0) == MESHES[name], name + " LOD0")
        base.points_match(mesh, vs)
        verify_prints(base, mesh, vs, uv, faces)
        assigned = {str(s.get_editor_property("imported_material_slot_name")): s.get_editor_property("material_interface")
                    for s in mesh.static_materials}
        check(set(assigned) == set(triangles) and mesh.get_num_sections(0) == len(triangles), name + " sections")
        for slot, actual in assigned.items():
            local = "MI_Money_Piece" if name == "SM_Caisse_Piece" else slot
            expected = shared.get(slot) or A.load_asset(base.DST + "/" + local)
            check(expected is not None and actual == expected, name + "." + slot)
        verify_source(base, mesh, folder / "FBX" / (name + ".fbx"))
        if name == "SM_Caisse_TPE":
            base.verify_key_caps(mesh)
        u.log(f"NOIRBOIS_CHECKOUT_MESH {name} triangles={MESHES[name]} sections={len(triangles)}")
    u.log("NOIRBOIS_CHECKOUT_VERIFIED meshes=9 textures=7 keycaps=15 displays=2")


def run(mode):
    if mode == "sources":
        meshes = source_contract(Path(__file__).resolve().parents[1])
        print(f"NOIRBOIS_CHECKOUT_SOURCES meshes={len(meshes)} triangles={sum(MESHES.values())}")
        return
    check(mode in ("apply", "verify"), "Mode attendu : sources, apply ou verify")
    import unreal as u
    root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
    if str(root / "Scripts") not in sys.path:
        sys.path.insert(0, str(root / "Scripts"))
    import ImportCheckout as base
    meshes = source_contract(root)
    shared = shared_assets(base)
    if mode == "apply":
        slots = {s for _, _, _, triangles in meshes.values() for s in triangles}
        surfaces = {s: base.SURFACES[s] for s in sorted(slots.difference(shared))}
        surfaces.update(PBR)
        base.import_checkout(root / SOURCE, root / "Saved/CheckoutImport/NoirBois", surfaces, shared, {OAK})
    verify_checkout(base, meshes, shared)


if __name__ == "__main__":
    run(sys.argv[1] if len(sys.argv) > 1 else "apply")
