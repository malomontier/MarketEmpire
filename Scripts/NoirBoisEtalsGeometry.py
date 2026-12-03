"""Prépare l'OBJ de travail des étals en centimètres avec ancrages et grain métriques."""
from collections import defaultdict, namedtuple
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'ArtDirection/SourceAssets/NoirBois/Etals'
MODEL_NAMES = {
    'SM_Gondole_Rayon_120cm': 'SM_NB_Gondole',
    'SM_Frigo_Vitrine_Boissons': 'SM_NB_Frigo',
    'SM_Etal_Bois_FruitsLegumes': 'SM_NB_EtalFruitsLegumes',
    'SM_Palette_Europe_Promo': 'SM_NB_PalettePromo',
}
SLOTS = {
    'M_Oak_Wood': 'M_NB_CheneClair', 'M_Matte_Black': 'M_NB_NoirMat',
    'M_Brushed_Anthracite': 'M_NB_Anthracite', 'M_PriceRail_Black': 'M_NB_RailNoir',
    'M_Header_Sign': 'M_NB_EnseigneRayon', 'M_Fridge_Canopy': 'M_NB_EnseigneFrigo',
    'M_Promo_Sign': 'M_NB_AffichePromo', 'M_Glass_Door': 'MI_ME_Optique_VitreFrigo',
}
SIGNS = {'M_Header_Sign', 'M_Fridge_Canopy', 'M_Promo_Sign'}
HINGES = {'SM_NB_FrigoPorteYNeg': (29.1, -48.25, 28.), 'SM_NB_FrigoPorteYPos': (29.1, 48.25, 28.)}
Corner = namedtuple('Corner', 'point uv normal')


def read_obj(path):
    arrays = {'v': [], 'vt': [], 'vn': []}
    sections = defaultdict(list)
    for line in path.read_text(encoding='utf-8-sig').splitlines():
        key, _, value = line.partition(' ')
        if key in arrays:
            arrays[key].append(tuple(map(float, value.split())))
        elif key == 'usemtl':
            slot = value.strip()
        elif key == 'f':
            indices = [tuple(int(i) - 1 for i in t.split('/')) for t in value.split()]
            if len(indices) != 4:
                raise ValueError(f'{path.name}: face non quadrangulaire')
            sections[slot].append([Corner(arrays['v'][p], arrays['vt'][t], arrays['vn'][n]) for p, t, n in indices])
    return sections


def bounds(faces):
    points = [c.point for f in faces for c in f]
    return tuple(tuple(op(axis) for axis in zip(*points)) for op in (min, max))


def oak_uv(faces):
    # Un parallélépipède par planche dans les OBJ fournis. Le grain du PNG suit U.
    if len(faces) % 6:
        raise ValueError('Les planches ne sont plus formées de six faces')
    for index in range(0, len(faces), 6):
        board = faces[index:index + 6]
        lo, hi = bounds(board)
        axes = sorted(range(3), key=lambda a: hi[a] - lo[a], reverse=True)
        offset = ((index // 6 * .381966) % 1., (index // 6 * .618034) % 1.)
        for face in board:
            normal_axis = max(range(3), key=lambda a: abs(face[0].normal[a]))
            u, v = (a for a in axes if a != normal_axis)
            yield [c._replace(uv=(offset[0] + (c.point[u] - lo[u]) * .015,
                                 offset[1] + (c.point[v] - lo[v]) * .015)) for c in face]


def remap_frame(box, ylo, yhi):
    lo, hi = bounds(box)
    faces = []
    for face in box:
        changed = []
        for c in face:
            x, y, z = c.point
            if y not in (lo[1], hi[1]):
                raise ValueError('Cadre de porte non rectangulaire')
            changed.append(c._replace(point=(x, ylo if y == lo[1] else yhi, z)))
        faces.append(changed)
    return faces


def fridge_parts(sections):
    leaves = [{}, {}]
    frame = sections['M_Matte_Black']
    if len(frame) != 90:
        raise ValueError('Géométrie du caisson modifiée')
    sections['M_Matte_Black'] = frame[:60]
    panes = sections.pop('M_Glass_Door')
    handles = sections.pop('M_Brushed_Anthracite')
    for side, leaf in enumerate(leaves):
        # Garder une seule interface optique double face, entre les deux peaux d'archive.
        front, = [f for f in panes[side * 6:side * 6 + 6] if f[0].normal[0] == 1.]
        leaf['M_Glass_Door'] = [[c._replace(point=(29.1, *c.point[1:])) for c in front]]
        side_limits = ((-46.5, -2.), (-2., 0.)) if side == 0 else ((2., 46.5), (0., 2.))
        # Le montant central et les traverses étaient communs aux deux portes fermées.
        leaf_frame = frame[60 + 6 * side:66 + 6 * side]
        leaf_frame += remap_frame(frame[72:78], *side_limits[1])
        leaf_frame += remap_frame(frame[78:84], *side_limits[0])
        leaf_frame += remap_frame(frame[84:90], *side_limits[0])
        leaf['M_Matte_Black'] = leaf_frame
        leaf['M_Brushed_Anthracite'] = handles[side * 6:side * 6 + 6]
    return dict(zip(HINGES, leaves))


def models():
    result = {}
    for source_name, name in MODEL_NAMES.items():
        sections = read_obj(SOURCE / (source_name + '.obj'))
        sections['M_Oak_Wood'] = list(oak_uv(sections['M_Oak_Wood']))
        for slot in SIGNS.intersection(sections):
            # Depuis +X en UE, la droite de l'observateur correspond à -Y.
            sections[slot] = [[c._replace(uv=(1. - c.uv[0], c.uv[1])) for c in f] for f in sections[slot]]
        result[name] = sections
        if name == 'SM_NB_Frigo':
            result.update(fridge_parts(sections))
    for name, sections in result.items():
        origin = HINGES.get(name, (0., 0., 0.))
        yield name, {SLOTS[slot]: [[c._replace(point=tuple(round(a - b, 5) for a, b in zip(c.point, origin)))
                                    for c in face] for face in faces] for slot, faces in sections.items()}


def write_obj(folder, name, model):
    folder.mkdir(parents=True, exist_ok=True)
    geometry, groups = [], []
    index = 1
    for slot, faces in model.items():
        groups.extend(('g ' + slot, 'usemtl ' + slot))
        for face in faces:
            indices = []
            for corner in face:
                x, y, z = corner.point
                nx, ny, nz = corner.normal
                s, t = corner.uv
                # FbxFactory lit l'OBJ droitier et réfléchit Y à l'entrée dans UE.
                geometry.extend((f'v {x} {-y} {z}', f'vt {s:.7f} {t:.7f}', f'vn {nx} {-ny} {nz}'))
                indices.append(f'{index}/{index}/{index}')
                index += 1
            groups.append('f ' + ' '.join(reversed(indices)))
    obj = folder / (name + '.obj')
    obj.with_suffix('.mtl').write_text(''.join(f'newmtl {slot}\nKd 0.5 0.5 0.5\nillum 2\n\n' for slot in model), encoding='ascii')
    obj.write_text('\n'.join(['mtllib ' + name + '.mtl', 'o ' + name, *geometry, 's off', *groups]) + '\n', encoding='ascii')
    return obj
