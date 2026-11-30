"""Tests for tools/build_channel.py (M30): IMET header generation and Wii/vWii staging."""

import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import build_channel  # noqa: E402


def make_u8(files: dict[str, bytes]) -> bytes:
    """A U8 archive with one level of folders, e.g. {"meta/icon.bin": b"..."}."""
    folders: dict[str, list[tuple[str, bytes]]] = {}
    for path, data in files.items():
        folder, name = path.split("/", 1)
        folders.setdefault(folder, []).append((name, data))
    names = bytearray(b"\x00")  # root name
    nodes: list[tuple[int, int, int, int]] = []  # type, name offset, data offset / parent, size / next
    blobs: list[tuple[int, bytes]] = []
    nodes.append((1, 0, 0, 0))  # root, size patched below
    for folder, entries in folders.items():
        dir_index = len(nodes)
        nodes.append((1, len(names), 0, 0))
        names += folder.encode() + b"\x00"
        for name, data in entries:
            blobs.append((len(nodes), data))
            nodes.append((0, len(names), 0, len(data)))
            names += name.encode() + b"\x00"
        nodes[dir_index] = (1, nodes[dir_index][1], 0, len(nodes))
    nodes[0] = (1, 0, 0, len(nodes))
    header_size = len(nodes) * 12 + len(names)
    data_offset = (0x20 + header_size + 31) & ~31
    out = bytearray(data_offset)
    cursor = data_offset
    for index, data in blobs:
        t, name_off, _, size = nodes[index]
        nodes[index] = (t, name_off, cursor, size)
        out += data
        pad = (-len(out)) % 32
        out += b"\x00" * pad
        cursor = len(out)
    struct.pack_into(">IIII", out, 0, 0x55AA382D, 0x20, header_size, data_offset)
    for i, (t, name_off, a, b) in enumerate(nodes):
        struct.pack_into(">III", out, 0x20 + i * 12, (t << 24) | name_off, a, b)
    out[0x20 + len(nodes) * 12:0x20 + len(nodes) * 12 + len(names)] = names
    return bytes(out)


BANNER = {"meta/icon.bin": b"I" * 40, "meta/banner.bin": b"B" * 100, "meta/sound.bin": b"S" * 7}


class BuildChannelTest(unittest.TestCase):
    def test_imet_header_has_valid_magic_and_md5(self):
        imet = build_channel.build_imet_header("newlauncher", (40, 100, 7))
        self.assertEqual(len(imet), build_channel.IMET_SIZE)
        self.assertEqual(imet[0x40:0x44], b"IMET")
        self.assertEqual(struct.unpack_from(">III", imet, 0x4C), (40, 100, 7))
        self.assertTrue(build_channel.verify_imet_header(imet))
        corrupt = bytearray(imet)
        corrupt[0x60] ^= 0xFF
        self.assertFalse(build_channel.verify_imet_header(bytes(corrupt)))

    def test_banner_sizes_come_from_the_u8_archive(self):
        self.assertEqual(build_channel.banner_sizes(make_u8(BANNER)), (40, 100, 7))
        with self.assertRaises(ValueError):
            build_channel.banner_sizes(make_u8({"meta/icon.bin": b"I", "meta/banner.bin": b"B"}))  # no sound.bin
        with self.assertRaises(ValueError):
            build_channel.banner_sizes(b"not a u8 archive at all, just text")

    def test_stage_channel_writes_banner_and_manifest(self):
        with tempfile.TemporaryDirectory() as d:
            tmp = Path(d)
            dol = tmp / "forwarder.dol"
            dol.write_bytes(b"\x00" * 0x200)
            banner = tmp / "banner.arc"
            u8 = make_u8(BANNER)
            banner.write_bytes(u8)
            out = tmp / "staged"
            manifest_path = build_channel.stage_channel("wii", dol, out, banner_u8=banner)
            data = json.loads(manifest_path.read_text(encoding="utf-8"))
            self.assertEqual(data["title_id"], "00010001554E4C41")
            self.assertEqual(data["fourcc"], "UNLA")
            self.assertEqual(data["target"], "wii")
            app = (out / "00000000.app").read_bytes()
            self.assertTrue(build_channel.verify_imet_header(app))
            self.assertEqual(app[build_channel.IMET_SIZE:], u8)  # IMET header followed by the banner archive
            self.assertEqual(struct.unpack_from(">III", app, 0x4C), (40, 100, 7))

    def test_stage_channel_refuses_inputs_that_would_give_a_broken_channel(self):
        with tempfile.TemporaryDirectory() as d:
            tmp = Path(d)
            dol = tmp / "forwarder.dol"
            dol.write_bytes(b"\x00" * 0x200)
            banner = tmp / "banner.arc"
            banner.write_bytes(make_u8(BANNER))
            out = tmp / "staged"
            # Without a banner archive, 00000000.app would be a bare header: never stage that.
            with self.assertRaises(ValueError):
                build_channel.stage_channel("wii", dol, out, banner_u8=None)
            self.assertFalse((out / "00000000.app").exists())
            with self.assertRaises(ValueError):
                build_channel.stage_channel("gc", dol, out, banner_u8=banner)
            bad_dol = tmp / "tiny.dol"
            bad_dol.write_bytes(b"\x00" * 16)
            with self.assertRaises(ValueError):
                build_channel.stage_channel("vwii", bad_dol, out, banner_u8=banner)
            incomplete = tmp / "incomplete.arc"
            incomplete.write_bytes(make_u8({"meta/icon.bin": b"I"}))
            with self.assertRaises(ValueError):
                build_channel.stage_channel("wii", dol, out, banner_u8=incomplete)


if __name__ == "__main__":
    unittest.main()
