"""Recette de construction des 16 maillages sur la copie jetable du projet."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import traceback
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path.insert(0, str(project / 'Scripts'))
from ArchiveOptics import ART, slots
from ShelfOptics import OBJECTS, verify_shelf
from ShelfLodCandidate import candidate, LEVELS

if not project.name.startswith('StoreLod-'):
    raise RuntimeError(f'La recette nécessite la copie StoreLod du lanceur : {project}')
editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
if editor is None:
    raise RuntimeError('StaticMeshEditorSubsystem indisponible : ouvrir UnrealEditor avec -ExecutePythonScript')

receipt = project / 'Saved' / 'ShelfLodReceipt.json'
receipt.parent.mkdir(exist_ok=True)
data = {'state': 'building', 'project': str(project), 'meshes': []}

def persist():
    staging = receipt.with_suffix('.tmp')
    staging.write_text(json.dumps(data, ensure_ascii=False, indent=2), encoding='utf-8')
    staging.replace(receipt)

def signature(mesh, lod, section):
    # Cette API publique copie les buffers CPU présents dans l'éditeur. Son avis sur Allow CPU Access
    # concerne la conversion dans un build cuit. Les maillages de jeu conservent leurs données CPU par défaut.
    positions, indices, _, uvs, _ = u.ProceduralMeshLibrary.get_section_from_static_mesh(mesh, lod, section)
    if not positions or not indices or len(indices) % 3 or len(uvs) != len(positions):
        raise RuntimeError(f'Géométrie ou UV illisibles sur {mesh.get_name()}, LOD {lod}, section {section}')
    corners = [struct.pack('<5f', p.x, p.y, p.z, uv.x, uv.y) for p, uv in zip(positions, uvs)]
    triangles = []
    for i in range(0, len(indices), 3):
        a,b,c = (corners[indices[i+j]] for j in range(3))
        triangles.append(min(a+b+c, b+c+a, c+a+b))
    return {'triangles': len(triangles), 'xyz_uv0_winding_sha256': hashlib.sha256(b''.join(sorted(triangles))).hexdigest()}

def sections(mesh, lod, label_only=False):
    materials = slots(mesh)
    result = {}
    for i in range(mesh.get_num_sections(lod)):
        slot, mat = materials[editor.get_lod_material_slot(mesh, lod, i)]
        if label_only and slot != 'm_label':
            continue
        result[slot] = signature(mesh, lod, i)
        result[slot]['material'] = mat.get_path_name()
    return result

try:
    u.AssetRegistryHelpers.get_asset_registry().wait_for_completion()
    verify_shelf()
    u.log('MARKET_LOD_AUDIT_EDITOR extraction des positions/UV render via buffers CPU éditeur')
    for key in OBJECTS:
        for layer in ('CorpsRayon', 'LiquideRayon'):
            mesh = u.EditorAssetLibrary.load_asset(ART + 'SM_ME_' + key + '_' + layer)
            before = sections(mesh, 0)
            report = candidate(key, layer, apply=True)
            after = sections(mesh, 0)
            if before != after:
                raise RuntimeError(f'Positions, UV ou matériau du LOD0 modifiés : {mesh.get_name()}')
            report['lod0'] = after
            report['screen_sizes'] = list(editor.get_lod_screen_sizes(mesh))
            report['uv_channels'] = [mesh.get_num_tex_coords(i) for i in range(3)]
            if layer == 'CorpsRayon':
                label = {'m_label': before['m_label']}
                for i in (1, 2):
                    if sections(mesh, i, label_only=True) != label:
                        raise RuntimeError(f'Positions, triangles, UV ou matériau imprimés modifiés : {mesh.get_name()} LOD{i}')
                report['label_xyz_uv0_identical_for_all_lods'] = True
            data['meshes'].append(report)
            persist()
            u.log('MARKET_LOD_MESH_OK ' + mesh.get_name() + ' ' + str(report['ue_triangles']))
    verify_shelf()
    if len(data['meshes']) != 16:
        raise RuntimeError('Couches de rayon manquantes')
    data['state'] = 'ok'
    persist()
    u.log('MARKET_LOD_16_READY')
except Exception:
    data['state'] = 'failed'
    data['error'] = traceback.format_exc()
    persist()
    raise
