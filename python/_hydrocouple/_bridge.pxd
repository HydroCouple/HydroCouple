# distutils: language = c++
"""The bridges that show a Python component to C++ (py_component_bridge.h).

Apart from _core.pxd, because their headers use all of Python's C API: a
package that shares the wrapper classes can then be built against the stable
part of it alone, and so once for all Python versions.
"""

from cpython.ref cimport PyObject
from libcpp.string cimport string

from _hydrocouple._core cimport IComponentDataItem, IModelComponent

cdef extern from "py_bridge_support.h" namespace "HydroCouple::Python":
    cdef cppclass WrapperHooks:
        PyObject* (*wrapItem)(IComponentDataItem* item) except NULL
        IComponentDataItem* (*itemOf)(PyObject* object) noexcept

    WrapperHooks& wrapperHooks()
    IComponentDataItem* bridgedItem(PyObject* object)


cdef extern from "py_component_bridge.h" namespace "HydroCouple::Python":
    IModelComponent* make_py_component_bridge(PyObject* pyobj) except +
    PyObject* python_component_of(IModelComponent* component)
    PyObject* python_exception_of(IModelComponent* component)
    void emit_property_changed(IModelComponent* component,
                               const string& property_name) except +
