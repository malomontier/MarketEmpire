"""Recalage métrique des deux imprimés de film à partir des OBJ et PNG livrés.

Exécuter avec Python, NumPy et Pillow. Les quatre panneaux sont centrés sur
les faces de l'OBJ. Les pixels des inscriptions gardent l'échelle verticale
du dessin. L'espace supplémentaire du tour est réparti entre les motifs.
"""
from pathlib import Path
import argparse

import numpy as np
from PIL import Image


ROOT = Path(__file__).resolve().parents[1] / 'ArtDirection/SourceAssets/Reassort'
OUTPUT = ROOT / 'ImpressionsPacks'
SIZE = (4096, 1024)
PACKS = (
    ('EauSourcePack/Pack', 'SM_Pack6_EauDeSource_50cl', 'T_Pack6_Film',
     ((390, 425, 172), (469, 527, 283), (540, 578, 221))),
    ('Livraison20261201/Minerale', 'SM_Pack6_EauMinerale_50cl', 'T_Pack6_EauMinerale_Film',
     ((390, 425, 162), (446, 507, 237), (515, 548, 90), (663, 703, 212))),
)
# 1/4 et 3/4 du tour portent le second en-tête et le code-barres, chiffres inclus.
SIDE_MARKS = ((390, 425, 221), (457, 603, 164))


def film_rings(path):
    positions = [None]
    coords = [None]
    rings = {}
    film = False
    for line in path.read_text(encoding='utf-8-sig').splitlines():
        if line.startswith('v '):
            positions.append(tuple(map(float, line.split()[1:4])))
        elif line.startswith('vt '):
            coords.append(tuple(map(float, line.split()[1:3])))
        elif line.startswith('usemtl '):
            film = line.split()[1] == 'M_ShrinkWrap_Film'
        elif film and line.startswith('f '):
            for corner in line.split()[1:]:
                vertex, tex, *_ = corner.split('/')
                u, v = coords[int(tex)]
                if .2 < v < .73:
                    rings.setdefault(v, {})[u] = positions[int(vertex)]
    levels, contours = [], []
    for v, ring in sorted(rings.items()):
        us, points = zip(*sorted(ring.items()))
        points = np.array(points)
        if us[0] != 0 or us[-1] != 1 or not np.allclose(points[0], points[-1]):
            raise ValueError(f'Tour de film ouvert dans {path} à V={v}')
        if levels and not np.array_equal(knots, us):
            raise ValueError(f'Anneaux incompatibles dans {path}')
        knots = np.array(us)
        levels.append(v)
        contours.append(points)
    if len(levels) < 3 or levels[0] >= 1 - 721/1024 or levels[-1] <= 1 - 370/1024:
        raise ValueError(f'Hauteur de bande non couverte dans {path}')
    return knots, np.array(levels), np.array(contours)


def protected_radius(y, marks):
    # La transition quitte les aplats de texte en douceur pour retrouver le
    # tracé continu des vagues. À l'intérieur d'un motif, l'échelle vaut 1.
    radius = 0.
    for first, last, extent in marks:
        t = max(0., 1 - max(first - y, y - last, 0) / 24.)
        radius = max(radius, extent * t*t*(3 - 2*t))
    return radius


def extend_mineral_barcode(base):
    # Le cartouche livré s'arrête à X=581 ; les chiffres finissent à X=614.
    # Le second panneau reprend le même dessin 1024 pixels plus loin.
    ink = np.array([15., 20., 28.])
    grounds = np.array([[22., 74., 44.], [242., 246., 243.], [138., 168., 148.]])
    for offset in (0, 1024):
        x = np.arange(582, 623) + offset
        pixels = base[460:594, x].astype(float)
        # La vague comporte trois périodes dans la demi-circonférence. Sur la
        # hauteur des chiffres, les trois positions ci-dessous n'ont pas d’encre.
        original_ground = np.median([base[460:594, (x+shift) % 2048]
                                     for shift in (-341, 341, 683)], axis=0)
        delta = ink - grounds
        coverage = np.clip(np.sum((pixels[:, :, None, :] - grounds) * delta, axis=3) /
                           np.sum(delta**2, axis=1), 0., 1.)
        fitted = grounds + coverage[:, :, :, None] * delta
        residual = np.sum((pixels[:, :, None, :] - fitted)**2, axis=3)
        # Favoriser la phase voisine uniquement lorsque plusieurs fonds
        # expliquent un bord antialiasé à l'arrondi du PNG près.
        preferred = np.argmin(np.sum((original_ground[:, :, None, :]-grounds)**2, axis=3), axis=2)
        residual[np.arange(len(pixels))[:, None], np.arange(len(x)), preferred] -= 1.
        selected = np.argmin(residual, axis=2)
        alpha = np.take_along_axis(coverage, selected[:, :, None], axis=2)
        # Seules les lignes des chiffres contiennent de l'encre dans cette extension.
        alpha[:565-460] = 0.
        alpha[582-460:] = 0.
        base[460:594, x] = np.rint(255. + alpha*(ink-255.)).astype(np.uint8)


