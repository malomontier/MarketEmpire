"""Importe les atlas du film sur place et vérifie leurs usages dans les deux packs."""
import hashlib
import json
from pathlib import Path
import struct
import sys

import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / 'Scripts'))
from ArchiveOptics import A, ART, FILMS, FILM_MASTER, M, check, film_mask_node, input_node, instance_name, load, match, slots


SOURCE = PROJECT / 'ArtDirection/SourceAssets/Reassort'
FILES = {
    'EauSourcePack6': ('ImpressionsPacks/T_Pack6_Film_BaseColor.png',
                       'ImpressionsPacks/T_Pack6_Film_Opacity.png'),
    'EauMineralePack6': ('ImpressionsPacks/T_Pack6_EauMinerale_Film_BaseColor.png',
                         'ImpressionsPacks/T_Pack6_EauMinerale_Film_Opacity.png'),
}


def source_md5(texture):
    # UTexture exposes the importer's own hash, including after a fresh editor load.
    data = u.AssetRegistryHelpers.create_asset_data(texture)
    sources = json.loads(data.get_tag_value('AssetImportData') or '[]')
    return sources[0]['FileMD5'].lower() if len(sources) == 1 else ''


def source_size(texture):
    # UTexture2D writes GetImportedSize() here, even while the GPU data is compiling.
    size = u.AssetRegistryHelpers.create_asset_data(texture).get_tag_value('Dimensions')
    return tuple(int(axis) for axis in size.split('x'))


def texture_from_print(path, name, mask, apply):
    content = path.read_bytes()
    check(content[:8] == b'\x89PNG\r\n\x1a\n', str(path))
    size = struct.unpack_from('>II', content, 16)
    digest = hashlib.md5(content).hexdigest()
    package = ART + name
    tex = load(name) if A.does_asset_exist(package) else None
    current_source = Path(tex.get_editor_property('asset_import_data').get_first_filename()) if tex else None
    current = tex and current_source.resolve() == path.resolve() and source_md5(tex) == digest
    if not current:
        check(apply, name + ' doit être réimportée depuis ' + str(path))
        task = u.AssetImportTask()
        for key, value in dict(filename=str(path), destination_path=ART.rstrip('/'), destination_name=name,
                               automated=True, replace_existing=True, replace_existing_settings=False, save=False).items():
            task.set_editor_property(key, value)
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        imported = task.get_objects()
        tex = load(name)
        check(isinstance(tex, u.Texture2D) and tex in imported, 'Import de ' + package)
    actual_path = Path(tex.get_editor_property('asset_import_data').get_first_filename())
    match(actual_path.resolve(), path.resolve(), name + ' source de réimport')
    match(source_md5(tex), digest, name + ' MD5 des données importées')
    match(source_size(tex), size, name + ' dimensions importées du PNG')
    settings = {'srgb': not mask}
    if mask:
        settings['compression_settings'] = u.TextureCompressionSettings.TC_MASKS
    else:
        settings['mip_gen_settings'] = u.TextureMipGenSettings.TMGS_SHARPEN4
    changed = False
    for prop, expected in settings.items():
        if tex.get_editor_property(prop) != expected:
            check(apply, name + ' ' + prop)
            tex.set_editor_property(prop, expected)
            changed = True
    if not current or changed:
        check(A.save_loaded_asset(tex, only_if_is_dirty=False), 'Enregistrement ' + name)
    u.log(f'MARKET_PACK_PRINT_TEXTURE {name} file={path.name} size={size} md5={digest}')
    return tex


def textures(key, apply):
    color, mask = [texture_from_print(SOURCE / src, name, index == 1, apply)
                   for index, (src, name) in enumerate(zip(FILES[key], FILMS[key]))]
    # La couleur et le masque utilisent toute la largeur en UV normalisés.
    match(source_size(color)[1], source_size(mask)[1], key + ' hauteur du bandeau')
    return color, mask


def existing_optics_film(key, fallback):
    name = instance_name('Film' + key)
    return load(name) if A.does_asset_exist(ART + name) else fallback


def verify_meshes(key, color, mask):
    original = load('SM_ME_' + key)
    part = load(original.get_name() + '_FilmRayon')
    slot = 'm_shrinkwrap_film'
    full_film = dict(slots(original))[slot]
    match(slots(part), [(slot, full_film)], part.get_name() + ' affectations')
    material = full_film.get_base_material()
    for param, prop, texture in [('Print', 'BASE_COLOR', color), ('Mask', 'OPACITY', mask)]:
        expr = (film_mask_node(material) if param == 'Mask' and material.get_name() == FILM_MASTER
                else input_node(material, prop))
        check(isinstance(expr, u.MaterialExpressionTextureSample), key + ' ' + prop)
        match(expr.get_editor_property('const_coordinate'), 0, key + ' canal UV')
        # A connected Coordinates input would replace UV0, even when ConstCoordinate is zero.
        check(not any(M.get_inputs_for_material_expression(material, expr)), key + ' coordonnées personnalisées')
        if isinstance(full_film, u.MaterialInstanceConstant):
            match(str(expr.get_editor_property('parameter_name')), param, key + ' ' + prop)
            assigned = M.get_material_instance_texture_parameter_value(full_film, param)
        else:
            assigned = expr.get_editor_property('texture')
        match(assigned, texture, key + ' ' + prop)
    u.log(f'MARKET_PACK_PRINT_SLOTS {original.get_name()} {part.get_name()} {full_film.get_name()}')


def run(mode):
    check(mode in ('apply', 'verify'), mode)
    for key in FILES:
        verify_meshes(key, *textures(key, mode == 'apply'))
    u.log(f'MARKET_PACK_PRINTS_OK mode={mode} textures=4 meshes=4')


if __name__ == '__main__':
    run(sys.argv[1] if len(sys.argv) > 1 else 'verify')
