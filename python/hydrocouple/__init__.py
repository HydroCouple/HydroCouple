"""
hydrocouple — Python interface definitions for the HydroCouple component framework.

This package provides abstract base classes (ABCs) that mirror the C++20
HydroCouple v2.0.0 header-only interfaces. Python component developers
subclass these ABCs exactly as C++ developers implement the pure-virtual
interfaces. Field data moves through the typed hyperslab API
(``get_values_into`` / ``set_values_from``) as NumPy arrays; see
:mod:`hydrocouple.helpers` for the DataKind/dtype mapping and convenience
wrappers, and :mod:`hydrocouple.distributed` for the distributed-execution
contracts.
"""

from pathlib import Path

from hydrocouple.core import (
    # Enums
    ArgumentInputType,
    ArgumentRole,
    ByteOrder,
    Capability,
    ComponentStatus,
    DataKind,
    DeviceBackend,
    DifferentialRole,
    DimensionRole,
    DistanceUnits,
    FundamentalUnitDimension,
    LengthType,
    MemorySpace,
    ValueKind,
    WorkflowStatus,
    # Structs
    ErrorEntry,
    # Signal / slot
    IPropertyChanged,
    ISignal,
    # Core interfaces
    IAdaptedOutput,
    IAdaptedOutputFactory,
    IAdaptedOutputFactoryComponent,
    IAdaptedOutputFactoryComponentInfo,
    IArgument,
    ICheckpointableAdaptedOutput,
    ICheckpointableModelComponent,
    ICloneableModelComponent,
    IComponentDataItem,
    IComponentDataItemValueChanged,
    IComponentInfo,
    IComponentStatusChangeEventArgs,
    IDescription,
    IDifferentiableAdaptedOutput,
    IDifferentiableModelComponent,
    IDimension,
    IExchangeItem,
    IIdBasedComponentDataItem,
    IIdentity,
    IInput,
    ILicensedComponent,
    IModelComponent,
    IModelComponentInfo,
    IMultiInput,
    IOutput,
    IQuality,
    IQuantity,
    IUIProvider,
    IUnit,
    IUnitDimensions,
    IValueDefinition,
    IWorkflowComponent,
    IWorkflowComponentInfo,
    IWorkflowComponentStatusChangeEventArgs,
)


def get_include() -> str:
    """The folder of the C++ headers of the bindings.

    For a package with Cython modules of its own that share the wrapper
    classes of this one (``from _hydrocouple._core cimport
    CppModelComponentWrapper``). Compile them as C++20 with this folder and
    ``numpy.get_include()``, against the exact release of ``hydrocouple`` they
    will run with: compiled classes are shared only within one release.
    """
    import _hydrocouple

    return str(Path(_hydrocouple.__file__).parent / "include")


# PEP 440 form of the C++ release designation 2.0.0-beta.2
__version__ = "2.0.0b2"

__all__ = [
    "ArgumentInputType",
    "ArgumentRole",
    "ByteOrder",
    "Capability",
    "ComponentStatus",
    "DataKind",
    "DeviceBackend",
    "DimensionRole",
    "DistanceUnits",
    "ValueKind",
    "ErrorEntry",
    "FundamentalUnitDimension",
    "IAdaptedOutput",
    "IAdaptedOutputFactory",
    "IAdaptedOutputFactoryComponent",
    "IAdaptedOutputFactoryComponentInfo",
    "IArgument",
    "ICheckpointableAdaptedOutput",
    "ICheckpointableModelComponent",
    "IDifferentiableModelComponent",
    "IDifferentiableAdaptedOutput",
    "DifferentialRole",
    "ICloneableModelComponent",
    "IComponentDataItem",
    "IComponentDataItemValueChanged",
    "IComponentInfo",
    "IComponentStatusChangeEventArgs",
    "IDescription",
    "IDimension",
    "IExchangeItem",
    "IIdBasedComponentDataItem",
    "IIdentity",
    "IInput",
    "ILicensedComponent",
    "IModelComponent",
    "IModelComponentInfo",
    "IMultiInput",
    "IOutput",
    "IPropertyChanged",
    "IQuality",
    "IQuantity",
    "ISignal",
    "IUIProvider",
    "IUnit",
    "IUnitDimensions",
    "IValueDefinition",
    "IWorkflowComponent",
    "IWorkflowComponentInfo",
    "IWorkflowComponentStatusChangeEventArgs",
    "LengthType",
    "MemorySpace",
    "WorkflowStatus",
    "get_include",
]