def make_print(folder, mesh, stem, front_marks):
    art = ROOT / folder
    base = np.array(Image.open(art / (stem + '_BaseColor.png')).convert('RGB'))
    mask = np.array(Image.open(art / (stem + '_Opacity.png')).convert('L'))
    if base.shape != (1024, 2048, 3) or mask.shape != (1024, 2048):
        raise ValueError(f'Format de livraison inconnu pour {stem}')
    # Les plis transparents du masque varient latéralement hors du bandeau.
    # La couleur y est uniforme. Dans le bandeau l'opacité est constante.
    if not (np.all(mask[370:721] == 235) and np.all(base[:370] == base[0, 0])
            and np.all(base[721:] == base[0, 0])):
        raise ValueError(f'Le masque {stem} doit être recalé avec son imprimé')
    if stem == 'T_Pack6_EauMinerale_Film':
        extend_mineral_barcode(base)
    knots, levels, contours = film_rings(art / (mesh + '.obj'))
    distances = np.linalg.norm(np.diff(contours[:, :, :2], axis=1), axis=2)
    arcs = np.pad(np.cumsum(distances, axis=1), ((0, 0), (1, 0)))
    height_cm = (contours[-1, 0, 2] - contours[0, 0, 2]) / (levels[-1] - levels[0])
    px_per_cm = base.shape[0] / height_cm
    out = np.empty((SIZE[1], SIZE[0], 3), dtype=np.uint8)
    out[:] = base[0, 0]
    sample_u = (np.arange(SIZE[0]) + .5) / SIZE[0]
    centers = np.linspace(0., 1., 5)
    for y in range(370, 721):
        v = 1 - (y + .5) / SIZE[1]
        hi = np.searchsorted(levels, v)
        t = (v - levels[hi-1]) / (levels[hi] - levels[hi-1])
        arc = ((1-t)*arcs[hi-1] + t*arcs[hi]) * px_per_cm
        physical, drawing = [], []
        front = protected_radius(y, front_marks)
        side = protected_radius(y, SIDE_MARKS)
        for n, u in enumerate(centers):
            center = np.interp(u, knots, arc)
            radius = side if n % 2 else front
            offsets = [0.] if radius == 0 else [-radius, radius]
            for offset in offsets:
                # Inclure les deux moitiés de l'imprimé à cheval sur la couture.
                if (n == 0 and offset < 0) or (n == 4 and offset > 0):
                    continue
                physical.append(center + offset)
                drawing.append(u * base.shape[1] + offset)
        # Fermeture circulaire avec le même pas métrique de part et d'autre.
        if front > 0:
            physical = [0.] + physical + [arc[-1]]
            drawing = [0.] + drawing + [float(base.shape[1])]
        if min(np.diff(physical)) <= 0 or min(np.diff(drawing)) <= 0:
            raise ValueError(f'Chevauchement des impressions à la ligne {y}')
        x = np.interp(np.interp(sample_u, knots, arc), physical, drawing) - .5
        left = np.floor(x).astype(int)
        frac = (x - left)[:, None]
        out[y] = np.rint((1-frac)*base[y, left % base.shape[1]] +
                         frac*base[y, (left+1) % base.shape[1]]).astype(np.uint8)
    # L'encre opaque évite que les six manchons intérieurs se superposent au
    # titre du pack. Les deux bordures et les plis hors impression sont conservés.
    mask[370:721] = 255
    return {'BaseColor': Image.fromarray(out), 'Opacity': Image.fromarray(mask)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Vérifier les pixels du dérivé existant')
    args = parser.parse_args()
    if not args.check:
        OUTPUT.mkdir(parents=True, exist_ok=True)
    for folder, mesh, stem, marks in PACKS:
        for suffix, image in make_print(folder, mesh, stem, marks).items():
            path = OUTPUT / f'{stem}_{suffix}.png'
            if args.check:
                with Image.open(path) as existing:
                    if not np.array_equal(existing, image):
                        raise ValueError(f'Impression périmée : {path}')
            else:
                image.save(path)
            print(path)


if __name__ == '__main__':
    main()
