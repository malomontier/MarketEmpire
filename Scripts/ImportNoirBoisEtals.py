"""Import et contrôle UE 5.8 des étals noir et chêne. ME_NOIRBOIS_ACTION=verify pour relire."""
import hashlib
import os
from pathlib import Path
import sys

import unreal as u

ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(ROOT / 'Scripts'))
from ArchiveOptics import A, M, check, input_node, linear, link, save, verify_rgb
from FridgeOptics import verify as verify_glass
from NoirBoisEtalsGeometry import HINGES, SLOTS, SOURCE, models, write_obj
from PackFilmPrints import source_md5


DST = '/Game/MarketEmpire/Art/NoirBois'
STAGING = '/Game/NoirBoisEtalsImportTemp'
WORK = ROOT / 'Saved/NoirBoisImport/Etals'
TAG = 'NoirBoisEtalsGeometrySHA256'
ORIGINAL_SLOTS = {final: original for original, final in SLOTS.items()}
PRODUCE = 'SM_NB_EtalFruitsLegumes'
GLASS = 'MI_ME_Optique_VitreFrigo'
GLASS_ROOT = '/Game/MarketEmpire/Art/Reassort/'
T = u.AssetToolsHelpers.get_asset_tools()
TEXTURES = {
    'T_NB_CheneClair': 'T_Chene_Clair_BaseColor.png',
    'T_NB_EnseigneRayon': 'T_Enseigne_Rayon_BaseColor.png',
    'T_NB_EnseigneFrigo': 'T_Enseigne_Frigo_BaseColor.png',
    'T_NB_AffichePromo': 'T_Affiche_Promo_BaseColor.png',
}
# Albedo sRGB ou texture en UV0, métal, rugosité, spéculaire, gain d'émission.
FINISHES = {
    'M_NB_CheneClair': ('T_NB_CheneClair', 0., .72, .30, 0.),
    'M_NB_NoirMat': ('1A1D22', .15, .58, .32, 0.),
    'M_NB_RailNoir': ('14161A', .05, .62, .32, 0.),
    'M_NB_Anthracite': ('474D54', .85, .32, .50, 0.),
    'M_NB_EnseigneRayon': ('T_NB_EnseigneRayon', .05, .48, .32, 0.),
    'M_NB_EnseigneFrigo': ('T_NB_EnseigneFrigo', .05, .48, .32, 0.),
    'M_NB_AffichePromo': ('T_NB_AffichePromo', 0., .55, .28, 0.),
}


def existing(folder, name):
    path = folder + '/' + name
    return A.load_asset(path) if A.does_asset_exist(path) else None


def import_file(path, name, folder, mesh):
    task = u.AssetImportTask()
    task.set_editor_properties(dict(filename=str(path), destination_name=name, destination_path=folder,
                                   automated=True, replace_existing=True, replace_existing_settings=True, save=False))
    if mesh:
        options = u.FbxImportUI()
        options.set_editor_properties(dict(import_mesh=True, import_materials=False, import_textures=False))
        options.static_mesh_import_data.set_editor_properties(dict(
            combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False,
            import_uniform_scale=1., normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS))
        task.set_editor_properties(dict(factory=u.FbxFactory(), options=options))
    T.import_asset_tasks([task])
    obj = existing(folder, name)
    check(isinstance(obj, u.StaticMesh if mesh else u.Texture2D) and obj in task.get_objects(), str(path))
    return obj


def source_path(asset):
    return Path(asset.get_editor_property('asset_import_data').get_first_filename()).resolve()


def texture(name, filename, apply):
    path = SOURCE / filename
    digest = hashlib.md5(path.read_bytes()).hexdigest()
    tex = existing(DST, name)
    fresh = tex and source_md5(tex) == digest and source_path(tex) == path.resolve()
    if not fresh:
        check(apply, name + ' : source à réimporter')
        tex = import_file(path, name, DST, False)
    check(source_md5(tex) == digest and source_path(tex) == path.resolve(), name + ' : source PNG')
    expected = dict(srgb=True, mip_gen_settings=u.TextureMipGenSettings.TMGS_SHARPEN4)
    if any(tex.get_editor_property(k) != v for k, v in expected.items()):
        check(apply, name + ' : réglages texture')
        tex.set_editor_properties(expected)
        fresh = False
    if not fresh:
        save(tex)
    return tex


