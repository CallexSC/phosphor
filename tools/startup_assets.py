"""Local use only. Approved adaptations of mainframed/Hackers-Plymouth.

Artwork redistribution remains unresolved. No automatic discovery or download.
"""
from hashlib import sha256
from pathlib import Path
from struct import pack
from zlib import crc32

MOVIES = (
    ("crashoverride", "crash", 26, "a0c56e6db52d054b14c28a52c1fe0fcc2e9aafdda79cf5ee07232ab12c7a5ec1"),
    ("cerealkiller", "cereal", 12, "0231a8ef658b795528a1e6a4f248361f643d97108b2edaddf42a2e21f2b6ff9d"),
)


def source(directory, stem, digest):
    from PIL import Image
    path = Path(directory) / f"{stem}_640x172_4bit.gif"
    if sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Unapproved source for {stem}")
    with Image.open(path) as gif:
        if gif.size != (640, 172) or not 1 <= gif.n_frames <= 128:
            raise ValueError(stem)
        for i in range(gif.n_frames):
            gif.seek(i)
            if gif.disposal_method != 1:
                raise ValueError(stem)
            yield gif.info["duration"], gif.convert("RGB")


def sources(directory):
    for stem, prefix, _, digest in MOVIES:
        for i, (_, rgb) in enumerate(source(directory, stem, digest)):
            yield f"{prefix}{i:02}", rgb


def compress(data):
    """LSB-first LZW. Symbols 0..15 are colours, 16 retains a pixel.
    Reset implicitly after emitting with a full dictionary. No end marker.
    """
    table = {}
    code = data[0]
    out = bytearray()
    bits = pending = 0

    def emit():
        nonlocal bits, pending
        pending |= code << bits
        bits += (31 + len(table)).bit_length()
        while bits >= 8:
            out.append(pending & 255)
            pending >>= 8
            bits -= 8

    for symbol in data[1:]:
        key = (code << 5) | symbol
        if key in table:
            code = table[key]
            continue
        emit()
        if len(table) == 4096 - 32:
            table.clear()
        else:
            table[key] = 32 + len(table)
        code = symbol
    emit()
    if bits:
        out.append(pending)
    return bytes(out)


def encode(frames, palette, still):
    count = len(frames)
    total = sum(ms for ms, _ in frames)
    if not 0 <= still < count <= 128 or len(palette) > 16 or total > 60000:
        raise ValueError("Invalid movie metadata")
    header = pack("<4sHHHHI16H", b"PLZ1", 640, 172, count, still, total,
                  *palette, *([0] * (16 - len(palette))))
    entries = bytearray()
    payload = bytearray()
    for i, (ms, pixels) in enumerate(frames):
        if not 1 <= ms <= 5000 or len(pixels) != 640 * 172:
            raise ValueError("Invalid frame")
        blob = compress(pixels)
        delta = False
        if i % 4:
            previous = frames[i-1][1]
            diff = compress(bytes(16 if a == b else a for a, b in zip(pixels, previous)))
            if len(diff) < len(blob):
                blob, delta = diff, True
        offset = len(header) + count * 12 + len(payload)
        entries.extend(pack("<IIHH", offset, len(blob), ms, delta))
        payload.extend(blob)
    movie = header + entries + payload
    return movie + pack("<I", crc32(movie))


def frames(directory):
    for stem, prefix, still, digest in MOVIES:
        palette = {}
        sequence = []
        for ms, rgb in source(directory, stem, digest):
            colors = rgb.getcolors(16)
            if not colors:
                raise ValueError(stem)
            for _, (r, g, b) in sorted(colors):
                color = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
                palette.setdefault((r, g, b), color)
            if len(palette) > 16:
                raise ValueError("Shared palette exceeded")
            indices = {color: i for i, color in enumerate(palette)}
            sequence.append((ms, bytes(map(indices.__getitem__, rgb.get_flattened_data()))))
        yield prefix, encode(sequence, list(palette.values()), still)
