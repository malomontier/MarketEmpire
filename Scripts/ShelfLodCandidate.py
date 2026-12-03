"""Candidat de LOD des couches de rayon. L'appel sans apply réalise un relevé en lecture seule."""

import math
import shutil
import tempfile
import uuid
from pathlib import Path


# Diamètre projeté de la sphère de bounds UE, nombre de secteurs et erreur de corde en cm.
LEVELS = ((0.10, 32, 0.10), (0.04, 16, 0.22))


def read_obj(path):
    attributes, positions, sections = [], [None], {}
    for line in path.read_text(encoding='utf-8-sig').splitlines():
        if line.startswith(('v ', 'vt ', 'vn ')):
            attributes.append(line)
            if line.startswith('v '):
                positions.append(tuple(map(float, line.split()[1:4])))
        elif line.startswith('usemtl '):
            slot = line.split()[1]
            sections.setdefault(slot, [])
        elif line.startswith('f '):
            sections[slot].append(line.split()[1:])
    return attributes, positions, sections


def vertex(corner):
    return int(corner.partition('/')[0])


def reduce_rings(faces, positions, sectors, tolerance):
    # Chaque bande OBJ va d'une couture du cylindre à l'autre, doublon de couture compris.
    width = vertex(faces[0][3]) - vertex(faces[0][0]) - 1
    if width < sectors or len(faces) % width:
        raise ValueError('Topologie des anneaux inattendue')
    rings = []
    bands = []
    for offset in range(0, len(faces), width):
        band = faces[offset:offset + width]
        for i, face in enumerate(band):
            first = vertex(face[0])
            if [vertex(c) for c in face] != [first, first + 1, first + width + 2, first + width + 1]:
                raise ValueError('Quadrilatère hors de la bande de révolution')
            if i and (band[i-1][1] != face[0] or band[i-1][2] != face[3]):
                raise ValueError('Couture UV ou de normale au milieu de la bande')
        for lo, hi in ((0, 1), (3, 2)):
            corners = [face[lo] for face in band] + [band[-1][hi]]
            rings.append([positions[vertex(c)] for c in corners])
        bands.append(band)

    def chord_error(lo, hi):
        worst = 0.0
        for ring in rings:
            a, b = ring[lo], ring[hi]
            for col in range(lo + 1, hi):
                t = (col - lo) / (hi - lo)
                point = tuple(a[j] + t * (b[j] - a[j]) for j in range(3))
                worst = max(worst, math.dist(point, ring[col]))
        return worst

    cuts = [round(i * width / sectors) for i in range(sectors + 1)]
    while True:
        spans = list(zip(cuts, cuts[1:]))
        errors = [chord_error(lo, hi) for lo, hi in spans]
        additions = [(lo + hi) // 2 for (lo, hi), error in zip(spans, errors) if error > tolerance]
        if not additions:
            break
        cuts = sorted(cuts + additions)
    result = [[band[lo][0], band[hi-1][1], band[hi-1][2], band[lo][3]]
              for band in bands for lo, hi in spans]
    return result, max(errors)


def make_lod(sections, positions, sectors, tolerance):
    reduced, errors = {}, {}
    for slot, faces in sections.items():
        if slot.lower() == 'm_label':
            # Même index de position, d'UV et de normale sur chaque face imprimée.
            reduced[slot] = faces
        else:
            reduced[slot], errors[slot] = reduce_rings(faces, positions, sectors, tolerance)
    return reduced, errors


def import_preview(u, path, destination):
    options = u.FbxImportUI()
    options.set_editor_property('import_mesh', True)
    options.set_editor_property('import_materials', False)
    options.set_editor_property('import_textures', False)
    for key, value in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False,
                           import_uniform_scale=1.0, import_rotation=u.Rotator(yaw=90.)).items():
        options.static_mesh_import_data.set_editor_property(key, value)
    task = u.AssetImportTask()
    for key, value in dict(filename=str(path), destination_path=destination, options=options,
                           factory=u.FbxFactory(), automated=True, save=False).items():
        task.set_editor_property(key, value)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    meshes = [asset for asset in task.get_objects() if isinstance(asset, u.StaticMesh)]
    if len(meshes) != 1:
        raise RuntimeError(f'Import de contrôle de {path.name} incomplet')
    return meshes[0]


def bounds(mesh):
    box = mesh.get_bounding_box()
    return [getattr(point, axis) for point in (box.min, box.max) for axis in ('x', 'y', 'z')]


