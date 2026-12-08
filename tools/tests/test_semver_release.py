import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import semver_release as sr


class SemverReleaseTest(unittest.TestCase):
    def test_parse_tag(self):
        self.assertEqual(sr.parse_tag("v0.2.0"), (0, 2, 0))
        self.assertEqual(sr.parse_tag("v1.12.3"), (1, 12, 3))
        self.assertIsNone(sr.parse_tag("dev-0.2.0"))
        self.assertIsNone(sr.parse_tag("v1.2"))

    def test_classify_bump(self):
        self.assertEqual(sr.classify_bump(["fix: typo", "chore: deps"]), "patch")
        self.assertEqual(sr.classify_bump(["fix: a", "feat(ui): new menu"]), "minor")
        self.assertEqual(sr.classify_bump(["feat!: breaking change"]), "major")
        self.assertEqual(sr.classify_bump(["chore: x\n\nBREAKING CHANGE: drop old format"]), "major")

    def test_compute_next_version(self):
        self.assertEqual(sr.compute_next_version((0, 2, 0), ["fix: bug"], (0, 2, 0)), (0, 2, 1))
        self.assertEqual(sr.compute_next_version((0, 2, 0), ["feat: scroll"], (0, 2, 1)), (0, 3, 0))
        self.assertEqual(sr.compute_next_version((0, 2, 0), ["feat!: new api"], (0, 2, 1)), (1, 0, 0))
        # Respects higher CMakeLists version floor.
        self.assertEqual(sr.compute_next_version((0, 2, 0), ["fix: bug"], (0, 5, 0)), (0, 5, 0))
        self.assertEqual(sr.compute_next_version(None, ["feat: init"], (0, 2, 1)), (0, 2, 1))


if __name__ == "__main__":
    unittest.main()
