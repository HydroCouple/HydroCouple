"""
The component loader: which libraries it loads, which it refuses and why,
and what happens to a loaded component when Python lets go of it.

The convention is ``hydrocouplecomponentabi.h``'s. A library publishes an
ABI stamp, and the host compares it with its own before it calls anything
that returns a C++ object. Each test builds ``cpp_component/
test_component.cpp`` with one of its ``HC_ENTRY_...`` forms, with the
toolchain the extension itself was built with.
"""

import ctypes
import gc
import os
import warnings
from pathlib import Path

import pytest

from hydrocouple.core import (
    ComponentStatus,
    IModelComponent,
    IModelComponentInfo,
    IWorkflowComponent,
    IWorkflowComponentInfo,
    WorkflowStatus,
)
from hydrocouple.loader import (
    ComponentAbiError,
    ComponentAbiWarning,
    host_abi_stamp,
    load,
)

pytest.importorskip("_hydrocouple._core")

from component_build import FIXTURE_INCLUDE_DIR, build_component  # noqa: E402


@pytest.fixture(scope="module")
def build(tmp_path_factory):
    """``build(entry)``: the sine component with one entry-point form,
    compiled once per form. ``None`` is the standard form."""
    made = {}

    def library(entry=None):
        if entry not in made:
            name = "sine_" + (entry or "standard").lower()
            made[entry] = build_component(
                "test_component.cpp", tmp_path_factory.mktemp(name),
                name=name, defines=[entry] if entry else [])
        return made[entry]

    return library


def load_quietly(path, **options):
    """Load and fail on any warning."""
    with warnings.catch_warnings():
        warnings.simplefilter("error")
        return load(path, **options)


# ---------------------------------------------------------------------------
# Importing and opening
# ---------------------------------------------------------------------------

class TestOpening:
    def test_loader_importable(self):
        from _hydrocouple._core import LoadedLibrary, load_component

        assert callable(load) and callable(load_component)
        assert LoadedLibrary is not None

    def test_a_missing_library_is_an_oserror(self):
        with pytest.raises(OSError, match="Cannot load library"):
            load("/nonexistent/libfoo.so")

    def test_a_library_that_is_not_a_component(self, build):
        with pytest.raises(OSError, match="not a HydroCouple component"):
            load(build("HC_ENTRY_NONE"))

    def test_the_host_stamp_names_the_interface_abi(self):
        stamp = host_abi_stamp()
        fields = dict(part.split("=", 1) for part in stamp.split(";")[1:])
        assert stamp.startswith("hc-abi/")
        assert fields["iface"] == "5"
        assert fields["ptr"] == str(ctypes.sizeof(ctypes.c_void_p))
        assert {"cxx", "stdlib"} <= set(fields)


# ---------------------------------------------------------------------------
# The standard entry points
# ---------------------------------------------------------------------------

class TestStampedLibrary:
    def test_it_loads_without_a_warning(self, build):
        component, info, library = load_quietly(build())
        assert isinstance(component, IModelComponent)
        assert isinstance(info, IModelComponentInfo)
        assert component.id == "cpp-sine"
        assert library.is_stamped
        assert library.abi_stamp == host_abi_stamp()

    def test_a_path_object_is_accepted(self, build):
        component, _info, library = load_quietly(Path(build()))
        assert component.id == "cpp-sine"
        assert library.path == str(build().resolve())

    def test_the_info_is_told_its_library(self, build):
        _component, info, library = load_quietly(build())
        assert info.library_file_path == library.path
        assert os.path.isabs(info.library_file_path)
        assert os.path.samefile(info.library_file_path, build())

    def test_the_component_runs(self, build):
        component, _info, _library = load_quietly(build())
        component.initialize()
        assert component.status == ComponentStatus.Initialized

    def test_a_matching_stamp_with_no_info_entry_point(self, build):
        # Its legacy factory ends the process; it must not be tried.
        with pytest.raises(OSError, match="hydrocouple_component_info_v1"):
            load(build("HC_ENTRY_STAMP_ONLY"))

    def test_a_null_info_is_a_runtime_error(self, build):
        with pytest.raises(RuntimeError, match="returned null"):
            load(build("HC_ENTRY_NULL_INFO"))


# ---------------------------------------------------------------------------
# Kinds of component
# ---------------------------------------------------------------------------

@pytest.mark.skipif(not (FIXTURE_INCLUDE_DIR / "binding_test_fixtures.h").exists(),
                    reason="the bindings' C++ fixtures are not in this tree")
