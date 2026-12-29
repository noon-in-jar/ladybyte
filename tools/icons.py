"""Generate platform icon files from one project PNG without external packages."""
import json
from pathlib import Path
import struct
import zlib


ICON_KEYS = ("image", "windows", "mac", "linux", "android", "ios", "web")


def _chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def _read_png(path):
    data = Path(path).read_bytes()
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise ValueError("icons.image must be a PNG")
    pos, width, height, depth, color, compression, filtering, interlace = 8, 0, 0, 0, 0, 0, 0, 0
    compressed = bytearray()
    while pos < len(data):
        if pos + 12 > len(data):
            raise ValueError("icons.image has a truncated PNG chunk")
        size = struct.unpack_from(">I", data, pos)[0]
        if size > len(data) - pos - 12:
            raise ValueError("icons.image has a truncated PNG chunk")
        kind, payload = data[pos + 4:pos + 8], data[pos + 8:pos + 8 + size]
        expected_crc = struct.unpack_from(">I", data, pos + size + 8)[0]
        if zlib.crc32(kind + payload) != expected_crc:
            raise ValueError("icons.image has an invalid PNG checksum")
        pos += size + 12
        if kind == b"IHDR":
            width, height, depth, color, compression, filtering, interlace = struct.unpack(">IIBBBBB", payload)
        elif kind == b"IDAT":
            compressed.extend(payload)
        elif kind == b"IEND":
            break
    if not width or width != height or width > 4096 or depth != 8 or color not in (2, 6) or compression or filtering or interlace:
        raise ValueError("icons.image must be a square, non-interlaced 8-bit RGB or RGBA PNG (max 4096x4096)")
    channels = 3 if color == 2 else 4
    stride = width * channels
    try:
        raw = zlib.decompress(compressed)
    except zlib.error as error:
        raise ValueError("icons.image has invalid PNG image data") from error
    if len(raw) != (stride + 1) * height:
        raise ValueError("icons.image has an invalid PNG image size")
    pixels, previous, offset = bytearray(), bytearray(stride), 0
    for _ in range(height):
        filt = raw[offset]
        row = bytearray(raw[offset + 1:offset + 1 + stride]); offset += stride + 1
        for i in range(stride):
            a = row[i - channels] if i >= channels else 0
            b = previous[i]
            c = previous[i - channels] if i >= channels else 0
            if filt == 1: row[i] = (row[i] + a) & 255
            elif filt == 2: row[i] = (row[i] + b) & 255
            elif filt == 3: row[i] = (row[i] + ((a + b) // 2)) & 255
            elif filt == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                row[i] = (row[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
            elif filt != 0: raise ValueError("icons.image has an unsupported PNG filter")
        pixels.extend(row); previous = row
    rgba = bytearray(width * height * 4)
    if channels == 4: rgba[:] = pixels
    else:
        for i in range(width * height): rgba[i * 4:i * 4 + 3] = pixels[i * 3:i * 3 + 3]; rgba[i * 4 + 3] = 255
    return width, rgba


def _png(size, source_size, pixels):
    out = bytearray()
    for y in range(size):
        sy = (y + .5) * source_size / size - .5
        y0 = max(0, min(source_size - 1, int(sy))); y1 = min(source_size - 1, y0 + 1); fy = max(0, sy - y0)
        out.append(0)
        for x in range(size):
            sx = (x + .5) * source_size / size - .5
            x0 = max(0, min(source_size - 1, int(sx))); x1 = min(source_size - 1, x0 + 1); fx = max(0, sx - x0)
            for c in range(4):
                a = pixels[(y0 * source_size + x0) * 4 + c] * (1 - fx) + pixels[(y0 * source_size + x1) * 4 + c] * fx
                b = pixels[(y1 * source_size + x0) * 4 + c] * (1 - fx) + pixels[(y1 * source_size + x1) * 4 + c] * fx
                out.append(round(a * (1 - fy) + b * fy))
    header = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", header) + _chunk(b"IDAT", zlib.compress(out, 9)) + _chunk(b"IEND", b"")


def _write_set(source, root):
    width, pixels = _read_png(source)
    cache = {}
    def image(size):
        if size not in cache: cache[size] = _png(size, width, pixels)
        return cache[size]
    root = Path(root)
    # Web favicons, pinned tab fallback, and installable PWA icons.
    web = root / "web"; web.mkdir(parents=True, exist_ok=True)
    for size in (16, 32, 180, 192, 512): (web / f"icon-{size}.png").write_bytes(image(size))
    ico_images = [(size, image(size)) for size in (16, 24, 32, 48, 64, 128, 256)]
    header_size = 6 + 16 * len(ico_images); offset = header_size; entries = bytearray()
    for size, data in ico_images:
        entries.extend(struct.pack("<BBBBHHII", 0 if size == 256 else size, 0 if size == 256 else size, 0, 0, 1, 32, len(data), offset)); offset += len(data)
    (root / "windows.ico").write_bytes(struct.pack("<HHH", 0, 1, len(ico_images)) + entries + b"".join(data for _, data in ico_images))
    (web / "favicon.ico").write_bytes((root / "windows.ico").read_bytes())
    # macOS ICNS PNG chunks.
    types = {16:b"icp4", 32:b"icp5", 64:b"icp6", 128:b"ic07", 256:b"ic08", 512:b"ic09", 1024:b"ic10"}
    chunks = [types[n] + struct.pack(">I", len(image(n)) + 8) + image(n) for n in types]
    (root / "macos.icns").write_bytes(b"icns" + struct.pack(">I", 8 + sum(map(len, chunks))) + b"".join(chunks))
    for density, size in (("mdpi", 48), ("hdpi", 72), ("xhdpi", 96), ("xxhdpi", 144), ("xxxhdpi", 192)):
        dest = root / "android" / f"mipmap-{density}"; dest.mkdir(parents=True, exist_ok=True); (dest / "ic_launcher.png").write_bytes(image(size))
    ios = root / "ios" / "AppIcon.appiconset"; ios.mkdir(parents=True, exist_ok=True)
    (ios / "icon-1024.png").write_bytes(image(1024))
    (ios / "Contents.json").write_text(json.dumps({"images":[{"filename":"icon-1024.png","idiom":"universal","platform":"ios","size":"1024x1024"}],"info":{"author":"ladybyte","version":1}}, separators=(",", ":")))
    linux = root / "linux"; linux.mkdir(parents=True, exist_ok=True); (linux / "icon.png").write_bytes(image(512))
    return image


def settings(value, root):
    if not value:
        return None
    if not isinstance(value, dict) or not set(value) <= set(ICON_KEYS):
        raise ValueError("[icons] accepts image plus windows, mac, linux, android, ios and web overrides")
    base = Path(root).resolve()
    result = {}
    for key, name in value.items():
        if not isinstance(name, str) or not name:
            raise ValueError(f"icons.{key} must be a project-relative path")
        path = Path(name)
        if path.is_absolute() or ".." in path.parts or not path.parts:
            raise ValueError(f"icons.{key} must be a project-relative path")
        raw = Path(root) / path
        if any(part.is_symlink() for part in (raw, *raw.parents) if part != base):
            raise ValueError(f"Missing or unsafe icon asset: {path}")
        source = raw.resolve()
        if not source.exists() or not source.is_relative_to(base):
            raise ValueError(f"Missing or unsafe icon asset: {path}")
        if source.is_dir() and any(child.is_symlink() or not child.resolve().is_relative_to(base)
                                   for child in source.rglob("*")):
            raise ValueError(f"Missing or unsafe icon asset: {path}")
        if key == "image":
            if not source.is_file():
                raise ValueError("icons.image must be a PNG file")
            _read_png(source)
        elif key == "android":
            # The manifest references @mipmap/ic_launcher. Both ordinary
            # density-specific raster icons and adaptive/vector XML are valid.
            if not source.is_dir() or not any(
                file.is_file() and file.parent.parent == source
                and (file.parent.name == "mipmap" or file.parent.name.startswith("mipmap-"))
                and file.name in {"ic_launcher.png", "ic_launcher.webp", "ic_launcher.jpg", "ic_launcher.xml"}
                for file in source.rglob("ic_launcher.*")
            ):
                raise ValueError("icons.android must be an Android res directory containing mipmap*/ic_launcher resources")
        elif key == "ios":
            if not source.is_dir() or not (source / "Contents.json").is_file():
                raise ValueError("icons.ios must be an AppIcon.appiconset directory containing Contents.json")
            try:
                contents = json.loads((source / "Contents.json").read_text(encoding="utf-8"))
                images = contents["images"]
                if not isinstance(images, list) or not all(isinstance(item, dict) for item in images):
                    raise ValueError("expected images array")
                files = [item["filename"] for item in images if "filename" in item]
                if not files or any(
                    not isinstance(name, str) or not name or Path(name).name != name
                    or "/" in name or "\\" in name or not (source / name).is_file()
                    for name in files
                ):
                    raise ValueError("expected existing icon image filenames in the catalog")
            except (OSError, KeyError, TypeError, ValueError) as error:
                raise ValueError(f"icons.ios has invalid Contents.json: {error}") from error
        elif not source.is_file():
            raise ValueError(f"icons.{key} must be a file")
        else:
            suffix = source.suffix.lower()
            expected = {"windows": {".ico"}, "mac": {".icns"}, "linux": {".png"},
                        "web": {".png", ".ico"}}[key]
            if suffix not in expected:
                raise ValueError(f"icons.{key} must use one of these formats: {', '.join(sorted(expected))}")
            if suffix == ".png":
                _read_png(source)
        result[key] = str(source)
    return result


def generate(source, root):
    return _write_set(source, root)


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.source, args.output)
