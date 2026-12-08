"""Fernsteuerung des laufenden newlaunchers über TCP 4300 (M20): Deployment und Fehlersuche vom PC aus.

    python tools/wii_remote.py --host <IP> start [--dol PATH]       # per wiiload mit --remote starten (HBC muss laufen)
    python tools/wii_remote.py --host <IP> hello | state | games | log
    python tools/wii_remote.py --host <IP> shot bild.png            # Screenshot (XFB, YUYV → PNG)
    python tools/wii_remote.py --host <IP> key a [frames]           # Tasten: up,down,left,right,a,b,minus,plus,one,two,home,gc_*
    python tools/wii_remote.py --host <IP> launch <spielschlüssel>
    python tools/wii_remote.py --host <IP> put <lokal> <wii-pfad>   # nur <gerät>:/apps/newlauncher/… und den Datenordner
    python tools/wii_remote.py --host <IP> wad-files                # .wad-Dateien auf SD/USB auflisten
    python tools/wii_remote.py --host <IP> wad-inspect <wii-pfad>   # WAD-Metadaten + Sicherheitsprüfung
    python tools/wii_remote.py --host <IP> wad-titles <emunand|sysnand>
    python tools/wii_remote.py --host <IP> wad-upload <lokal.wad> [zielpfad]
    python tools/wii_remote.py --host <IP> wad-install <emunand|sysnand> <lokal-oder-wii-pfad> [--force-cios]
    python tools/wii_remote.py --host <IP> wad-uninstall <emunand|sysnand> <title-id-hex> [--force-cios]
    python tools/wii_remote.py --host <IP> wad-status
    python tools/wii_remote.py --host <IP> nand-backup [zielordner] # ISFS-NAND-Backup (EmuNAND-kompatibel)
    python tools/wii_remote.py --host <IP> update [--dol PATH]      # boot.dol auf die SD schreiben, dann neu starten
    python tools/wii_remote.py --host <IP> restart | exit
    python tools/wii_remote.py --host <IP> hbc-install [--dol PATH] # App-ZIP per wiiload an den HBC (der entpackt nach sd:/apps/)

Statt --host geht die Umgebungsvariable NL_WII_HOST. update und hbc-install schreiben auf die SD-Karte der Wii.
Protokoll: siehe src/core/remote_proto.hpp.
"""

from __future__ import annotations

import argparse
import os
import socket
import subprocess
import sys
import tempfile
import time
import zipfile
import zlib
from pathlib import Path

from deploy_dolphin import DIST_DIR, REPO_ROOT
from notices import REPO_ROOT as NOTICES_ROOT, write_notices
from pngfile import write_png

REMOTE_PORT = 4300
RELEASE_DOL = REPO_ROOT / "build/wii/newlauncher.dol"
WIILOAD_EXE = Path(r"C:\devkitPro\tools\bin\wiiload.exe")
APP_BOOT = "sd:/apps/newlauncher/boot.dol"


class RemoteError(Exception):
    pass


def parse_header(line: bytes) -> tuple[bool, int, str]:
    parts = line.decode("utf-8", "replace").rstrip("\r\n").split(" ", 2)
    if len(parts) < 2 or parts[0] not in ("OK", "ERR") or not parts[1].isdigit():
        raise RemoteError(f"unerwartete Antwort: {line[:80]!r}")
    return parts[0] == "OK", int(parts[1]), parts[2] if len(parts) > 2 else ""


def _clamp(v: float) -> int:
    return 0 if v < 0 else 255 if v > 255 else int(v + 0.5)


def yuyv_to_rgba(data: bytes, w: int, h: int) -> bytes:
    """XFB (Y0 U Y1 V je Pixelpaar, BT.601 Studio-Bereich) → RGBA."""
    if len(data) != w * h * 2 or w % 2:
        raise RemoteError(f"Framebuffer {len(data)} Bytes passt nicht zu {w}x{h}")
    out = bytearray(w * h * 4)
    o = 0
    for i in range(0, len(data), 4):
        y0, u, y1, v = data[i], data[i + 1] - 128, data[i + 2], data[i + 3] - 128
        for y in (y0, y1):
            c = 1.164 * (y - 16)
            out[o:o + 4] = bytes((_clamp(c + 1.596 * v), _clamp(c - 0.392 * u - 0.813 * v), _clamp(c + 2.017 * u), 255))
            o += 4
    return bytes(out)


