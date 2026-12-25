"""The checks tools/check_release.py makes before a release is published."""

import hashlib
import importlib.util
import subprocess
from pathlib import Path

import pytest

SCRIPT = Path(__file__).resolve().parents[2] / "tools" / "check_release.py"
if not SCRIPT.exists():
    pytest.skip("needs the repository around python/", allow_module_level=True)
_spec = importlib.util.spec_from_file_location("check_release", SCRIPT)
check = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(check)

DECLARED = check.declared_version(check.REPOSITORY / "CMakeLists.txt")
VERSION = check.pep440(DECLARED)


@pytest.fixture
def dist(tmp_path):
    for name in (f"hydrocouple-{VERSION}.tar.gz",
                 f"hydrocouple-{VERSION}-cp313-cp313-win_amd64.whl"):
        (tmp_path / name).write_bytes(name.encode())
    return tmp_path


@pytest.mark.parametrize("semver, expected", [
    ("2.0.0", "2.0.0"), ("2.0.0-alpha.2", "2.0.0a2"),
    ("2.0.0-beta.1", "2.0.0b1"), ("2.1.3-rc.10", "2.1.3rc10")])
def test_pep440(semver, expected):
    assert check.pep440(semver) == expected


@pytest.mark.parametrize("bad", ["2.0", "2.0.0-beta1", "2.0.0-dev.1", "x"])
def test_a_version_in_another_form_is_refused(bad):
    with pytest.raises(ValueError):
        check.pep440(bad)


def test_a_matching_release_passes_and_writes_its_outputs(
        dist, tmp_path_factory, monkeypatch):
    output = tmp_path_factory.mktemp("gh") / "output"
    monkeypatch.setenv("GITHUB_OUTPUT", str(output))
    assert check.main(["--tag", f"v{DECLARED}", "--dist", str(dist)]) == 0
    expected = "true" if "-" in DECLARED else "false"
    assert output.read_text(encoding="utf-8") == (
        f"version={VERSION}\nprerelease={expected}\n")


@pytest.mark.parametrize("tag", ["v0.0.1", DECLARED, f"v{DECLARED}.1"])
def test_a_tag_for_another_version_is_refused(tag, capsys):
    assert check.main(["--tag", tag]) == 1
    assert "does not name the version" in capsys.readouterr().out


def test_a_distribution_of_another_version_is_refused(dist):
    (dist / "hydrocouple-9.9.9-cp313-cp313-win_amd64.whl").write_bytes(b"")
    assert check.main(["--tag", f"v{DECLARED}", "--dist", str(dist)]) == 1


def test_an_empty_folder_is_refused(tmp_path):
    assert check.main(["--tag", f"v{DECLARED}", "--dist", str(tmp_path)]) == 1


def test_a_file_that_differs_from_the_published_one_is_refused(
        dist, monkeypatch):
    sdist = f"hydrocouple-{VERSION}.tar.gz"
    same = hashlib.sha256((dist / sdist).read_bytes()).hexdigest()
    arguments = ["--tag", f"v{DECLARED}", "--dist", str(dist), "--pypi"]

    # A partly uploaded release run again: the file there is the same.
    monkeypatch.setattr(check, "published_files", lambda version: {sdist: same})
    assert check.main(arguments) == 0
    # A moved tag: the name is taken by other contents.
    monkeypatch.setattr(check, "published_files",
                        lambda version: {sdist: "0" * 64})
    assert check.main(arguments) == 1


def test_a_commit_on_no_release_branch_is_refused(tmp_path):
    def git(*arguments):
        subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t",
                        *arguments], cwd=tmp_path, check=True,
                       capture_output=True)

    git("init", "-b", "main")
    git("commit", "--allow-empty", "-m", "released")
    assert check.on_a_branch(["main"], tmp_path)
    git("checkout", "-b", "side")
    git("commit", "--allow-empty", "-m", "unmerged")
    assert not check.on_a_branch(["main", "no-such-branch"], tmp_path)
