#!/usr/bin/env python3
"""Refuse a release that would publish the wrong thing.

Run by the release workflows on a version tag, before anything is uploaded::

    python tools/check_release.py --tag v2.0.0-beta.1 [--dist dist] [--pypi]
                                  [--branches origin/main origin/dev]

It checks that

* the tag names the version CMakeLists.txt declares;
* with ``--branches``, the checked-out commit is on one of those branches, so
  a tag put on an unmerged commit publishes nothing;
* with ``--dist``, every wheel and sdist in the folder has that version;
* with ``--pypi``, no file PyPI already holds under the same name differs from
  the one here. PyPI never replaces a file, and the upload step skips those
  it has, so a moved tag would otherwise end in a green run whose GitHub
  assets are not what ``pip`` installs.

On success it prints ``version`` (PEP 440) and ``prerelease`` and, under
GitHub Actions, writes them as step outputs. It exits 1 with the reasons
otherwise. Standard library only.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import urllib.error
import urllib.request
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parent.parent
PROJECT = "hydrocouple"
SEMVER = re.compile(r"(\d+\.\d+\.\d+)(?:-(alpha|beta|rc)\.(\d+))?")


def declared_version(cmake_lists: Path) -> str:
    """The version CMakeLists.txt declares, as semver (2.0.0-beta.1)."""
    text = cmake_lists.read_text(encoding="utf-8")
    base = re.search(r"^\s*VERSION\s+([0-9.]+)\s*$", text, re.MULTILINE)
    suffix = re.search(r'set\(HYDROCOUPLE_VERSION_SUFFIX\s+"([^"]*)"\)', text)
    if not base:
        raise ValueError(f"{cmake_lists} declares no project version")
    return base.group(1) + (suffix.group(1) if suffix else "")


def pep440(semver: str) -> str:
    """2.0.0-beta.1 as PEP 440 spells it: 2.0.0b1."""
    match = SEMVER.fullmatch(semver)
    if not match:
        raise ValueError(
            f"{semver!r} is not a release version (2.0.0, 2.0.0-beta.1, ...)")
    base, kind, number = match.groups()
    if kind is None:
        return base
    return base + {"alpha": "a", "beta": "b", "rc": "rc"}[kind] + number


def distribution_version(name: str) -> str | None:
    """The version in a wheel's or sdist's file name, or None for other files."""
    if name.endswith(".whl"):
        return name.split("-")[1]
    if name.endswith(".tar.gz"):
        return name[:-len(".tar.gz")].rsplit("-", 1)[1]
    return None


def check_distributions(dist: Path, version: str) -> list[str]:
    """Every distribution in ``dist`` has ``version``, and there is one."""
    found = {path.name: distribution_version(path.name)
             for path in sorted(dist.iterdir())}
    found = {name: v for name, v in found.items() if v is not None}
    if not found:
        return [f"no distributions in {dist}"]
    return [f"{name} is version {v}, not {version}"
            for name, v in found.items() if v != version]


def check_against_index(dist: Path, published: dict[str, str]) -> list[str]:
    """No file in ``dist`` differs from one ``published`` (name: sha256)."""
    problems = []
    for path in sorted(dist.iterdir()):
        digest = published.get(path.name)
        if digest and digest != hashlib.sha256(path.read_bytes()).hexdigest():
            problems.append(
                f"PyPI already has a different {path.name}; a published "
                f"version cannot be replaced, so release a new version")
    return problems


def published_files(version: str) -> dict[str, str]:
    """The files PyPI holds for ``version``, as name: sha256."""
    url = f"https://pypi.org/pypi/{PROJECT}/{version}/json"
    try:
        with urllib.request.urlopen(url, timeout=30) as response:
            data = json.load(response)
    except urllib.error.HTTPError as error:
        if error.code == 404:
            return {}
        raise
    return {f["filename"]: f["digests"]["sha256"] for f in data["urls"]}


def on_a_branch(branches: list[str], repository: Path) -> bool:
    """Whether HEAD is reachable from one of ``branches``."""
    return any(
        subprocess.run(["git", "merge-base", "--is-ancestor", "HEAD", branch],
                       cwd=repository, stderr=subprocess.DEVNULL).returncode == 0
        for branch in branches)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--tag", required=True)
    parser.add_argument("--dist", type=Path)
    parser.add_argument("--pypi", action="store_true")
    parser.add_argument("--branches", nargs="+", default=[])
    options = parser.parse_args(argv)
    if options.pypi and not options.dist:
        parser.error("--pypi needs --dist")

    problems = []
    declared = declared_version(REPOSITORY / "CMakeLists.txt")
    version = pep440(declared)
    if options.tag != "v" + declared:
        problems.append(f"tag {options.tag} does not name the version "
                        f"CMakeLists.txt declares (v{declared})")
    if options.branches and not on_a_branch(options.branches, REPOSITORY):
        problems.append("the tagged commit is on none of "
                        + ", ".join(options.branches))
    if options.dist:
        problems += check_distributions(options.dist, version)
        if options.pypi:
            problems += check_against_index(options.dist,
                                            published_files(version))
    if problems:
        for problem in problems:
            print(f"::error::{problem}")
        return 1

    outputs = {"version": version,
               "prerelease": "true" if "-" in declared else "false"}
    for name, value in outputs.items():
        print(f"{name}={value}")
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as file:
            file.writelines(f"{n}={v}\n" for n, v in outputs.items())
    return 0


if __name__ == "__main__":
    sys.exit(main())