class TestOtherKinds:
    def test_a_workflow_library_gives_a_workflow(self, tmp_path):
        library_path = build_component(
            "other_kinds_component.cpp", tmp_path, name="workflow",
            include_dirs=[FIXTURE_INCLUDE_DIR])
        workflow, info, library = load_quietly(library_path)
        assert isinstance(workflow, IWorkflowComponent)
        assert isinstance(info, IWorkflowComponentInfo)
        assert not isinstance(workflow, IModelComponent)
        assert workflow.id == "fixture-workflow"
        assert info.id == "fixture-workflow-info"
        assert info.library_file_path == library.path
        workflow.initialize()
        assert workflow.status == WorkflowStatus.Initialized
        del info, library
        gc.collect()
        assert workflow.model_components == []

    def test_an_adapted_output_factory_library_is_declined(self, tmp_path):
        library_path = build_component(
            "other_kinds_component.cpp", tmp_path, name="factory",
            defines=["HC_KIND_FACTORY"], include_dirs=[FIXTURE_INCLUDE_DIR])
        with pytest.raises(TypeError, match="adapted-output factory"):
            load(library_path)


# ---------------------------------------------------------------------------
# A stamp that does not match
# ---------------------------------------------------------------------------

class TestMismatchedStamp:
    def test_it_is_refused_before_any_cpp_call(self, build):
        # Every entry point of this library but the stamp calls abort().
        with pytest.raises(ComponentAbiError) as refused:
            load(build("HC_ENTRY_WRONG_STAMP"))
        error = refused.value
        assert isinstance(error, OSError)
        assert error.library_stamp == (
            "hc-abi/2;iface=4;cxx=other-1;stdlib=other;ptr=8")
        assert error.host_stamp == host_abi_stamp()
        assert error.library_stamp in str(error)
        assert error.host_stamp in str(error)

    def test_it_never_falls_back_to_the_legacy_factory(self, build):
        # The library also exports CreateComponentInfo; naming it does not
        # get past the stamp either.
        with pytest.raises(ComponentAbiError):
            load(build("HC_ENTRY_WRONG_STAMP"),
                 symbol_name="CreateComponentInfo")

    def test_a_null_stamp_is_refused(self, build):
        with pytest.raises(ComponentAbiError, match="null ABI stamp"):
            load(build("HC_ENTRY_NULL_STAMP"))

    def test_a_compatible_library_can_be_allowed(self, build):
        relabeled = build("HC_ENTRY_RELABELED")
        with pytest.raises(ComponentAbiError):
            load(relabeled)
        with pytest.warns(ComponentAbiWarning, match="allow_abi_mismatch"):
            component, _info, library = load(relabeled,
                                             allow_abi_mismatch=True)
        assert component.id == "cpp-sine"
        assert library.is_stamped
        assert library.abi_stamp == host_abi_stamp() + ";relabeled"


# ---------------------------------------------------------------------------
# Libraries with no stamp
# ---------------------------------------------------------------------------

class TestUnstampedLibrary:
    def test_the_legacy_factory_loads_with_a_warning(self, build):
        with pytest.warns(ComponentAbiWarning, match="no ABI stamp"):
            component, _info, library = load(build("HC_ENTRY_LEGACY"))
        assert component.id == "cpp-sine"
        assert not library.is_stamped
        assert "legacy" in library.abi_stamp

    def test_it_is_refused_when_a_stamp_is_required(self, build):
        with pytest.raises(ComponentAbiError, match="no ABI stamp"):
            load(build("HC_ENTRY_LEGACY"), require_stamp=True)

    def test_a_named_factory(self, build):
        custom = build("HC_ENTRY_CUSTOM")
        with pytest.raises(OSError, match="not a HydroCouple component"):
            load(custom)
        with pytest.warns(ComponentAbiWarning):
            component, _info, _library = load(custom,
                                              symbol_name="MakeSineInfo")
        assert component.id == "cpp-sine"

    def test_a_named_factory_that_is_not_there(self, build):
        with pytest.raises(OSError, match="Symbol 'NoSuchFactory' not found"):
            load(build(), symbol_name="NoSuchFactory")


# ---------------------------------------------------------------------------
# Letting go
# ---------------------------------------------------------------------------

class TestTeardown:
    def test_the_component_is_destroyed_with_its_wrapper(self, build):
        # A second handle on the same image, to read its instance counter.
        image = ctypes.CDLL(str(build()))
        image.hc_test_live_components.restype = ctypes.c_int
        gc.collect()
        before = image.hc_test_live_components()

        component, info, library = load_quietly(build())
        second = info.create_component_instance()
        assert image.hc_test_live_components() == before + 2
        del second
        assert image.hc_test_live_components() == before + 1
        del component
        gc.collect()
        assert image.hc_test_live_components() == before

    def test_the_component_keeps_its_library_open(self, build):
        component, info, library = load_quietly(build())
        del info, library
        gc.collect()
        component.initialize()
        assert component.status == ComponentStatus.Initialized
        assert component.component_info.id == "cpp-sine-info"

    def test_loading_twice_gives_independent_components(self, build):
        first, _info1, library1 = load_quietly(build())
        second, _info2, library2 = load_quietly(build())
        assert first != second
        assert library1.path == library2.path
        first.initialize()
        del first, _info1, library1
        gc.collect()
        second.initialize()
        assert second.status == ComponentStatus.Initialized
