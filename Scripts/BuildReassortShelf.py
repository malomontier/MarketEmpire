"""Build the shelf's native materials from original, deterministic paint and metal maps."""
import math
from pathlib import Path
import random
import struct
import zlib

import unreal

ROOT = '/Game/MarketEmpire/Art/Reassort'
TEX = ROOT + '/Shelf'
SRC = Path(unreal.Paths.project_saved_dir()).resolve() / 'ReassortShelfSources'
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
ASSETS = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
S = 1024


def clip(v):
    return min(255, max(0, round(v)))


def png(path, rgb):
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))
    rows = bytearray()
    for y in range(S):
        rows.append(0)
        rows.extend(rgb[y * S * 3:(y + 1) * S * 3])
    path.write_bytes(b'\x89PNG\r\n\x1a\n' +
                     chunk(b'IHDR', struct.pack('>2I5B', S, S, 8, 2, 0, 0, 0)) +
                     chunk(b'IDAT', zlib.compress(rows, 5)) + chunk(b'IEND', b''))


def make_maps(key, color, roughness, mode, seed):
    maps = {channel: SRC / f'T_{key}_{channel}.png' for channel in ('Base', 'Roughness', 'Normal')}
    if all(f.is_file() for f in maps.values()):
        return maps

    rng = random.Random(seed)
    grain = [rng.random() - .5 for _ in range(S * S)]
    brush = [rng.random() - .5 for _ in range(S)]
    wear = [0.] * (S * S)
    for _ in range(84 if mode != 'paper' else 24):
        x, y = rng.randrange(S), rng.randrange(S)
        length = rng.randrange(3, 54)
        intensity = rng.uniform(.04, .42)
        for t in range(length):
            wear[((y + (t // 9)) % S) * S + (x + t) % S] += intensity * math.sin(math.pi * t / length)

    albedo, rough = bytearray(), bytearray()
    height = []
    for y in range(S):
        for x in range(S):
            i = y * S + x
            grain_i, wear_i = grain[i], wear[i]
            radius = math.hypot((x % 24) - 12, (y % 24) - 12)
            pore = max(0., min(1., (4.4 - radius) * .85)) if mode == 'perforated' else 0.
            rim = max(0., 1. - abs(radius - 4.7) / 1.1) if mode == 'perforated' else 0.
            soft = 1.15 * math.sin(2 * math.pi * x / S) + .77 * math.cos(2 * math.pi * y / S)
            shift = 4 * grain_i + 1.7 * soft + 12 * wear_i - 53 * pore + 13 * rim
            if mode == 'brushed':
                shift += 11 * brush[y]
            if mode == 'paper':
                # Small graphic bars read as a shelf card without inventing a fixed price.
                if x < 82 and 52 < y < S - 52:
                    shift -= 102
                if 150 < x < 680 and (170 < y < 201 or 378 < y < 404):
                    shift -= 126
                if 490 < y < 650 and 159 < x < 585 and (x // 10) % 4 in (0, 1):
                    shift -= 102
            albedo.extend(clip(c + shift) for c in color)
            value = clip(255 * roughness + 18 * grain_i - 54 * wear_i + 42 * pore + (21 * brush[y] if mode == 'brushed' else 0.))
            rough.extend((value, value, value))
            height.append(.048 * grain_i + .12 * wear_i - .57 * pore + .19 * rim + (.09 * brush[y] if mode == 'brushed' else 0.))

    normal = bytearray()
    for y in range(S):
        above, below = ((y - 1) % S) * S, ((y + 1) % S) * S
        row = y * S
        for x in range(S):
            nx = height[row + ((x - 1) % S)] - height[row + ((x + 1) % S)]
            ny = height[above + x] - height[below + x]
            nz = 1. / math.sqrt(1 + nx * nx + ny * ny)
            normal.extend((clip(127.5 * (1 + nx * nz)), clip(127.5 * (1 + ny * nz)), clip(127.5 * (1 + nz))))
    for channel, data in [('Base', albedo), ('Roughness', rough), ('Normal', normal)]:
        png(maps[channel], data)
    return maps


def save(item):
    if not ASSETS.save_loaded_asset(item, only_if_is_dirty=False):
        raise RuntimeError(f'Shelf PBR save failed: {item.get_path_name()}')


def import_texture(file, channel):
    path = f'{TEX}/{file.stem}'
    if ASSETS.does_asset_exist(path):
        texture = ASSETS.load_asset(path)
    else:
        task = unreal.AssetImportTask()
        for key, value in {'filename': str(file), 'destination_path': TEX,
                           'automated': True, 'replace_existing': False, 'save': False}.items():
            task.set_editor_property(key, value)
        TOOLS.import_asset_tasks([task])
        textures = [asset for asset in task.get_objects() if isinstance(asset, unreal.Texture2D)]
        if len(textures) != 1:
            raise RuntimeError(f'Unreal texture import failed: {file}')
        texture = textures[0]
    texture.set_editor_property('srgb', channel == 'Base')
    compression = {'Base': unreal.TextureCompressionSettings.TC_DEFAULT,
                   'Roughness': unreal.TextureCompressionSettings.TC_MASKS,
                   'Normal': unreal.TextureCompressionSettings.TC_NORMALMAP}
    texture.set_editor_property('compression_settings', compression[channel])
    save(texture)
    return texture


def new_material(key, textures, metal, tile):
    path = f'{ROOT}/M_{key}'
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)
    m = TOOLS.create_asset(f'M_{key}', ROOT, unreal.Material, unreal.MaterialFactoryNew())
    if not m:
        raise RuntimeError(f'Cannot create {path}')
    uv = MEL.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -700, 0)
    uv.set_editor_property('u_tiling', float(tile))
    uv.set_editor_property('v_tiling', float(tile))
    for i, (channel, prop, sampler, output) in enumerate((
        ('Base', unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, ''),
        ('Roughness', unreal.MaterialProperty.MP_ROUGHNESS, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, 'R'),
        ('Normal', unreal.MaterialProperty.MP_NORMAL, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, ''),
    )):
        node = MEL.create_material_expression(m, unreal.MaterialExpressionTextureSample, -420, i * 240)
        node.set_editor_property('texture', textures[channel])
        node.set_editor_property('sampler_type', sampler)
        if not MEL.connect_material_expressions(uv, '', node, 'UVs'):
            raise RuntimeError(f'Cannot connect UVs for {key} {channel}')
        if not MEL.connect_material_property(node, output, prop):
            raise RuntimeError(f'Cannot connect {key} {channel} to material')
    node = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -340, 730)
    node.set_editor_property('r', float(metal))
    if not MEL.connect_material_property(node, '', unreal.MaterialProperty.MP_METALLIC):
        raise RuntimeError(f'Cannot connect {key} metallic')
    MEL.recompile_material(m)
    save(m)
    return m


def main():
    SRC.mkdir(parents=True, exist_ok=True)
    ASSETS.make_directory(TEX)
    definitions = (
        ('RayonMetalPeint', (90, 92, 83), .56, 'paint', 731, 0., 1.),
        ('RayonRail', (112, 111, 101), .42, 'brushed', 941, .78, 1.),
        ('RayonFond', (96, 95, 85), .58, 'perforated', 337, 0., 1.),
        ('RayonEtiquette', (238, 224, 193), .74, 'paper', 112, 0., 1.),
    )
    for key, color, rough, mode, seed, metal, tile in definitions:
        maps = make_maps(key, color, rough, mode, seed)
        textures = {channel: import_texture(file, channel) for channel, file in maps.items()}
        new_material(key, textures, metal, tile)
    unreal.log('MARKET_REASSORT_SHELF_PBR_READY materials=4 textures=12')


if __name__ == '__main__':
    main()