def validate_material(mat, base, metallic, roughness, specular, gain):
    check(mat and mat.get_editor_property('blend_mode') == u.BlendMode.BLEND_OPAQUE, 'Matériau opaque manquant')
    for prop, value in (('METALLIC', metallic), ('ROUGHNESS', roughness), ('SPECULAR', specular)):
        node = input_node(mat, prop)
        check(isinstance(node, u.MaterialExpressionConstant) and abs(node.get_editor_property('r') - value) < .0001,
              mat.get_name() + ' ' + prop)
    node = input_node(mat, 'BASE_COLOR')
    if base in TEXTURES:
        check(isinstance(node, u.MaterialExpressionTextureSample) and node.get_editor_property('texture') == existing(DST, base)
              and node.get_editor_property('const_coordinate') == 0 and not any(M.get_inputs_for_material_expression(mat, node)),
              mat.get_name() + ' texture UV0')
    else:
        check(isinstance(node, u.MaterialExpressionConstant3Vector), mat.get_name() + ' couleur')
        verify_rgb(node.get_editor_property('constant'), base, mat.get_name())
    glow = input_node(mat, 'EMISSIVE_COLOR')
    if gain:
        check(isinstance(glow, u.MaterialExpressionMultiply) and abs(glow.get_editor_property('const_b') - gain) < .0001
              and list(M.get_inputs_for_material_expression(mat, glow)) == [node, None], mat.get_name() + ' émission')
    else:
        check(glow is None, mat.get_name() + ' émission inattendue')


def material(name, spec, apply):
    mat = existing(DST, name)
    try:
        validate_material(mat, *spec)
        return mat
    except RuntimeError:
        if not apply:
            raise
    base, metallic, roughness, specular, gain = spec
    mat = mat or T.create_asset(name, DST, u.Material, u.MaterialFactoryNew())
    M.delete_all_material_expressions(mat)
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_OPAQUE)
    if base in TEXTURES:
        node = M.create_material_expression(mat, u.MaterialExpressionTextureSample, -580, 0)
        node.set_editor_property('texture', existing(DST, base))
        link(mat, node, 'BASE_COLOR', 'RGB')
    else:
        node = M.create_material_expression(mat, u.MaterialExpressionConstant3Vector, -580, 0)
        node.set_editor_property('constant', linear(base))
        link(mat, node, 'BASE_COLOR')
    if gain:
        glow = M.create_material_expression(mat, u.MaterialExpressionMultiply, -320, 320)
        glow.set_editor_property('const_b', gain)
        check(M.connect_material_expressions(node, 'RGB', glow, 'A'), name + ' émission')
        link(mat, glow, 'EMISSIVE_COLOR')
    for row, (prop, val) in enumerate((('METALLIC', metallic), ('ROUGHNESS', roughness), ('SPECULAR', specular))):
        scalar = M.create_material_expression(mat, u.MaterialExpressionConstant, -340, 90 + row * 80)
        scalar.set_editor_property('r', val)
        link(mat, scalar, prop)
    M.recompile_material(mat)
    validate_material(mat, *spec)
    save(mat)
    return mat


def verify_mesh(mesh, name, model, materials):
    check(isinstance(mesh, u.StaticMesh), name)
    expected_tris = sum(2 * len(faces) for faces in model.values())
    check(mesh.get_num_triangles(0) == expected_tris, f'{name} : {expected_tris} triangles attendus')
    slots = [str(s.get_editor_property('imported_material_slot_name')) for s in mesh.static_materials]
    check(len(slots) == len(model) and set(slots) == set(model), f'{name} : sections {slots}')
    for i, slot in enumerate(slots):
        check(mesh.get_material(i) == materials[slot], f'{name} : matériau {slot}')
    desc = mesh.get_static_mesh_description(0)
    if name in HINGES:
        reader = u.get_default_object(u.StaticMeshEditorSubsystem)
        glass_sections = [i for i in range(mesh.get_num_sections(0))
                          if reader.get_lod_material_slot(mesh, 0, i) == slots.index(GLASS)]
        check(len(glass_sections) == 1, name + ' : une section affectée au vitrage')
        # L'ordre des groupes du MeshDescription peut différer des sections du LOD construit.
        vertices, indices, _, _, _ = u.ProceduralMeshLibrary.get_section_from_static_mesh(mesh, 0, glass_sections[0])
        corners = {tuple(round(v, 3) for v in vertices[i].to_tuple()) for i in indices}
        expected_corners = {tuple(round(v, 3) for v in c.point) for c in model[GLASS][0]}
        check(len(indices) == 6 and corners == expected_corners,
              f'{name} : vitrage {len(indices)} indices, sommets {sorted(corners)}, attendus {sorted(expected_corners)}')
    actual = {}
    for i in range(desc.get_vertex_instance_count()):
        vid = u.VertexInstanceID(i)
        p = desc.get_vertex_position(desc.get_vertex_instance_vertex(vid))
        uv = desc.get_vertex_instance_uv(vid)
        actual.setdefault(tuple(round(v, 3) for v in p.to_tuple()), []).append((uv.x, uv.y))
    expected = set()
    for faces in model.values():
        for face in faces:
            for corner in face:
                p = tuple(round(v, 3) for v in corner.point)
                expected.add(p)
                s, t = corner.uv
                check(any(abs(a - s) < .004 and abs(b - (1. - t)) < .004 for a, b in actual.get(p, ())),
                      f'{name} : position {p} / UV0 {s},{1.-t}')
    check(set(actual) == expected, name + ' : sommets ou pivot')
    return expected_tris