class RemoteClient:
    def __init__(self, host: str, port: int = REMOTE_PORT, timeout: float = 30.0):
        try:
            self.sock = socket.create_connection((host, port), timeout=timeout)
        except OSError as e:
            raise RemoteError(f"keine Verbindung zu {host}:{port} ({e}). Läuft newlauncher mit --remote?") from e
        self.file = self.sock.makefile("rb")

    def __enter__(self) -> RemoteClient:
        return self

    def __exit__(self, *exc) -> None:
        self.close()

    def close(self) -> None:
        self.file.close()
        self.sock.close()

    def request(self, line: str, payload: bytes = b"") -> tuple[bool, str, bytes]:
        self.sock.sendall(line.encode("utf-8") + b"\n" + payload)
        head = self.file.readline()
        if not head:
            raise RemoteError("Verbindung geschlossen")
        ok, length, info = parse_header(head)
        data = self.file.read(length)
        if len(data) != length:
            raise RemoteError("Antwort unvollständig")
        return ok, info, data

    def call(self, line: str, payload: bytes = b"") -> tuple[str, bytes]:
        ok, info, data = self.request(line, payload)
        if not ok:
            raise RemoteError(f"{line.split(' ', 1)[0]}: {info}")
        return info, data

    def put(self, data: bytes, path: str) -> str:
        return self.call(f"PUT {len(data)} {zlib.crc32(data):08x} {path}", data)[0]

    def wad_put_file(self, local: Path, remote_path: str) -> str:
        size = local.stat().st_size
        crc = 0
        with local.open("rb") as f:
            while chunk := f.read(65536):
                crc = zlib.crc32(chunk, crc)
        header = f"WAD_PUT {size} {crc & 0xFFFFFFFF:08x} {remote_path}\n".encode("utf-8")
        self.sock.sendall(header)
        with local.open("rb") as f:
            while chunk := f.read(32768):
                self.sock.sendall(chunk)
        head = self.file.readline()
        if not head:
            raise RemoteError("Verbindung geschlossen")
        ok, length, info = parse_header(head)
        data = self.file.read(length)
        if len(data) != length:
            raise RemoteError("Antwort unvollständig")
        if not ok:
            raise RemoteError(f"WAD_PUT: {info}")
        return info

    def wait_wad_job(self, poll_sec: float = 0.5) -> tuple[str, str]:
        while True:
            _, data = self.call("WAD_STATUS")
            fields: dict[str, str] = {}
            for line in data.decode("utf-8", "replace").splitlines():
                if "\t" in line:
                    k, v = line.split("\t", 1)
                    fields[k] = v
            state = fields.get("state", "idle")
            if state != "running":
                return state, fields.get("message", "")
            time.sleep(poll_sec)


def build_hbc_zip(dol: Path, out: Path) -> None:
    """ZIP für den HBC-Empfang: nur apps/newlauncher/ (Nutzerdaten unter newlauncher/ bleiben unberührt)."""
    with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        z.write(dol, "apps/newlauncher/boot.dol")
        for name in ("meta.xml", "icon.png"):
            src = DIST_DIR / "apps/newlauncher" / name
            if src.is_file():
                z.write(src, f"apps/newlauncher/{name}")
        write_notices(NOTICES_ROOT, Path(tmp))
        for f in sorted(Path(tmp).iterdir()):
            z.write(f, f"apps/newlauncher/{f.name}")


def wiiload(path: Path, host: str, args: list[str]) -> int:
    env = dict(os.environ, WIILOAD=f"tcp:{host}")
    return subprocess.run([str(WIILOAD_EXE), str(path), *args], env=env).returncode


