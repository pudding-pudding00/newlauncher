"""Local Wii / vWii channel (UNLA, 00010001-554E4C41) asset & staging tool (M30).

Generates 100% original IMET banner header (00000000.app) and local Wii/vWii WAD staging
metadata without ever committing WADs, third-party Nintendo banners, or the Wii Common Key.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
from pathlib import Path

TITLE_ID_STR = "00010001554E4C41"
TITLE_FOURCC = "UNLA"
IMET_SIZE = 0x600
U8_MAGIC = 0x55AA382D
BANNER_FILES = ("meta/icon.bin", "meta/banner.bin", "meta/sound.bin")


def _u8_files(u8: bytes) -> dict[str, int]:
    """Map every file path in a U8 archive to its size. ValueError if the archive is malformed."""
    if len(u8) < 0x20:
        raise ValueError("banner archive is too small for a U8 header")
    magic, root_off, _header_size, _data_off = struct.unpack_from(">IIII", u8, 0)
    if magic != U8_MAGIC:
        raise ValueError("banner archive is not a U8 archive")
    if root_off + 12 > len(u8):
        raise ValueError("U8 root node lies outside the archive")
    root_type, _, count = struct.unpack_from(">III", u8, root_off)
    if root_type >> 24 != 1 or count == 0 or root_off + count * 12 > len(u8):
        raise ValueError("U8 root node is invalid")
    names_off = root_off + count * 12

    def name_at(off: int) -> str:
        start = names_off + off
        end = u8.find(b"\x00", start)
        if start >= len(u8) or end < 0:
            raise ValueError("U8 node name lies outside the archive")
        return u8[start:end].decode("ascii")

    files: dict[str, int] = {}
    dirs: list[tuple[int, str]] = [(count, "")]  # (index after the directory's last node, path prefix)
    for i in range(1, count):
        while dirs and i >= dirs[-1][0]:
            dirs.pop()
        if not dirs:
            raise ValueError("U8 node tree is inconsistent")
        type_name, offset, size = struct.unpack_from(">III", u8, root_off + i * 12)
        path = dirs[-1][1] + name_at(type_name & 0xFFFFFF)
        kind = type_name >> 24
        if kind == 1:
            if size <= i or size > dirs[-1][0]:
                raise ValueError(f"U8 directory {path} has an invalid extent")
            dirs.append((size, path + "/"))
        elif kind == 0:
            if offset + size > len(u8):
                raise ValueError(f"U8 file {path} lies outside the archive")
            files[path] = size
        else:
            raise ValueError(f"U8 node {path} has an unknown type")
    return files


def banner_sizes(u8: bytes) -> tuple[int, int, int]:
    """Sizes of meta/icon.bin, meta/banner.bin and meta/sound.bin in a banner U8 archive (IMET order)."""
    files = _u8_files(u8)
    missing = [name for name in BANNER_FILES if name not in files]
    if missing:
        raise ValueError(f"banner archive lacks {', '.join(missing)}")
    return files[BANNER_FILES[0]], files[BANNER_FILES[1]], files[BANNER_FILES[2]]


def build_imet_header(title: str = "newlauncher", sizes: tuple[int, int, int] = (0, 0, 0)) -> bytes:
    """Build a valid 0x600-byte IMET banner header with UTF-16BE localized titles and MD5.

    sizes are the icon.bin, banner.bin and sound.bin sizes of the banner archive that follows the header.
    """
    buf = bytearray(IMET_SIZE)
    buf[0x40:0x44] = b"IMET"
    struct.pack_into(">II", buf, 0x44, 0x00000600, 0x00000003)
    struct.pack_into(">III", buf, 0x4C, *sizes)
    encoded = title.encode("utf-16-be")[:82]
    # 10 language slots, 84 bytes each, starting at 0x5C.
    for lang_idx in range(10):
        off = 0x5C + lang_idx * 84
        buf[off:off + len(encoded)] = encoded
    # MD5 over bytes [0x40..0x600) with the MD5 field at [0x5F0..0x600) zeroed.
    digest = hashlib.md5(bytes(buf[0x40:0x600])).digest()
    buf[0x5F0:0x600] = digest
    return bytes(buf)


def verify_imet_header(data: bytes) -> bool:
    if len(data) < IMET_SIZE or data[0x40:0x44] != b"IMET":
        return False
    want = data[0x5F0:0x600]
    tmp = bytearray(data[0x40:0x600])
    tmp[0x5F0 - 0x40:0x600 - 0x40] = b"\x00" * 16
    return hashlib.md5(bytes(tmp)).digest() == want


def stage_channel(
    target: str,
    dol_path: Path,
    out_dir: Path,
    title: str = "newlauncher",
    banner_u8: Path | None = None,
) -> Path:
    """Stage UNLA channel contents (00000000.app + forwarder.dol + manifest.json) locally.

    banner_u8 is the channel's own banner U8 archive (meta/icon.bin, meta/banner.bin, meta/sound.bin).
    00000000.app is the IMET header followed by that archive; a bare header would give a channel without
    a banner, so staging refuses to run without one. Every input is checked before anything is written.
    """
    if target not in ("wii", "vwii"):
        raise ValueError(f"unsupported target: {target} (expected 'wii' or 'vwii')")
    if banner_u8 is None:
        raise ValueError("a banner U8 archive (--banner) is required; 00000000.app needs it after the IMET header")
    if not dol_path.is_file():
        raise FileNotFoundError(f"forwarder DOL not found: {dol_path}")
    dol_bytes = dol_path.read_bytes()
    if len(dol_bytes) < 0x100:
        raise ValueError(f"invalid DOL (too small): {dol_path}")
    if not banner_u8.is_file():
        raise FileNotFoundError(f"banner archive not found: {banner_u8}")
    banner_bytes = banner_u8.read_bytes()
    sizes = banner_sizes(banner_bytes)

    out_dir.mkdir(parents=True, exist_ok=True)
    imet = build_imet_header(title, sizes)
    (out_dir / "00000000.app").write_bytes(imet + banner_bytes)
    (out_dir / "forwarder.dol").write_bytes(dol_bytes)
    manifest = {
        "title_id": TITLE_ID_STR,
        "fourcc": TITLE_FOURCC,
        "target": target,
        "title": title,
        "dol_sha256": hashlib.sha256(dol_bytes).hexdigest(),
        "imet_md5": imet[0x5F0:0x600].hex(),
        "banner_sha256": hashlib.sha256(banner_bytes).hexdigest(),
        "warning": "Verify console target (Wii vs vWii) and BootMii NAND backup before installing any WAD.",
    }
    manifest_path = out_dir / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return manifest_path


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--target", choices=["wii", "vwii"], required=True)
    p.add_argument("--dol", type=Path, required=True)
    p.add_argument("--banner", type=Path, required=True, help="banner U8 archive (meta/icon.bin, banner.bin, sound.bin)")
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--title", default="newlauncher")
    args = p.parse_args(argv)
    try:
        manifest = stage_channel(args.target, args.dol, args.out, args.title, banner_u8=args.banner)
    except (OSError, ValueError) as e:
        print(f"build_channel error: {e}", file=sys.stderr)
        return 2
    print(f"Staged UNLA ({args.target}) channel -> {manifest}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
