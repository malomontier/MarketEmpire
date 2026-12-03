"""Dérive les couches instanciées des OBJ de référence sans déplacer leurs pivots."""
from pathlib import Path

import unreal as u

from ArchiveOptics import (A, ART, FILMS, M, PRINTS, SURFACES, check, compile_and_save,
                           input_node, linear, load, make, match, save, slots, uniform, verify_rgb)


PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SOURCE = PROJECT / 'ArtDirection/SourceAssets/Reassort'
OBJECTS = {
    'EauSourceV2': 'EauSourcePack/Single/SM_EauDeSource_50cl.obj',
    'EauSourcePack6': 'EauSourcePack/Pack/SM_Pack6_EauDeSource_50cl.obj',
    'EauMinerale_Archive': 'Livraison20261201/Minerale/SM_EauMinerale_50cl.obj',
    'EauMineralePack6': 'Livraison20261201/Minerale/SM_Pack6_EauMinerale_50cl.obj',
    'Cola_Archive': 'Livraison20261201/Sodas/SM_Soda_Cola_50cl.obj',
    'Orange_Archive': 'Livraison20261201/Sodas/SM_Soda_Orange_50cl.obj',
    'CitronVert_Archive': 'Livraison20261201/Sodas/SM_Soda_CitronVert_50cl.obj',
    'ThePeche_Archive': 'Livraison20261201/Sodas/SM_TheGlace_Peche_50cl.obj',
}
LAYERS = {'m_water': 'LiquideRayon', 'm_liquid': 'LiquideRayon',
          'm_shrinkwrap_film': 'FilmRayon', 'm_carryhandle': 'PoigneeRayon'}
DARK = ('Cola', 'ThePeche', 'Orange')


def import_part(path, name):
    task = u.AssetImportTask()
    options = u.FbxImportUI()
    for prop, val in dict(import_mesh=True, import_materials=False, import_textures=False).items():
        options.set_editor_property(prop, val)
    for prop, val in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False,
                          import_uniform_scale=1., import_rotation=u.Rotator(yaw=90.)).items():
        options.static_mesh_import_data.set_editor_property(prop, val)
    for prop, val in dict(filename=str(path), destination_name=name, destination_path=ART.rstrip('/'),
                          options=options, factory=u.FbxFactory(), automated=True, save=False).items():
        task.set_editor_property(prop, val)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return load(name)


def source_files(key, original):
    folder = PROJECT / 'Intermediate/ShelfOptics' / key
    source = SOURCE / OBJECTS[key]
    # Les indices globaux des v/vt/vn OBJ restent valides dans chaque sous-maillage.
    geometry = []
    groups = {}
    section = None
    for line in source.read_text(encoding='utf-8-sig').splitlines():
        if line.startswith(('v ', 'vt ', 'vn ')):
            geometry.append(line)
        elif line.startswith('usemtl '):
            section = line.split()[1]
            groups.setdefault(section, [])
        elif line.startswith('f '):
            check(section in groups, str(source))
            groups[section].append(line)
    assigned = dict(slots(original))
    match(set(assigned), {s.lower() for s in groups}, key + ' sections OBJ')
    folder.mkdir(parents=True, exist_ok=True)
    mtl = source.with_suffix('.mtl')
    (folder / mtl.name).write_bytes(mtl.read_bytes())
    for png in source.parent.glob('*.png'):
        (folder / png.name).write_bytes(png.read_bytes())
    layers = {}
    for section, faces in groups.items():
        layers.setdefault(LAYERS.get(section.lower(), 'CorpsRayon'), []).extend(['usemtl ' + section, *faces])
    for suffix, faces in layers.items():
        name = original.get_name() + '_' + suffix
        path = folder / (name + '.obj')
        lines = ['mtllib ' + mtl.name, 'o ' + name, *geometry, *faces]
        path.write_text('\n'.join(lines) + '\n', encoding='utf-8')
        yield suffix, name, path


def set_source(part, path):
    data = part.get_editor_property('asset_import_data')
    if Path(data.get_first_filename()).resolve() == path.resolve():
        return False
    data.scripted_add_filename(path.as_posix(), 0, '')
    match(Path(data.get_first_filename()).resolve(), path.resolve(), part.get_name())
    return True


