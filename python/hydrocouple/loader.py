"""Load compiled C++ HydroCouple components from shared libraries.

Example
-------
>>> from hydrocouple.loader import load
>>> component, info, library = load("./libMyComponent.so")
>>> component.initialize()
>>> component.status
<ComponentStatus.Initialized: 2>

A component library is read by the convention of
``hydrocouplecomponentabi.h``. A library declared with
``HYDROCOUPLE_DECLARE_COMPONENT(MyComponentInfo)`` carries an *ABI stamp*: a
string naming the interface ABI, compiler, standard library and pointer
width it was built with. The loader compares it with the stamp of the
bindings' own extension (:func:`host_abi_stamp`) before it calls anything
that returns a C++ object, and refuses a library whose stamp differs.
"""

from __future__ import annotations

import os
from typing import TYPE_CHECKING, Optional

if TYPE_CHECKING:
    from hydrocouple.core import (
        IModelComponent,
        IModelComponentInfo,
        IWorkflowComponent,
        IWorkflowComponentInfo,
    )

__all__ = [
    "ComponentAbiError",
    "ComponentAbiWarning",
    "host_abi_stamp",
    "load",
]


class ComponentAbiError(OSError):
    """A component library was not loaded because of its ABI stamp.

    Raised when the stamp differs from the host's, when the library reports
    a null stamp, and when it has no stamp and one was required.

    :ivar library_stamp: the stamp the library reported, or ``None``.
    :ivar host_stamp: the stamp of the bindings' extension.
    """

    def __init__(self, message: str, library_stamp: Optional[str] = None,
                 host_stamp: Optional[str] = None):
        super().__init__(message)
        self.library_stamp = library_stamp
        self.host_stamp = host_stamp


class ComponentAbiWarning(RuntimeWarning):
    """A component library was loaded although its ABI could not be
    confirmed: it carries no stamp, or a different stamp was allowed."""


def host_abi_stamp() -> str:
    """The ABI stamp of the bindings' extension.

    A component library loads when its own stamp equals this string. Build
    the component with the compiler, standard library and HydroCouple
    headers the extension was built with to get the same one.
    """
    from _hydrocouple._core import host_abi_stamp as stamp

    return stamp()


def load(
    library_path: str | os.PathLike,
    symbol_name: Optional[str] = None,
    *,
    require_stamp: bool = False,
    allow_abi_mismatch: bool = False,
) -> tuple[
    "IModelComponent | IWorkflowComponent",
    "IModelComponentInfo | IWorkflowComponentInfo",
    object,
]:
    """Load a compiled C++ HydroCouple component from a shared library.

    Parameters
    ----------
    library_path
        Path to the shared library (``.so``, ``.dylib``, or ``.dll``).
    symbol_name
        Name of an exported ``extern "C"`` factory returning an
        ``IModelComponentInfo*``, used in place of the standard entry
        point. Leave it out for a library declared with
        ``HYDROCOUPLE_DECLARE_COMPONENT``, and for one that exports the
        older ``CreateComponentInfo``. The stamp is checked either way when
        the library has one.
    require_stamp
        Refuse a library that carries no ABI stamp. By default such a
        library is loaded with a :class:`ComponentAbiWarning`, because
        nothing about its toolchain can be checked.
    allow_abi_mismatch
        Load a library whose stamp differs from :func:`host_abi_stamp`,
        with a :class:`ComponentAbiWarning`. Use it only for a toolchain
        you know to be binary compatible with the extension's (the stamp
        names the compiler's major version, which is stricter than the
        ABI). A real mismatch crashes the interpreter.

    Returns
    -------
    component : IModelComponent or IWorkflowComponent
        A new instance of the component the library provides. Its wrapper
        owns it: the component is destroyed when the wrapper is.
    info : IModelComponentInfo or IWorkflowComponentInfo
        Metadata about the component (developer, version, etc.), with
        ``library_file_path`` set to the library that was loaded.
    library : object
        The open library, with ``path``, ``abi_stamp`` and ``is_stamped``.
        The component and the info keep it open; it is closed after the
        last object from it is gone, so it need not be held separately.

    Raises
    ------
    OSError
        If the library cannot be opened or exports no entry point.
    ComponentAbiError
        (An ``OSError``.) If the library's stamp differs from the host's,
        is null, or is missing where ``require_stamp`` asked for one.
    RuntimeError
        If a factory or ``createComponentInstance()`` returns null.
    TypeError
        If the library provides something other than a model or workflow
        component.
    """
    from _hydrocouple._core import load_component

    return load_component(
        os.fspath(library_path), symbol_name,
        require_stamp=require_stamp, allow_abi_mismatch=allow_abi_mismatch)
