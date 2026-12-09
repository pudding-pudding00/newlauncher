"""Prüft das vom Host-Test geschriebene ZIP (ZipWriter, M26) mit Pythons zipfile."""

import os
import pathlib
import subprocess
import tempfile
import unittest
import zipfile

BUILD_HOST = pathlib.Path(__file__).resolve().parents[2] / "build" / "host"
SAMPLE = BUILD_HOST / "zip_writer_sample.zip"


def _find_host_tests_binary() -> pathlib.Path | None:
    for name in ("nl_host_tests", "nl_host_tests.exe"):
        cand = BUILD_HOST / name
        if cand.is_file():
            return cand
    return None


class ZipCompatTest(unittest.TestCase):
    def _verify_sample(self, path: pathlib.Path) -> None:
        with zipfile.ZipFile(path) as z:
            self.assertIsNone(z.testzip())
            self.assertEqual(z.namelist(), ["rivo-save.ini", "a/b.bin", "c.raw"])
            self.assertEqual(z.read("a/b.bin"), b"Spielstand " * 100)
            self.assertEqual(z.read("c.raw"), bytes(5000))
            self.assertEqual(z.getinfo("a/b.bin").compress_type, zipfile.ZIP_DEFLATED)
            self.assertEqual(z.getinfo("a/b.bin").date_time, (2025, 11, 26, 0, 0, 0))

    def test_sample_opens_in_zipfile(self):
        if SAMPLE.exists():
            self._verify_sample(SAMPLE)
            return
        host_bin = _find_host_tests_binary()
        if host_bin is None:
            self.skipTest("Host-Tests noch nicht gebaut/gelaufen")
        with tempfile.TemporaryDirectory() as tmp:
            out = pathlib.Path(tmp) / "zip_writer_sample.zip"
            env = {**os.environ, "NL_ZIP_SAMPLE_OUT": str(out)}
            subprocess.run(
                [str(host_bin), "-tc=ZipWriter: Beispiel*"],
                check=True,
                env=env,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            self._verify_sample(out)


if __name__ == "__main__":
    unittest.main()
