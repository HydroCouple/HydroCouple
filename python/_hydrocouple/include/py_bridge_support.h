/*
 * py_bridge_support.h
 *
 * What the bridges of Python components and data items share: holding the
 * GIL, turning a Python exception into text, and crossing between C++ items
 * and the Python objects that stand for them.
 */
#pragma once

#include <Python.h>
#include "hydrocouple.h"

#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

namespace HydroCouple {
namespace Python {

/// Holds the GIL for a scope.
class GilGuard
{
    PyGILState_STATE m_state = PyGILState_Ensure();

public:
    GilGuard() = default;
    ~GilGuard() { PyGILState_Release(m_state); }
    GilGuard(const GilGuard &) = delete;
    GilGuard &operator=(const GilGuard &) = delete;
};

/// Owns one reference. Use only with the GIL held.
class PyRef
{
    PyObject *m_object;

public:
    explicit PyRef(PyObject *owned = nullptr) : m_object(owned) {}
    ~PyRef() { Py_XDECREF(m_object); }
    PyRef(PyRef &&other) noexcept : m_object(std::exchange(other.m_object, nullptr)) {}
    PyRef(const PyRef &) = delete;
    PyRef &operator=(const PyRef &) = delete;

    PyObject *get() const { return m_object; }
    explicit operator bool() const { return m_object != nullptr; }
};

/// A Python string as UTF-8; empty when \p object is none.
inline std::string textOf(PyObject *object)
{
    const char *text = object && PyUnicode_Check(object) ? PyUnicode_AsUTF8(object) : nullptr;
    return text ? text : "";
}

/// The pending exception as an object, cleared; null when there is none.
inline PyRef takeException()
{
#if PY_VERSION_HEX >= 0x030C0000
    return PyRef(PyErr_GetRaisedException());
#else
    PyObject *type = nullptr, *value = nullptr, *trace = nullptr;
    PyErr_Fetch(&type, &value, &trace);
    if (!type)
        return PyRef();
    PyErr_NormalizeException(&type, &value, &trace);
    if (trace && value)
        PyException_SetTraceback(value, trace);
    Py_XDECREF(type);
    Py_XDECREF(trace);
    return PyRef(value);
#endif
}

/// "ValueError: the text", as the last line of a traceback has it.
inline std::string describeException(PyObject *exception)
{
    if (!exception)
        return "unknown Python error";
    const PyRef name(PyObject_GetAttrString(
        reinterpret_cast<PyObject *>(Py_TYPE(exception)), "__name__"));
    const PyRef text(PyObject_Str(exception));
    const std::string what = textOf(text.get());
    PyErr_Clear();
    return textOf(name.get()) + (what.empty() ? "" : ": " + what);
}

/// The pending exception as text, cleared.
inline std::string takeExceptionText()
{
    return describeException(takeException().get());
}

/// Throws the pending Python exception as a C++ one, with its text.
[[noreturn]] inline void throwPythonError()
{
    throw std::runtime_error(takeExceptionText());
}

/*!
 * \brief What the compiled module lends the bridges: its wrapper classes.
 *
 * _core fills this in when it is imported, which is before it makes a bridge.
 */
struct WrapperHooks
{
    /// A wrapper of a C++ item (new reference), or null with an exception set.
    PyObject *(*wrapItem)(IComponentDataItem *item) = nullptr;
    /// The C++ item behind a wrapper; null when \p object is not one.
    IComponentDataItem *(*itemOf)(PyObject *object) = nullptr;
};

inline WrapperHooks &wrapperHooks()
{
    static WrapperHooks hooks;
    return hooks;
}

/// The bridge of each Python data item that has one, so that a wrapper given
/// the Python item finds its C++ side. Use only with the GIL held.
inline std::unordered_map<PyObject *, IComponentDataItem *> &itemBridges()
{
    static std::unordered_map<PyObject *, IComponentDataItem *> items;
    return items;
}

/// The C++ side of a Python data item, or null when it has no bridge.
inline IComponentDataItem *bridgedItem(PyObject *object)
{
    const auto found = itemBridges().find(object);
    return found == itemBridges().end() ? nullptr : found->second;
}

} // namespace Python
} // namespace HydroCouple