def bind(mesh, model, materials):
    for i, section in enumerate(mesh.static_materials):
        slot = str(section.get_editor_property('imported_material_slot_name'))
        check(slot in model, mesh.get_name() + ' ' + slot)
        mesh.set_material(i, materials[slot])


def archive_slot_labels(mesh, apply):
    sections = list(mesh.static_materials)
    for section in sections:
        imported = str(section.get_editor_property('imported_material_slot_name'))
        expected = ORIGINAL_SLOTS[imported]
        if str(section.get_editor_property('material_slot_name')) != expected:
            check(apply, mesh.get_name() + ' libellé de slot ' + expected)
            section.set_editor_property('material_slot_name', expected)
    if apply:
        mesh.set_editor_property('static_materials', sections)


def create_stand_box(mesh):
    setup = mesh.get_editor_property('body_setup')
    shape = u.KBoxElem()
    shape.set_editor_properties(dict(center=u.Vector(0, 0, 72.5), x=73., y=120., z=145.))
    shapes = u.KAggregateGeom()
    shapes.set_editor_property('box_elems', [shape])
    setup.set_editor_property('agg_geom', shapes)


def verify_stand_box(mesh):
    setup = mesh.get_editor_property('body_setup')
    shapes = setup.get_editor_property('agg_geom')
    # L'exporteur FBX natif écrit toutes les collisions sous forme de UCX.
    boxes = list(shapes.get_editor_property('box_elems'))
    hulls = list(shapes.get_editor_property('convex_elems'))
    check(len(boxes) + len(hulls) == 1, 'Une seule boîte de blocage sur l’étal')
    if boxes:
        box = boxes[0]
        check(all(abs(box.get_editor_property(k) - value) < .02 for k, value in (('x', 73.), ('y', 120.), ('z', 145.)))
              and abs(box.get_editor_property('center').z - 72.5) < .02, 'Dimensions collision étal')


def geometry(name, model, materials, apply):
    fbx = SOURCE / 'FBX' / (name + '.fbx')
    stamp = hashlib.sha256(repr(model).encode('ascii')).hexdigest()
    mesh = existing(DST, name)
    fresh = mesh and fbx.is_file() and A.get_metadata_tag(mesh, TAG) == stamp and source_path(mesh) == fbx.resolve()
    if not fresh:
        check(apply, name + ' : import FBX requis')
        obj = write_obj(WORK, name, model)
        staged = import_file(obj, name, STAGING, True)
        bind(staged, model, materials)
        verify_mesh(staged, name, model, materials)
        if name == PRODUCE:
            create_stand_box(staged)
            verify_stand_box(staged)
        fbx.parent.mkdir(exist_ok=True)
        options = u.FbxExportOption()
        options.set_editor_properties(dict(ascii=False, level_of_detail=False, collision=name == PRODUCE,
                                           bake_material_inputs=u.FbxMaterialBakeMode.DISABLED))
        export = u.AssetExportTask()
        export.set_editor_properties(dict(object=staged, filename=str(fbx), automated=True, prompt=False,
            replace_identical=True, exporter=u.StaticMeshExporterFBX(), options=options))
        check(u.Exporter.run_asset_export_task(export), str(fbx))
        mesh = import_file(fbx, name, DST, True)
        bind(mesh, model, materials)
        if name == PRODUCE:
            verify_stand_box(mesh)
            create_stand_box(mesh)
        mode = u.CollisionTraceFlag.CTF_USE_SIMPLE_AND_COMPLEX if name == PRODUCE else u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
        mesh.get_editor_property('body_setup').set_editor_property('collision_trace_flag', mode)
        A.set_metadata_tag(mesh, TAG, stamp)
        check(source_path(mesh) == fbx.resolve(), name + ' chemin FBX de réimport')
    count = verify_mesh(mesh, name, model, materials)
    archive_slot_labels(mesh, not fresh)
    if name == PRODUCE:
        verify_stand_box(mesh)
    if not fresh:
        save(mesh)
    u.log(f'MARKET_NB_ETALS_MESH {name} triangles={count} slots={len(model)} pivot={HINGES.get(name, (0,0,0))}')


def run(action):
    check(action in ('apply', 'verify'), 'ME_NOIRBOIS_ACTION : ' + action)
    apply = action == 'apply'
    for name, file in TEXTURES.items():
        texture(name, file, apply)
    materials = {name: material(name, spec, apply) for name, spec in FINISHES.items()}
    glass = A.load_asset(GLASS_ROOT + GLASS)
    check(glass, GLASS)
    verify_glass(glass.get_editor_property('parent'), glass)
    materials[GLASS] = glass
    for name, model in models():
        geometry(name, model, materials, apply)
    u.log(f'MARKET_NB_ETALS_OK action={action} meubles=4 meshes=6 materiaux=7 textures=4')


if __name__ == '__main__':
    run(os.environ.get('ME_NOIRBOIS_ACTION', 'apply'))