def candidate(key, layer, apply=False):
    """Calcul par SKU/couche. apply=True installe les deux LOD sur un dérivé à un seul LOD."""
    import unreal as u
    from ArchiveOptics import ART, slots
    from ShelfOptics import OBJECTS, SOURCE, LAYERS

    if layer not in ('CorpsRayon', 'LiquideRayon'):
        raise ValueError(layer)
    path = SOURCE / OBJECTS[key]
    attributes, positions, source = read_obj(path)
    sections = {s: f for s, f in source.items() if LAYERS.get(s.lower(), 'CorpsRayon') == layer}
    name = 'SM_ME_' + key + '_' + layer
    mesh = u.EditorAssetLibrary.load_asset(ART + name)
    editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    if mesh is None or dict(slots(mesh)).keys() != {s.lower() for s in sections}:
        raise RuntimeError(f'Le maillage de rayon ne correspond pas aux sections OBJ de {name}')
    original = mesh.get_num_triangles(0)
    lod_data = [make_lod(sections, positions, sectors, tol) for _, sectors, tol in LEVELS]
    report = {'asset': name, 'lod0_ue_triangles': original, 'candidate': [
        {'screen_size': screen, 'obj_triangles': sum(2 * len(f) for f in faces.values()),
         'max_ring_chord_error_cm': errors}
        for (screen, _, _), (faces, errors) in zip(LEVELS, lod_data)]}
    if not apply:
        return report
    if editor.get_lod_count(mesh) != 1:
        raise ValueError(f'{name} possède déjà des LOD supplémentaires')

    assigned = dict(slots(mesh))
    temporary_package = '/Temp/MarketEmpireShelfLOD_' + uuid.uuid4().hex
    previews = []
    with tempfile.TemporaryDirectory(prefix='MarketEmpire-LOD-') as scratch:
        folder = Path(scratch)
        mtl = path.with_suffix('.mtl')
        shutil.copyfile(mtl, folder / mtl.name)
        for i, ((faces, _), (_, _, tol)) in enumerate(zip(lod_data, LEVELS), 1):
            obj = folder / f'{name}_LOD{i}.obj'
            lines = ['mtllib ' + mtl.name, 'o ' + obj.stem, *attributes]
            for slot, quads in faces.items():
                lines.append('usemtl ' + slot)
                lines.extend('f ' + ' '.join(f) for f in quads)
            obj.write_text('\n'.join(lines) + '\n', encoding='utf-8')
            preview = import_preview(u, obj, temporary_package)
            if set(dict(slots(preview))) != set(assigned):
                raise RuntimeError(f'Sections de {obj.stem} modifiées')
            for slot_index, (slot, _) in enumerate(slots(preview)):
                preview.set_material(slot_index, assigned[slot])
            if max(abs(a - b) for a, b in zip(bounds(preview), bounds(mesh))) > tol + .01:
                raise RuntimeError(f'Limites ou axes de {obj.stem} modifiés')
            previews.append(preview)

    counts = [original, *(obj.get_num_triangles(0) for obj in previews)]
    if not 0 < counts[2] < counts[1] < counts[0]:
        raise RuntimeError(f'Réduction non progressive de {name} : {counts}')
    wanted_slots = sorted(editor.get_lod_material_slot(mesh, 0, i) for i in range(mesh.get_num_sections(0)))
    screen_sizes = [editor.get_lod_screen_sizes(mesh)[0], *(s for s, _, _ in LEVELS)]
    packages = u.EditorLoadingAndSavingUtils
    package = mesh.get_package()
    if package in packages.get_dirty_content_packages():
        raise RuntimeError(f'{name} contient des modifications en mémoire avant installation des LOD')
    try:
        for i, preview in enumerate(previews, 1):
            if editor.set_lod_from_static_mesh(mesh, i, preview, 0, True) != i:
                raise RuntimeError(f'Copie de {name} LOD{i} impossible')
            actual_slots = sorted(editor.get_lod_material_slot(mesh, i, s) for s in range(mesh.get_num_sections(i)))
            if (actual_slots != wanted_slots or mesh.get_num_triangles(i) != counts[i]
                    or mesh.get_num_tex_coords(i) != mesh.get_num_tex_coords(0)):
                raise RuntimeError(f'Contrôle de {name} LOD{i} en échec')
        if mesh.get_num_triangles(0) != original or dict(slots(mesh)) != assigned:
            raise RuntimeError(f'Contrôle de {name} LOD0 en échec')
        if not editor.set_lod_screen_sizes(mesh, screen_sizes) or any(
                abs(a - b) > 0.0001 for a, b in zip(editor.get_lod_screen_sizes(mesh), screen_sizes)):
            raise RuntimeError(f'Seuils de {name} non enregistrés')
        if not u.EditorAssetLibrary.save_loaded_asset(mesh):
            raise RuntimeError(f'Sauvegarde de {name} impossible')
    except Exception:
        reloaded, error = packages.reload_packages([package], u.ReloadPackagesInteractionMode.ASSUME_POSITIVE)
        if not reloaded:
            raise RuntimeError(f'Rechargement du maillage {name} impossible : {error}')
        raise
    report['ue_triangles'] = counts
    return report
