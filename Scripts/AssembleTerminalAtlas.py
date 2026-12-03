"""Assemble the two 3x3 product grids from BuildTerminalStudio.py renders (Pillow)."""
from pathlib import Path
import argparse

from PIL import Image, ImageChops, ImageFilter

CELL = 256
COUNT = 9


def normalized_mask(filename):
    channel = Image.open(filename).convert('RGB').getchannel('G')
    low = channel.getpixel((0, 0))
    high = channel.getextrema()[1]
    if high <= low + 8:
        raise ValueError(f'Empty studio pass: {filename}')
    return channel.point(lambda x: max(0, min(255, round((x-low)*255/(high-low)))))


def build(directory, output):
    atlas = Image.new('RGBA', (CELL * 6, CELL * 3))
    for i in range(COUNT):
        matte = normalized_mask(directory / f'{i}-matte.png')
        visible = matte.point(lambda x: 255 if x > 90 else 0).getbbox()
        if not visible:
            raise ValueError(f'Empty silhouette for product {i}')
        x0, y0, x1, y1 = visible
        size = max(x1-x0, y1-y0) * 1.12
        cx, cy = (x0+x1)/2, (y0+y1)/2
        crop = tuple(round(v) for v in (cx-size/2, cy-size/2, cx+size/2, cy+size/2))
        lit = Image.open(directory / f'{i}-lit.png').convert('RGB')
        lit.putalpha(matte)
        wire = normalized_mask(directory / f'{i}-wire.png')
        contour = ImageChops.subtract(matte.filter(ImageFilter.MaxFilter(5)),
                                      matte.filter(ImageFilter.MinFilter(5)))
        wire = ImageChops.lighter(wire.point(lambda n: round(n*.72)), contour)
        schematic = Image.new('RGBA', lit.size, (147, 195, 220, 0))
        schematic.putalpha(wire)
        for half, image in enumerate((lit, schematic)):
            tile=image.crop(crop).resize((CELL, CELL), Image.Resampling.LANCZOS)
            atlas.paste(tile, ((i % 3 + half * 3) * CELL, (i // 3) * CELL))
    output.parent.mkdir(parents=True, exist_ok=True)
    atlas.save(output, optimize=True)


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('directory', type=Path)
    args.add_argument('output', type=Path)
    opts = args.parse_args()
    build(opts.directory, opts.output)
