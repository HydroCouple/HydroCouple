"""
Facts the packaging states more than once agree.

The version lives in CMakeLists.txt; the literals that cannot read it from
there are compared with it here. The licence is copied into python/ because
a distribution can only carry files from its own directory.
"""

import json
import re
from pathlib import Path

import pytest

import hydrocouple

PYTHON_DIR = Path(__file__).resolve().parent.parent
REPOSITORY = PYTHON_DIR.parent

pytestmark = pytest.mark.skipif(
    not (REPOSITORY / "CMakeLists.txt").exists(),
    reason="needs the repository around python/")


def declared_version() -> str:
    """The version CMakeLists.txt declares, as semver (2.0.0-beta.1)."""
    text = (REPOSITORY / "CMakeLists.txt").read_text(encoding="utf-8")
    base = re.search(r"^\s*VERSION\s+([0-9.]+)\s*$", text, re.MULTILINE)
    suffix = re.search(r'set\(HYDROCOUPLE_VERSION_SUFFIX\s+"([^"]*)"\)', text)
    return base.group(1) + suffix.group(1)


def test_the_python_version_is_the_declared_one():
    pep440 = re.sub(r"-(alpha|beta|rc)\.",
                    lambda m: {"alpha": "a", "beta": "b", "rc": "rc"}[m.group(1)],
                    declared_version())
    assert hydrocouple.__version__ == pep440


@pytest.mark.parametrize("manifest", ["vcpkg.json",
                                      "ports/hydrocouple/vcpkg.json"])
def test_the_vcpkg_version_is_the_declared_one(manifest):
    data = json.loads((REPOSITORY / manifest).read_text(encoding="utf-8"))
    assert data["version-semver"] == declared_version()


def _citation(key):
    """The values of a top-level scalar or an author field in CITATION.cff."""
    text = (REPOSITORY / "CITATION.cff").read_text(encoding="utf-8")
    software = text.split("preferred-citation:")[0]
    return re.findall(rf'^[-\s]*{key}: "?([^"\n]+)"?$', software, re.MULTILINE)


def test_the_cited_version_is_the_declared_one():
    assert _citation("version") == [declared_version()]


def test_zenodo_and_the_citation_file_agree():
    zenodo = json.loads((REPOSITORY / ".zenodo.json").read_text(encoding="utf-8"))
    assert _citation("title") == [zenodo["title"]]
    assert _citation("orcid") == ["https://orcid.org/" + creator["orcid"]
                                  for creator in zenodo["creators"]]
    # Zenodo takes the version from the release's tag.
    assert "version" not in zenodo


def test_the_licence_copy_is_the_licence():
    assert ((PYTHON_DIR / "LICENSE").read_text(encoding="utf-8")
            == (REPOSITORY / "License").read_text(encoding="utf-8"))
