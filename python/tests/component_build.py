"""
Build a C++ test component into a shared library with the toolchain the
bindings' extension was built with.

The loader refuses a library whose ABI stamp differs from the extension's
(``hydrocouple.loader.host_abi_stamp``), and the stamp names the compiler.
So the test components are compiled the way the extension is: with the
interpreter's own C++ compiler on POSIX, and with setuptools' MSVC
toolchain on Windows.
"""

import shlex
import shutil
import subprocess
import sys
import sysconfig
from pathlib import Path

import pytest

TESTS_DIR = Path(__file__).resolve().parent
INCLUDE_DIR = TESTS_DIR.parent.parent / "include"
COMPONENT_DIR = TESTS_DIR / "cpp_component"


def library_suffix() -> str:
    if sys.platform == "win32":
        return ".dll"
    return ".dylib" if sys.platform == "darwin" else ".so"


def _posix_compiler():
    """The C++ compiler setuptools builds the extension with, as a command
    prefix, or ``None``."""
    configured = sysconfig.get_config_var("CXX")
    candidates = [shlex.split(configured)] if configured else []
    candidates += [[name] for name in ("c++", "g++", "clang++")]
    for command in candidates:
        if command and shutil.which(command[0]):
            return command
    return None


def _build_posix(source, library, defines, extra):
    compiler = _posix_compiler()
    if compiler is None:
        pytest.skip("no C++ compiler available")
    command = [*compiler, "-std=c++20", "-shared", "-fPIC",
               f"-I{INCLUDE_DIR}", *(f"-D{d}" for d in defines), *extra,
               str(source), "-o", str(library)]
    result = subprocess.run(command, capture_output=True,
                            encoding="utf-8", errors="replace")
    if result.returncode != 0:
        pytest.fail(f"component compile failed:\n{' '.join(command)}\n"
                    f"{result.stderr}")


def _build_windows(source, library, defines, extra):
    try:
        from setuptools._distutils.ccompiler import new_compiler
        from setuptools._distutils.errors import DistutilsError
    except ImportError:
        pytest.skip("setuptools is needed to build a component with MSVC")
    work = library.parent / (library.stem + "_obj")
    work.mkdir(exist_ok=True)
    try:
        compiler = new_compiler()
        compiler.initialize()
        objects = compiler.compile(
            [str(source)], output_dir=str(work),
            include_dirs=[str(INCLUDE_DIR)],
            macros=[(d, None) for d in defines],
            extra_preargs=["/std:c++20", "/EHsc", "/MD", *extra])
        compiler.link_shared_object(
            objects, str(library), build_temp=str(work))
    except DistutilsError as error:
        pytest.skip(f"MSVC could not build the component: {error}")


#: The bindings' own C++ fixtures, for a component built from them.
FIXTURE_INCLUDE_DIR = TESTS_DIR.parent / "_hydrocouple" / "include"


def build_component(source, out_dir, name=None, defines=(), extra=(),
                    include_dirs=()):
    """Compile ``source`` (a file in ``tests/cpp_component`` or a path)
    into a shared library in ``out_dir`` and return its path.

    :param defines: macro names to define (``HC_ENTRY_LEGACY``, ...).
    :param extra: further compiler arguments.
    :param include_dirs: include directories besides the interface headers'.
    """
    extra = (*(f"-I{directory}" for directory in include_dirs), *extra)
    source = Path(source)
    if not source.is_absolute():
        source = COMPONENT_DIR / source
    stem = name or source.stem
    prefix = "" if sys.platform == "win32" else "lib"
    library = Path(out_dir) / f"{prefix}{stem}{library_suffix()}"
    if sys.platform == "win32":
        _build_windows(source, library, tuple(defines), tuple(extra))
    else:
        _build_posix(source, library, tuple(defines), tuple(extra))
    return library