def split(key, original):
    assigned = dict(slots(original))
    for suffix, name, path in source_files(key, original):
        if A.does_asset_exist(ART + name):
            part = load(name)
        else:
            part = import_part(path, name)
        set_source(part, path)
        for i, (section, _) in enumerate(slots(part)):
            match(LAYERS.get(section, 'CorpsRayon'), suffix, name)
            part.set_material(i, assigned[section])
        save(part)


def verify_shelf(check_sources=False):
    for key in PRINTS:
        original = load('SM_ME_' + key)
        assigned = dict(slots(original))
        sections = {}
        triangles = 0
        lows, highs = [], []
        layer_names = ['CorpsRayon', 'LiquideRayon'] + (['FilmRayon', 'PoigneeRayon'] if key in FILMS else [])
        for layer in layer_names:
            part = load(original.get_name() + '_' + layer)
            if check_sources:
                data = part.get_editor_property('asset_import_data')
                path = PROJECT / 'Intermediate/ShelfOptics' / key / (part.get_name() + '.obj')
                check(path.is_file(), str(path))
                match(Path(data.get_first_filename()).resolve(), path.resolve(), part.get_name())
            bounds = part.get_bounds()
            lows.append(bounds.origin - bounds.box_extent)
            highs.append(bounds.origin + bounds.box_extent)
            triangles += part.get_num_triangles(0)
            for name, mat in slots(part):
                check(name not in sections, key + ' section dupliquée ' + name)
                match(LAYERS.get(name, 'CorpsRayon'), layer, key)
                sections[name] = mat
        match(sections, assigned, key + ' affectations')
        match(triangles, original.get_num_triangles(0), key + ' triangles')
        bounds = original.get_bounds()
        for axis in ('x', 'y', 'z'):
            lo, hi = min(getattr(v, axis) for v in lows), max(getattr(v, axis) for v in highs)
            check(abs(lo - getattr(bounds.origin - bounds.box_extent, axis)) < .02 and
                  abs(hi - getattr(bounds.origin + bounds.box_extent, axis)) < .02, key + ' axe ' + axis)
        u.log(f'MARKET_PBR_SHELF_GEOMETRY {key} triangles={triangles} layers={len(layer_names)}')
    for sku in DARK:
        mat = load('M_ME_LiquideRayon_' + sku)
        match(mat.get_editor_property('blend_mode'), u.BlendMode.BLEND_OPAQUE, sku)
        verify_rgb(input_node(mat, 'BASE_COLOR').get_editor_property('constant'), SURFACES[sku][0], mat.get_name())
        check(input_node(mat, 'REFRACTION') is None, sku)
    u.log('MARKET_PBR_SHELF_VERIFIED')
    if check_sources:
        u.log('MARKET_PBR_SOURCES_VERIFIED meshes=20')


def lod_state(part, screen_reader):
    count = part.get_num_lods()
    sizes = list(screen_reader.get_lod_screen_sizes(part))
    check(len(sizes) == count, part.get_name() + ' seuils de LOD')
    return ([part.get_num_triangles(i) for i in range(count)], sizes, slots(part))


def repair_sources():
    # GetLodScreenSizes lit uniquement le RenderData du mesh. Le commandlet
    # charge la classe de l'éditeur de maillages sans instancier son sous-système.
    editor = u.get_default_object(u.StaticMeshEditorSubsystem)
    verify_shelf()
    changed = 0
    for key in PRINTS:
        for _, name, path in source_files(key, load('SM_ME_' + key)):
            part = load(name)
            before = lod_state(part, editor)
            if set_source(part, path):
                save(part)
                changed += 1
            match(lod_state(part, editor), before, name + ' LOD, seuils et slots')
    verify_shelf(check_sources=True)
    u.log(f'MARKET_PBR_SOURCES_REPAIRED changed={changed} meshes=20')


def build():
    for sku in DARK:
        mat = make('M_ME_LiquideRayon_' + sku, u.Material, u.MaterialFactoryNew)
        M.delete_all_material_expressions(mat)
        mat.set_editor_property('blend_mode', u.BlendMode.BLEND_OPAQUE)
        uniform(mat, 'BASE_COLOR', linear(SURFACES[sku][0]), 0)
        uniform(mat, 'ROUGHNESS', .02, 1)
        compile_and_save(mat)
    for key in PRINTS:
        split(key, load('SM_ME_' + key))
    verify_shelf(check_sources=True)
