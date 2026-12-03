"""Draw the 15 register key legends without a font dependency."""
from math import hypot
from struct import pack
from zlib import compress, crc32

SEGMENTS = {
    "a": ((-.24, -.36), (.24, -.36)), "b": ((.26, -.31), (.26, -.05)),
    "c": ((.26, .05), (.26, .31)), "d": ((-.24, .36), (.24, .36)),
    "e": ((-.26, .05), (-.26, .31)), "f": ((-.26, -.31), (-.26, -.05)),
    "g": ((-.24, 0), (.24, 0)),
}
DIGITS = ["abcdef", "bc", "abdeg", "abcdg", "bcfg", "acdfg", "acdefg", "abc", "abcdefg", "abcdfg"]
MARKS = {
    ".": [((0, .30), (0, .33))],
    "X": [((-.22, -.26), (.22, .26)), ((.22, -.26), (-.22, .26))],
    "<": [((-.30, 0), (-.04, -.24)), ((-.30, 0), (-.04, .24)), ((-.30, 0), (.28, 0))],
    "V": [((-.27, .02), (-.08, .23)), ((-.08, .23), (.29, -.25))],
}
KEYS = ("1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "00", "X", "<", "V", "")


def strokes(key):
    if key in MARKS:
        return MARKS[key]
    result = []
    for i, char in enumerate(key):
        for segment in DIGITS[int(char)]:
            # The physical keys are wider than tall.
            sx = .38 if len(key) == 2 else .58
            offset = (i - .5) * .32 if len(key) == 2 else 0
            result.append(tuple((sx * x + offset, y) for x, y in SEGMENTS[segment]))
    return result


def distance(px, py, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = min(1., max(0., ((px - a[0]) * dx + (py - a[1]) * dy) / (dx * dx + dy * dy)))
    return hypot(px - a[0] - t * dx, py - a[1] - t * dy)


def write_atlas(path):
    cell = 64
    size = 4 * cell
    paths = [strokes(k) for k in KEYS]
    rows = bytearray()
    for y in range(size):
        rows.append(0)
        for x in range(size):
            shape = paths[(y // cell) * 4 + x // cell]
            px, py = ((coord % cell + .5) / cell - .5 for coord in (x, y))
            d = min((distance(px, py, a, b) for a, b in shape), default=1.)
            rows.append(round(255 * min(1., max(0., (.041 - d) * cell + .5))))
    def chunk(tag, data):
        return pack(">I", len(data)) + tag + data + pack(">I", crc32(tag + data))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", pack(">IIBBBBB", size, size, 8, 0, 0, 0, 0))
                     + chunk(b"IDAT", compress(rows, 9)) + chunk(b"IEND", b""))
