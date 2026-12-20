"""Local use only. Approved adaptations of mainframed/Hackers-Plymouth.

Artwork redistribution remains unresolved. No automatic discovery or download.
"""
from hashlib import sha256
from itertools import groupby
from pathlib import Path
from struct import pack
from zlib import crc32

from PIL import Image

MOVIES = (
    ("crashoverride", "crash", 52, "a0c56e6db52d054b14c28a52c1fe0fcc2e9aafdda79cf5ee07232ab12c7a5ec1"),
    ("cerealkiller", "cereal", 25, "0231a8ef658b795528a1e6a4f248361f643d97108b2edaddf42a2e21f2b6ff9d"),
)


def sources(directory):
    for stem, prefix, count, digest in MOVIES:
        path = Path(directory) / f"{stem}_640x172_4bit.gif"
        if sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Unapproved source for {stem}")
        with Image.open(path) as gif:
            if gif.size != (640, 172) or gif.n_frames != count:
                raise ValueError(stem)
            for i in range(count):
                gif.seek(i)  # Pillow composites local rectangles onto the previous frame.
                if gif.info["duration"] != (80, 90, 80)[i % 3] or gif.disposal_method != 1:
                    raise ValueError(f"Unexpected timing or disposal for {stem}")
                yield f"{prefix}{i:02}", gif.convert("RGB")


def frames(directory):
    for name, rgb in sources(directory):
        indexed = rgb.convert("P", palette=Image.Palette.ADAPTIVE, colors=16)
        if indexed.convert("RGB").tobytes() != rgb.tobytes():
            raise ValueError(f"Palette loss in {name}")
        palette = bytes(indexed.getpalette()).ljust(48, b"\0")
        colors = []
        for i in range(0, 48, 3):
            r, g, b = palette[i:i+3]
            colors.append((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3))
        runs = bytearray()
        for index, group in groupby(indexed.tobytes()):
            remaining = len(list(group))
            while remaining:
                size = min(remaining, 255)
                runs.extend((size, index))
                remaining -= size
        picture = pack("<HHBBBBI16H", 640, 172, 1, 1, 16, 0, len(runs), *colors) + runs
        yield name, picture + pack("<I", crc32(picture))
