"""
Another package can share the bindings' wrapper classes.

The test compiles a small Cython module that is no part of this one, the way
a package that depends on ``hydrocouple`` would: with the declarations and
headers the installed package carries. It then hands that module a loaded C++
component and a wrapper goes both ways.
"""

import importlib.util
import shutil
import sys
import sysconfig
from pathlib import Path

import numpy as np
import pytest

import hydrocouple
from component_build import build_component
from hydrocouple.loader import load

WORK = Path(__file__).resolve().parent.parent / "build" / "test_declarations"

CLIENT = """
from libcpp.string cimport string
from _hydrocouple._core cimport (
    CppModelComponentWrapper, IModelComponent, owned_by, wrap_model_component)


def identifier(CppModelComponentWrapper component not None):
    '''The component's id, read from C++ without a Python call.'''
    cdef const string* text = &component._ptr.id()
    return text[0].decode()


def again(CppModelComponentWrapper component not None):
    '''A second wrapper of the same C++ component, made here.'''
    return owned_by(wrap_model_component(component._ptr), component)
"""


@pytest.fixture(scope="module")
def client():
    """The other package's module, compiled and imported."""
    headers = Path(hydrocouple.get_include())
    if not (headers / "hydrocouple.h").exists():
        pytest.skip("needs the built package: a source tree keeps the "
                    "interface headers elsewhere")
    cython_build = pytest.importorskip("Cython.Build")
    from setuptools import Distribution, Extension

    shutil.rmtree(WORK, ignore_errors=True)
    WORK.mkdir(parents=True)
    source = WORK / "hydrocouple_client.pyx"
    source.write_text(CLIENT, encoding="utf-8")
    flags = (["/std:c++20", "/EHsc"] if sys.platform == "win32"
             else ["-std=c++20"])
    extension = Extension(
        "hydrocouple_client", [str(source)], language="c++",
        include_dirs=[str(headers), np.get_include()],
        extra_compile_args=flags)
    distribution = Distribution({"ext_modules": cython_build.cythonize(
        [extension], language_level=3, build_dir=str(WORK))})
    command = distribution.get_command_obj("build_ext")
    command.build_lib = str(WORK)
    command.build_temp = str(WORK / "objects")
    command.ensure_finalized()
    command.run()

    path = WORK / ("hydrocouple_client" + sysconfig.get_config_var("EXT_SUFFIX"))
    spec = importlib.util.spec_from_file_location("hydrocouple_client", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def test_another_package_shares_the_component_wrapper(client, tmp_path):
    component, info, _library = load(build_component("test_component.cpp", tmp_path))
    assert client.identifier(component) == component.id
    twin = client.again(component)
    assert type(twin) is type(component)
    assert twin.id == component.id
    assert twin.status == component.status


def test_another_package_refuses_what_is_no_component(client):
    with pytest.raises(TypeError):
        client.identifier("river")
