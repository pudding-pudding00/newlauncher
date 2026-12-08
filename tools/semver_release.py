"""Automatic Semantic Versioning calculator for regular Rivo releases on main.

Reads existing vX.Y.Z tags and conventional commits since the latest tag to
compute the next SemVer release version:
  - BREAKING CHANGE or `<type>!:` -> bump MAJOR (X+1.0.0)
  - `feat:` or `feat(...):`       -> bump MINOR (X.Y+1.0)
  - anything else                 -> bump PATCH (X.Y.Z+1)
Never returns a version lower than `project(rivo VERSION X.Y.Z)` in CMakeLists.txt.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
TAG_RE = re.compile(r"^v(\d+)\.(\d+)\.(\d+)$")
PROJECT_RE = re.compile(r"^project\(\s*rivo\s+VERSION\s+(\d+)\.(\d+)\.(\d+)\b", re.MULTILINE)
BREAKING_HEADER_RE = re.compile(r"^[a-z]+(\([^)]+\))?!:", re.IGNORECASE)
FEAT_HEADER_RE = re.compile(r"^feat(\([^)]+\))?:", re.IGNORECASE)

SemVer = tuple[int, int, int]


def parse_tag(tag: str) -> SemVer | None:
    m = TAG_RE.match(tag.strip())
    return (int(m.group(1)), int(m.group(2)), int(m.group(3))) if m else None


def format_version(v: SemVer) -> str:
    return f"{v[0]}.{v[1]}.{v[2]}"


def project_version(cmake_text: str) -> SemVer:
    m = PROJECT_RE.search(cmake_text)
    if not m:
        return (0, 1, 0)
    return (int(m.group(1)), int(m.group(2)), int(m.group(3)))


def classify_bump(commit_messages: list[str]) -> str:
    """Return 'major', 'minor', or 'patch' based on conventional commit messages."""
    bump = "patch"
    for msg in commit_messages:
        lines = msg.splitlines()
        subject = lines[0].strip() if lines else ""
        if BREAKING_HEADER_RE.match(subject) or "BREAKING CHANGE:" in msg or "BREAKING-CHANGE:" in msg:
            return "major"
        if FEAT_HEADER_RE.match(subject):
            bump = "minor"
    return bump


def compute_next_version(
    latest_tag_ver: SemVer | None,
    commit_messages: list[str],
    cmake_ver: SemVer,
) -> SemVer:
    if latest_tag_ver is None:
        return cmake_ver
    major, minor, patch = latest_tag_ver
    bump = classify_bump(commit_messages)
    if bump == "major":
        candidate = (major + 1, 0, 0)
    elif bump == "minor":
        candidate = (major, minor + 1, 0)
    else:
        candidate = (major, minor, patch + 1)
    return max(candidate, cmake_ver)


def _git(repo: Path, *args: str) -> str:
    return subprocess.check_output(
        ["git", "-c", "safe.directory=*", *args], cwd=repo, text=True, encoding="utf-8", errors="replace"
    )


def next_version_for_repo(repo: Path = REPO_ROOT, rev: str = "HEAD") -> SemVer:
    cmake_path = repo / "CMakeLists.txt"
    cmake_ver = project_version(cmake_path.read_text(encoding="utf-8")) if cmake_path.is_file() else (0, 1, 0)

    # Check if rev is already tagged with a vX.Y.Z tag.
    exact_tags = _git(repo, "tag", "--points-at", rev, "--list", "v*").splitlines()
    exact_vers = [v for t in exact_tags if (v := parse_tag(t)) is not None]
    if exact_vers:
        return max(exact_vers)

    # Find highest reachable vX.Y.Z tag.
    merged_tags = _git(repo, "tag", "--merged", rev, "--list", "v*").splitlines()
    parsed = [(v, t.strip()) for t in merged_tags if (v := parse_tag(t)) is not None]
    if not parsed:
        return cmake_ver
    latest_ver, latest_tag = max(parsed, key=lambda x: x[0])

    raw_log = _git(repo, "log", f"{latest_tag}..{rev}", "--format=%B%x1e")
    messages = [m.strip() for m in raw_log.split("\x1e") if m.strip()]
    return compute_next_version(latest_ver, messages, cmake_ver)


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Compute next SemVer release version for Rivo")
    ap.add_argument("--repo", type=Path, default=REPO_ROOT)
    ap.add_argument("--rev", default="HEAD")
    args = ap.parse_args(argv)
    print(format_version(next_version_for_repo(args.repo, args.rev)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
