"""Mesure des glyphes des films sur les quatre faces, en projection orthographique.

Le calcul lit les pixels des PNG et projette le contour de l'OBJ sur X ou Y.
Il n'emploie ni les longueurs d'arc ni la fonction de recalage du générateur.
"""
import numpy as np
from PIL import Image

from BuildPackFilmPrints import OUTPUT, PACKS, ROOT, film_rings


def ink(pixels, color, threshold=72):
    return np.linalg.norm(pixels.astype(float) - color, axis=2) < threshold


def box(mask, glyph, dx, dy):
    columns = np.flatnonzero(mask.any(axis=0))
    runs = np.split(columns, np.flatnonzero(np.diff(columns) > 1) + 1)
    span = np.arange(columns[0], columns[-1]+1) if glyph is None else runs[glyph]
    rows = np.flatnonzero(mask[:, span].any(axis=1))
    return len(span)*dx, (rows[-1]-rows[0]+1)*dy


def project(texture, geometry, center, half_width, rows):
    knots, levels, contours = geometry
    axis = 1 if center in (0., .5) else 0
    local_u = np.linspace(center - half_width, center + half_width, 501)
    segments = []
    for y in range(*rows):
        v = 1 - (y+.5)/texture.shape[0]
        hi = np.searchsorted(levels, v)
        t = (v-levels[hi-1])/(levels[hi]-levels[hi-1])
        axis_coords = (1-t)*contours[hi-1, :, axis] + t*contours[hi, :, axis]
        projected = np.interp(local_u % 1, knots, axis_coords)
        projected *= np.sign(projected[-1] - projected[0])
        if np.any(np.diff(projected) <= 0):
            raise ValueError(f'Projection ambiguë de la face U={center}')
        segments.append(projected)
    step = .004  # cm par échantillon horizontal
    horizontal = np.arange(max(q[0] for q in segments), min(q[-1] for q in segments), step)
    result = []
    for y, projected in zip(range(*rows), segments):
        x = (np.interp(horizontal, projected, local_u) % 1)*texture.shape[1] - .5
        left = np.floor(x).astype(int)
        frac = (x-left)[:, None]
        result.append((1-frac)*texture[y, left % texture.shape[1]] +
                      frac*texture[y, (left+1) % texture.shape[1]])
    height_cm = (contours[-1, 0, 2] - contours[0, 0, 2])/(levels[-1]-levels[0])
    return np.stack(result), step, height_cm/texture.shape[0]


def check_digit_ground(texture, geometry, center, mineral):
    y = 565 if mineral else 570
    color = np.array([15., 20., 28. if mineral else 30.])
    pixels, dx, _ = project(texture, geometry, center, .09, (y-3, y+22))
    dark = ink(pixels[3:20], color, threshold=25)
    columns = np.flatnonzero(dark.any(axis=0))
    # 0,10 cm correspond à cinq pixels du dessin à plat, au-delà de l'anti-alias.
    margin = round(.10 / dx)
    region = pixels[:, columns[0]-margin:columns[-1]+margin+1]
    guard = pixels[:, columns[-1]+margin-3:columns[-1]+margin+1]
    if mineral:
        # Un chiffre sur blanc, bords antialiasés compris, reste sur la droite
        # RGB qui relie l'encre au papier. Un résidu vert révèle une fuite du fond.
        alpha = np.clip(np.sum((region-255.)*(color-255.), axis=2) /
                        np.sum((color-255.)**2), 0., 1.)
        residual = np.max(abs(region - (255. + alpha[:, :, None]*(color-255.))))
        if residual > 2. or np.min(guard) < 251:
            raise ValueError(f'Cartouche minéral trop court ou teinté à U={center}')
    linear = lambda rgb: np.where(rgb <= .04045, rgb / 12.92, ((rgb+.055)/1.055)**2.4)
    weights = np.array([.2126, .7152, .0722])
    contrast = np.min((linear(guard/255.) @ weights + .05)/(linear(color/255.) @ weights + .05))
    if contrast < 4.5:
        raise ValueError(f'Contraste des derniers chiffres insuffisant à U={center}')
    print(f'  marge droite 0,10 cm ; contraste minimal {contrast:.2f}:1')


def check_faces(folder, mesh, stem):
    art = ROOT / folder
    name = stem + '_BaseColor.png'
    original = np.array(Image.open(art / name).convert('RGB'))
    corrected = np.array(Image.open(OUTPUT / name).convert('RGB'))
    geometry = film_rings(art / (mesh + '.obj'))
    mineral = 'Minerale' in stem
    front = (('E', 0), ('titre', None), (446, 507), [255, 255, 255]) if mineral else (
        ('E', -1), ('titre', None), (470, 527), [12, 56, 116])
    for center, face in ((0., '-X'), (.5, '+X'), (.25, '-Y'), (.75, '+Y')):
        side = center in (.25, .75)
        metric, whole, rows, color = (('6', 13), ('en-tête', None), (390, 425), [255, 255, 255]) if side else front
        flat_center = 512 if side else 1024
        width = 228 if side else 289
        # Le même filtrage bilinéaire et le même seuil de couleur permettent de
        # comparer le contour antialiasé d'une petite lettre au dessin à plat.
        xs = np.arange(flat_center-width, flat_center+width, .1)
        i = np.floor(xs).astype(int)
        frac = (xs-i)[None, :, None]
        flat = ink((1-frac)*original[rows[0]:rows[1], i] +
                   frac*original[rows[0]:rows[1], i+1], color)
        masks = [(flat, .1, 1)]
        for texture in (original, corrected):
            pixels, dx, dy = project(texture, geometry, center, .13 if side else .148, rows)
            mask = ink(pixels, color)
            masks.append((mask, dx, dy))
        for letter, glyph in (metric, whole):
            ratios = []
            for mask, dx, dy in masks:
                w, h = box(mask, glyph, dx, dy)
                ratios.append(w/h)
            error = abs(ratios[2]/ratios[0] - 1)
            print(f'{stem} {face} {letter} W/H flat={ratios[0]:.3f} original={ratios[1]:.3f} '
                  f'corrected={ratios[2]:.3f} error={100*error:.2f}%')
            if error > .03:
                raise ValueError(f'Proportions de {letter} sur {face}')
        if mask[:, :4].any() or mask[:, -4:].any():
            raise ValueError(f'Imprimé coupé sur {face}')
        if side:
            barcode, _, _ = project(corrected, geometry, center, .09, (466, 592))
            dark = ink(barcode, [15, 20, 28], threshold=22)
            if not dark.any() or dark[:, :4].any() or dark[:, -4:].any():
                raise ValueError(f'Code-barres absent ou coupé sur {face}')
            check_digit_ground(corrected, geometry, center, mineral)
    original_mask = np.array(Image.open(art / (stem + '_Opacity.png')).convert('L'))
    new_mask = np.array(Image.open(OUTPUT / (stem + '_Opacity.png')).convert('L'))
    expected_delta = np.zeros(original_mask.shape, dtype=np.int16)
    expected_delta[370:721] = 20
    if not np.array_equal(new_mask.astype(np.int16)-original_mask, expected_delta):
        raise ValueError(f'Masque modifié en dehors des 351 lignes d’encre de {stem}')


if __name__ == '__main__':
    for folder, mesh, stem, _ in PACKS:
        check_faces(folder, mesh, stem)