def _need_dol(dol: Path) -> Path:
    if not dol.is_file():
        raise RemoteError(f"DOL nicht gefunden: {dol} (python tools/build_wii.py)")
    return dol


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Fernsteuerung für newlauncher (M20)")
    parser.add_argument("--host", default=os.environ.get("NL_WII_HOST"), help="IP der Wii (sonst NL_WII_HOST)")
    parser.add_argument("--port", type=int, default=REMOTE_PORT)
    sub = parser.add_subparsers(dest="cmd", required=True)
    for name in ("hello", "state", "games", "log", "restart", "exit"):
        sub.add_parser(name)
    p = sub.add_parser("shot")
    p.add_argument("out", type=Path)
    p = sub.add_parser("key")
    p.add_argument("buttons")
    p.add_argument("frames", nargs="?", type=int)
    p = sub.add_parser("launch")
    p.add_argument("key")
    p = sub.add_parser("put")
    p.add_argument("local", type=Path)
    p.add_argument("remote")
    sub.add_parser("wad-files")
    sub.add_parser("wad-status")
    p = sub.add_parser("wad-inspect")
    p.add_argument("path")
    p = sub.add_parser("wad-titles")
    p.add_argument("target", choices=("emunand", "sysnand"))
    p = sub.add_parser("wad-upload")
    p.add_argument("local", type=Path)
    p.add_argument("remote", nargs="?")
    p = sub.add_parser("wad-install")
    p.add_argument("target", choices=("emunand", "sysnand"))
    p.add_argument("wad")
    p.add_argument("--remote-path", help="Destination path on Wii when uploading a local WAD")
    p.add_argument("--force-cios", action="store_true", help="Confirm cIOS slot (200-255) installation on SysNAND")
    p = sub.add_parser("wad-uninstall")
    p.add_argument("target", choices=("emunand", "sysnand"))
    p.add_argument("title_id")
    p.add_argument("--force-cios", action="store_true", help="Confirm cIOS slot (200-255) uninstallation on SysNAND")
    p = sub.add_parser("nand-backup")
    p.add_argument("dest", nargs="?", help="Destination folder on SD/USB (default: sd:/nand-backups/<timestamp>)")
    for name in ("update", "start", "hbc-install"):
        p = sub.add_parser(name)
        p.add_argument("--dol", type=Path, default=RELEASE_DOL)
    args = parser.parse_args(argv)
    if not args.host:
        parser.error("--host oder NL_WII_HOST fehlt")

    try:
        if args.cmd == "start":
            return wiiload(_need_dol(args.dol), args.host, ["--remote"])
        if args.cmd == "hbc-install":
            with tempfile.TemporaryDirectory() as tmp:
                z = Path(tmp) / "newlauncher.zip"
                build_hbc_zip(_need_dol(args.dol), z)
                return wiiload(z, args.host, [])
        with RemoteClient(args.host, args.port) as c:
            if args.cmd in ("hello", "state", "games", "log"):
                info, data = c.call(args.cmd.upper())
                if info:
                    print(info)
                sys.stdout.write(data.decode("utf-8", "replace"))
            elif args.cmd == "shot":
                info, data = c.call("SHOT")
                w, h, fmt = info.split(" ")
                if fmt != "yuyv":
                    raise RemoteError(f"Format {fmt} unbekannt")
                write_png(args.out, int(w), int(h), yuyv_to_rgba(data, int(w), int(h)))
                print(f"{args.out} ({w}x{h})")
            elif args.cmd == "key":
                c.call(f"KEY {args.buttons}" + (f" {args.frames}" if args.frames else ""))
            elif args.cmd == "launch":
                print(c.call(f"LAUNCH {args.key}")[0])
            elif args.cmd == "put":
                print(c.put(args.local.read_bytes(), args.remote))
            elif args.cmd in ("wad-files", "wad-status"):
                verb = "WAD_FILES" if args.cmd == "wad-files" else "WAD_STATUS"
                info, data = c.call(verb)
                if info:
                    print(info)
                sys.stdout.write(data.decode("utf-8", "replace"))
            elif args.cmd == "wad-inspect":
                info, data = c.call(f"WAD_INSPECT {args.path}")
                if info:
                    print(info)
                sys.stdout.write(data.decode("utf-8", "replace"))
            elif args.cmd == "wad-titles":
                info, data = c.call(f"WAD_TITLES {args.target}")
                if info:
                    print(info)
                sys.stdout.write(data.decode("utf-8", "replace"))
            elif args.cmd == "wad-upload":
                dest = args.remote or f"sd:/wad/{args.local.name}"
                print(f"{dest}: {c.wad_put_file(args.local, dest)} bytes")
            elif args.cmd == "wad-install":
                wad_path = args.wad
                local_candidate = Path(args.wad)
                if local_candidate.is_file():
                    wad_path = args.remote_path or f"sd:/wad/{local_candidate.name}"
                    uploaded = c.wad_put_file(local_candidate, wad_path)
                    print(f"Uploaded {wad_path} ({uploaded} bytes)")
                flag = " FORCE_CIOS" if args.force_cios else ""
                c.call(f"WAD_INSTALL {args.target}{flag} {wad_path}")
                state, msg = c.wait_wad_job()
                if state != "ok":
                    raise RemoteError(f"WAD_INSTALL failed: {msg}")
                print(f"OK: {msg}")
            elif args.cmd == "wad-uninstall":
                flag = " FORCE_CIOS" if args.force_cios else ""
                c.call(f"WAD_UNINSTALL {args.target} {args.title_id}{flag}")
                state, msg = c.wait_wad_job()
                if state != "ok":
                    raise RemoteError(f"WAD_UNINSTALL failed: {msg}")
                print(f"OK: {msg}")
            elif args.cmd == "nand-backup":
                cmd = f"NAND_BACKUP {args.dest}" if args.dest else "NAND_BACKUP"
                dest, _ = c.call(cmd)
                print(f"Started NAND backup -> {dest}")
                state, msg = c.wait_wad_job()
                if state != "ok":
                    raise RemoteError(f"NAND_BACKUP failed: {msg}")
                print(f"OK: {msg}")
            elif args.cmd == "update":
                c.put(_need_dol(args.dol).read_bytes(), APP_BOOT)
                print(f"{APP_BOOT} geschrieben, Neustart: {c.call('RESTART')[0]}")
            elif args.cmd in ("restart", "exit"):
                print(c.call(args.cmd.upper())[0])
    except RemoteError as e:
        print(f"Fehler: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
