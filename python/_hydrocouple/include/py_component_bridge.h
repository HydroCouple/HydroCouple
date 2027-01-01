/*
 * py_component_bridge.h
 *
 * C++ bridge class that implements HydroCouple::IModelComponent and
 * delegates every virtual call to a Python object through the Python C-API.
 *
 * This allows a pure-Python component (subclass of the hydrocouple.core ABCs)
 * to be visible to C++ workflows as a true IModelComponent*.
 *
 * The Python object must implement the hydrocouple.core.IModelComponent ABC.
 *
 * Errors: a lifecycle method that raises leaves the component Failed, as far
 * as C++ sees it, with the exception's text as a Fatal entry in errors() --
 * the channel the standard gives a component for its failures. The exception
 * itself is kept for a Python host (exception()).
 *
 * Signal support: the bridge maintains its own ISlot storage for both
 * ISignal<string> (property-changed) and
 * ISignal<shared_ptr<IComponentStatusChangeEventArgs>&> (status-changed).
 * Python code can trigger emissions via the Cython-level emit helpers.
 */
#pragma once

#include <Python.h>
#include "hydrocouple.h"
#include "hydrocoupletemporal.h"
#include "py_bridge_support.h"
#include "py_data_item_bridge.h"
#include "py_exchange_bridge.h"

#include <algorithm>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace HydroCouple {
namespace Python {

// ============================================================================
// PyModelComponentBridge
// ============================================================================
class PyModelComponentBridge
    : public virtual IModelComponent
{
    PyObject *m_pyobj; // strong reference

    // Signal infrastructure
    std::vector<std::shared_ptr<ISlot<std::string>>> m_propSlots;
    std::vector<std::shared_ptr<ISlot<const std::shared_ptr<IComponentStatusChangeEventArgs> &>>>
        m_statusSlots;
    bool m_propBlocked = false;
    bool m_statusBlocked = false;
    std::mutex m_slotMutex;

    // Cached strings returned by reference
    mutable std::string m_cachedId;
    mutable std::string m_cachedCaption;
    mutable std::string m_cachedDescription;
    mutable std::string m_cachedRefDir;

    // Bridges for the Python component's data items, keyed by the wrapped
    // Python object so repeated calls return stable pointers.
    mutable std::vector<std::unique_ptr<PyComponentDataItemBridge>> m_itemBridges;

    // What a lifecycle method raised, and its entries for errors().
    PyObject *m_exception = nullptr;
    std::vector<ErrorEntry> m_failures;

    const IWorkflowComponent *m_workflow = nullptr; // borrowed

    // ----- helper: get a Python attr as std::string ---
    std::string pystr(const char *attr) const
    {
        PyGILState_STATE gs = PyGILState_Ensure();
        std::string result;
        PyObject *val = PyObject_GetAttrString(m_pyobj, attr);
        if (val && PyUnicode_Check(val))
        {
            const char *utf8 = PyUnicode_AsUTF8(val);
            if (utf8)
                result = utf8;
        }
        Py_XDECREF(val);
        if (PyErr_Occurred())
            PyErr_Print();
        PyGILState_Release(gs);
        return result;
    }

    // ----- helper: get a Python attr as int ---
    int pyint(const char *attr, int dflt = 0) const
    {
        PyGILState_STATE gs = PyGILState_Ensure();
        int result = dflt;
        PyObject *val = PyObject_GetAttrString(m_pyobj, attr);
        if (val && PyLong_Check(val))
            result = static_cast<int>(PyLong_AsLong(val));
        Py_XDECREF(val);
        if (PyErr_Occurred())
            PyErr_Print();
        PyGILState_Release(gs);
        return result;
    }

    // ----- helper: get a Python attr as bool ---
    bool pybool(const char *attr, bool dflt = false) const
    {
        PyGILState_STATE gs = PyGILState_Ensure();
        bool result = dflt;
        PyObject *val = PyObject_GetAttrString(m_pyobj, attr);
        if (val)
            result = PyObject_IsTrue(val) == 1;
        Py_XDECREF(val);
        if (PyErr_Occurred())
            PyErr_Print();
        PyGILState_Release(gs);
        return result;
    }

    // ----- helper: take the pending exception as this component's failure.
    // Needs the GIL. ---
    void fail()
    {
        PyRef raised = takeException();
        ErrorEntry entry;
        entry.severity = ErrorEntry::Severity::Fatal;
        entry.source = pystr("id");
        entry.message = describeException(raised.get());
        m_failures.push_back(std::move(entry));
        Py_XDECREF(std::exchange(m_exception, Py_XNewRef(raised.get())));
    }

    // ----- helper: call a lifecycle method, ignoring return ---
    void pycall(const char *method)
    {
        const GilGuard gil;
        if (!PyRef(PyObject_CallMethod(m_pyobj, method, nullptr)))
            fail();
    }

    // ----- helper: call validate(), return vector<string> ---
    std::vector<std::string> pycall_validate()
    {
        PyGILState_STATE gs = PyGILState_Ensure();
        std::vector<std::string> msgs;
        PyObject *ret = PyObject_CallMethod(m_pyobj, "validate", nullptr);
        if (!ret)
        {
            fail();
            msgs.push_back(m_failures.back().message);
        }
        if (ret && PyList_Check(ret))
        {
            Py_ssize_t n = PyList_Size(ret);
            msgs.reserve(static_cast<size_t>(n));
            for (Py_ssize_t i = 0; i < n; ++i)
            {
                PyObject *item = PyList_GetItem(ret, i); // borrowed
                if (item && PyUnicode_Check(item))
                {
                    const char *s = PyUnicode_AsUTF8(item);
                    if (s)
                        msgs.emplace_back(s);
                }
            }
        }
        Py_XDECREF(ret);
        if (PyErr_Occurred())
            PyErr_Print();
        PyGILState_Release(gs);
        return msgs;
    }

public:
    explicit PyModelComponentBridge(PyObject *obj) : m_pyobj(obj)
    {
        Py_INCREF(m_pyobj);
    }

    ~PyModelComponentBridge() override
    {
        const GilGuard gil;
        m_itemBridges.clear();
        Py_XDECREF(m_exception);
        Py_DECREF(m_pyobj);
    }

    // Non-copyable
    PyModelComponentBridge(const PyModelComponentBridge &) = delete;
    PyModelComponentBridge &operator=(const PyModelComponentBridge &) = delete;

    /// Get the wrapped Python object (borrowed reference).
    PyObject *pyObject() const { return m_pyobj; }

    /// What a lifecycle method last raised (borrowed), or null.
    PyObject *exception() const { return m_exception; }

    // ==================================================================
    // ISignal<std::string> — property changed
    // ==================================================================
    void connect(const std::shared_ptr<ISlot<std::string>> &slot) override
    {
        std::lock_guard<std::mutex> lk(m_slotMutex);
        m_propSlots.push_back(slot);
    }

    void disconnect(const std::shared_ptr<ISlot<std::string>> &slot) override
    {
        std::lock_guard<std::mutex> lk(m_slotMutex);
        m_propSlots.erase(
            std::remove(m_propSlots.begin(), m_propSlots.end(), slot),
            m_propSlots.end());
    }

    // ==================================================================
    // ISignal<const shared_ptr<IComponentStatusChangeEventArgs>&>
    // ==================================================================
    void connect(
        const std::shared_ptr<ISlot<const std::shared_ptr<IComponentStatusChangeEventArgs> &>> &slot) override
    {
        std::lock_guard<std::mutex> lk(m_slotMutex);
        m_statusSlots.push_back(slot);
    }

    void disconnect(
        const std::shared_ptr<ISlot<const std::shared_ptr<IComponentStatusChangeEventArgs> &>> &slot) override
    {
        std::lock_guard<std::mutex> lk(m_slotMutex);
        m_statusSlots.erase(
            std::remove(m_statusSlots.begin(), m_statusSlots.end(), slot),
            m_statusSlots.end());
    }

    // blockSignals — applies to both signal bases
    void blockSignals(bool block) override
    {
        std::lock_guard<std::mutex> lk(m_slotMutex);
        m_propBlocked = block;
        m_statusBlocked = block;
    }

    /// Emit a property-changed signal (callable from Python via Cython).
    void emitPropertyChanged(const std::string &propertyName)
    {
        std::lock_guard<std::mutex> lk(m_slotMutex);
        if (m_propBlocked)
            return;
        for (auto &slot : m_propSlots)
            (*slot)(*this, propertyName);
    }

    /// Emit a status-changed signal (callable from Python via Cython).
    void emitStatusChanged(
        const std::shared_ptr<IComponentStatusChangeEventArgs> &args)
    {
        std::lock_guard<std::mutex> lk(m_slotMutex);
        if (m_statusBlocked)
            return;
        for (auto &slot : m_statusSlots)
            (*slot)(*this, args);
    }

protected:
    void emit(std::string propertyName) override
    {
        emitPropertyChanged(propertyName);
    }

    void emit(const std::shared_ptr<IComponentStatusChangeEventArgs> &args) override
    {
        emitStatusChanged(args);
    }

public:
    // ==================================================================
    // IDescription
    // ==================================================================
    [[nodiscard]] const std::string &caption() const override
    {
        m_cachedCaption = pystr("caption");
        return m_cachedCaption;
    }

    void setCaption(const std::string &cap) override
    {
        PyGILState_STATE gs = PyGILState_Ensure();
        PyObject *val = PyUnicode_FromStringAndSize(cap.data(),
                                                    static_cast<Py_ssize_t>(cap.size()));
        if (val)
        {
            PyObject_SetAttrString(m_pyobj, "caption", val);
            Py_DECREF(val);
        }
        if (PyErr_Occurred())
            PyErr_Print();
        PyGILState_Release(gs);
    }

    [[nodiscard]] const std::string &description() const override
    {
        m_cachedDescription = pystr("description");
        return m_cachedDescription;
    }

    void setDescription(const std::string &desc) override
    {
        PyGILState_STATE gs = PyGILState_Ensure();
        PyObject *val = PyUnicode_FromStringAndSize(desc.data(),
                                                    static_cast<Py_ssize_t>(desc.size()));
        if (val)
        {
            PyObject_SetAttrString(m_pyobj, "description", val);
            Py_DECREF(val);
        }
        if (PyErr_Occurred())
            PyErr_Print();
        PyGILState_Release(gs);
    }

    // ==================================================================
    // IIdentity
    // ==================================================================
    [[nodiscard]] const std::string &id() const override
    {
        m_cachedId = pystr("id");
        return m_cachedId;
    }

    // ==================================================================
    // IModelComponent
    // ==================================================================
    [[nodiscard]] IModelComponentInfo *componentInfo() const override
    {
        // Python components don't expose a C++ IModelComponentInfo.
        return nullptr;
    }

    [[nodiscard]] ComponentStatus status() const override
    {
        return m_exception ? HydroCouple::IModelComponent::ComponentStatus::Failed
                           : static_cast<ComponentStatus>(pyint("status"));
    }

    [[nodiscard]] std::vector<IArgument *> arguments() const override
    {
        return bridgedItems<IArgument>("arguments");
    }

    [[nodiscard]] std::vector<IInput *> inputs() const override
    {
        return bridgedItems<IInput>("inputs");
    }

    [[nodiscard]] std::vector<IOutput *> outputs() const override
    {
        return bridgedItems<IOutput>("outputs");
    }

    /*!
     * \brief The C++ side of each data item in a sequence attribute.
     *
     * An item that wraps a C++ object is that object. Any other gets a bridge,
     * one per Python object whichever attribute names it, so that pointers
     * stay stable across calls.
     *
     * \throws std::runtime_error when the attribute raises, or holds an item
     *         that is no \p Item.
     */
    template <typename Item>
    [[nodiscard]] std::vector<Item *> bridgedItems(const char *attribute) const
    {
        const GilGuard gil;
        const PyRef value(PyObject_GetAttrString(m_pyobj, attribute));
        const PyRef list(value ? PySequence_Fast(value.get(), "data items must be a sequence")
                               : nullptr);
        if (!list)
            throwPythonError();
        std::vector<Item *> items;
        for (Py_ssize_t i = 0; i < PySequence_Fast_GET_SIZE(list.get()); ++i)
        {
            auto *item = dynamic_cast<Item *>(itemFor(PySequence_Fast_GET_ITEM(list.get(), i)));
            if (!item)
                throw std::runtime_error("item " + std::to_string(i) + " of " + attribute +
                                         " is not of the kind that belongs there");
            items.push_back(item);
        }
        return items;
    }

    /// The C++ side of one of this component's data items. Needs the GIL.
    IComponentDataItem *itemFor(PyObject *object) const
    {
        if (IComponentDataItem *native = wrapperHooks().itemOf(object))
            return native;
        for (const auto &existing : m_itemBridges)
            if (existing->pyObject() == object)
                return existing.get();
        m_itemBridges.push_back(
            makeItemBridge(object, const_cast<PyModelComponentBridge *>(this)));
        return m_itemBridges.back().get();
    }

    [[nodiscard]] std::vector<IComponentDataItem *> results() const override
    {
        return bridgedItems<IComponentDataItem>("results");
    }

    [[nodiscard]] std::vector<IComponentDataItem *> states() const override
    {
        // A Python component that predates states() reports none.
        {
            const GilGuard gil;
            if (!PyObject_HasAttrString(m_pyobj, "states"))
                return {};
        }
        return bridgedItems<IComponentDataItem>("states");
    }

    void initialize() override
    {
        {
            const GilGuard gil;
            Py_CLEAR(m_exception);
            m_failures.clear();
        }
        pycall("initialize");
    }

    [[nodiscard]] std::vector<std::string> validate() override
    {
        return pycall_validate();
    }

    void prepare() override { pycall("prepare"); }

    void update(const std::vector<IOutput *> &requiredOutputs = {}) override
    {
        if (requiredOutputs.empty())
            return pycall("update");
        const GilGuard gil;
        const PyRef outputs(PyList_New(0));
        for (IOutput *output : requiredOutputs)
        {
            const PyRef item = pythonItem(output);
            if (!outputs || !item || PyList_Append(outputs.get(), item.get()) != 0)
                return fail();
        }
        if (!PyRef(PyObject_CallMethod(m_pyobj, "update", "O", outputs.get())))
            fail();
    }

    void finish() override { pycall("finish"); }

    [[nodiscard]] const IWorkflowComponent *workflow() const override
    {
        return m_workflow;
    }

    /// Kept here and not given to the Python component, which nothing would
    /// tell when the workflow is destroyed.
    void setWorkflow(const IWorkflowComponent *workflow) override { m_workflow = workflow; }

    // ==================================================================
    // Capabilities — translate the Python set of Capability IntEnums
    // ==================================================================
    [[nodiscard]] std::set<Capability> capabilities() const override
    {
        PyGILState_STATE gs = PyGILState_Ensure();
        std::set<Capability> caps;
        PyObject *ret = PyObject_CallMethod(m_pyobj, "capabilities", nullptr);
        if (ret)
        {
            PyObject *iter = PyObject_GetIter(ret);
            if (iter)
            {
                PyObject *item;
                while ((item = PyIter_Next(iter)) != nullptr)
                {
                    long v = PyLong_AsLong(item);
                    if (v >= 0 && !PyErr_Occurred())
                        caps.insert(static_cast<Capability>(v));
                    Py_DECREF(item);
                }
                Py_DECREF(iter);
            }
        }
        Py_XDECREF(ret);
        if (PyErr_Occurred())
            PyErr_Print();
        PyGILState_Release(gs);
        return caps;
    }

    // ==================================================================
    // Error queue — translate the Python list of ErrorEntry dataclasses
    // ==================================================================
    [[nodiscard]] std::vector<ErrorEntry> errors(bool clearAfterRead = false) override
    {
        PyGILState_STATE gs = PyGILState_Ensure();
        std::vector<ErrorEntry> entries;
        PyObject *ret = PyObject_CallMethod(
            m_pyobj, "errors", "O", clearAfterRead ? Py_True : Py_False);
        if (ret)
        {
            PyObject *iter = PyObject_GetIter(ret);
            if (iter)
            {
                PyObject *item;
                while ((item = PyIter_Next(iter)) != nullptr)
                {
                    ErrorEntry e;
                    PyObject *sev = PyObject_GetAttrString(item, "severity");
                    PyObject *code = PyObject_GetAttrString(item, "code");
                    PyObject *src = PyObject_GetAttrString(item, "source");
                    PyObject *msg = PyObject_GetAttrString(item, "message");
                    if (sev && PyLong_Check(sev))
                        e.severity = static_cast<ErrorEntry::Severity>(PyLong_AsLong(sev));
                    if (code && PyLong_Check(code))
                        e.code = static_cast<int32_t>(PyLong_AsLong(code));
                    if (src && PyUnicode_Check(src))
                    {
                        const char *s = PyUnicode_AsUTF8(src);
                        if (s) e.source = s;
                    }
                    if (msg && PyUnicode_Check(msg))
                    {
                        const char *s = PyUnicode_AsUTF8(msg);
                        if (s) e.message = s;
                    }
                    Py_XDECREF(sev);
                    Py_XDECREF(code);
                    Py_XDECREF(src);
                    Py_XDECREF(msg);
                    entries.push_back(std::move(e));
                    Py_DECREF(item);
                }
                Py_DECREF(iter);
            }
        }
        Py_XDECREF(ret);
        if (PyErr_Occurred())
            PyErr_Print();
        PyGILState_Release(gs);
        entries.insert(entries.end(), m_failures.begin(), m_failures.end());
        if (clearAfterRead)
            m_failures.clear();
        return entries;
    }

    // ==================================================================
    // Reference directory
    // ==================================================================
    [[nodiscard]] std::string referenceDirectory() const override
    {
        return pystr("reference_directory");
    }

    void setReferenceDirectory(const std::string &dir) override
    {
        const GilGuard gil;
        const PyRef value(PyUnicode_FromStringAndSize(
            dir.data(), static_cast<Py_ssize_t>(dir.size())));
        if (!value || PyObject_SetAttrString(m_pyobj, "reference_directory", value.get()) != 0)
            throwPythonError();
    }
};

// ============================================================================
// PyTimeModelComponentBridge
// ============================================================================

/// A point in time or a period, as last read from Python. Its values are set
/// by the bridge that owns it, so its signal never fires.
class PyTimeValue final : public virtual Temporal::ITimeSpan
{
public:
    double day = 0.0;    ///< Julian day, the start of a period.
    double length = 0.0; ///< Length of a period in days.

    void connect(const std::shared_ptr<ISlot<std::string>> &) override {}
    void disconnect(const std::shared_ptr<ISlot<std::string>> &) override {}
    void blockSignals(bool) override {}

    [[nodiscard]] double julianDay() const override { return day; }
    [[nodiscard]] double modifiedJulianDay() const override { return day - 2400000.5; }
    [[nodiscard]] double serialDate() const override { return day - 1721058.5; }
    [[nodiscard]] double duration() const override { return length; }
    [[nodiscard]] double endJulianDay() const override { return day + length; }

protected:
    void emit(std::string) override {}
};

/// The bridge of a Python component with a clock (hydrocouple.temporal's
/// ITimeModelComponent).
class PyTimeModelComponentBridge final : public PyModelComponentBridge,
                                         public virtual Temporal::ITimeModelComponent
{
    mutable PyTimeValue m_now;
    mutable PyTimeValue m_period;

    static double real(PyObject *object, const char *attribute)
    {
        const PyRef value(PyObject_GetAttrString(object, attribute));
        const double result = value ? PyFloat_AsDouble(value.get()) : -1.0;
        if (PyErr_Occurred())
            throwPythonError();
        return result;
    }

public:
    using PyModelComponentBridge::PyModelComponentBridge;

    [[nodiscard]] Temporal::IDateTime *currentDateTime() const override
    {
        const GilGuard gil;
        const PyRef now(PyObject_GetAttrString(pyObject(), "current_date_time"));
        if (!now)
            throwPythonError();
        if (now.get() == Py_None)
            return nullptr;
        m_now.day = real(now.get(), "julian_day");
        return &m_now;
    }

    [[nodiscard]] Temporal::ITimeSpan *simulationPeriod() const override
    {
        const GilGuard gil;
        const PyRef period(PyObject_GetAttrString(pyObject(), "simulation_period"));
        if (!period)
            throwPythonError();
        if (period.get() == Py_None)
            return nullptr;
        m_period.day = real(period.get(), "julian_day");
        m_period.length = real(period.get(), "duration");
        return &m_period;
    }

    [[nodiscard]] double nextDateTimeJulianDay() const override
    {
        const GilGuard gil;
        return real(pyObject(), "next_date_time_julian_day");
    }
};

// ============================================================================
// Factory helper — callable from Cython
// ============================================================================
/// The bridge \p pyobj needs: one with a clock when it is a time model component.
inline IModelComponent *make_py_component_bridge(PyObject *pyobj)
{
    const PyRef temporal(PyImport_ImportModule("hydrocouple.temporal"));
    const PyRef type(temporal ? PyObject_GetAttrString(temporal.get(), "ITimeModelComponent")
                              : nullptr);
    const int timed = type ? PyObject_IsInstance(pyobj, type.get()) : -1;
    if (timed < 0)
        throwPythonError();
    if (timed)
        return new PyTimeModelComponentBridge(pyobj);
    return new PyModelComponentBridge(pyobj);
}

/// The Python component behind a bridge (borrowed), or null for a C++ one.
inline PyObject *python_component_of(IModelComponent *component)
{
    const auto *bridge = dynamic_cast<PyModelComponentBridge *>(component);
    return bridge ? bridge->pyObject() : nullptr;
}

/// Tells the slots of a bridged Python component that a property changed.
inline void emit_property_changed(IModelComponent *component, const std::string &propertyName)
{
    dynamic_cast<PyModelComponentBridge &>(*component).emitPropertyChanged(propertyName);
}

/// What a lifecycle method of a bridged Python component last raised
/// (borrowed), or null.
inline PyObject *python_exception_of(IModelComponent *component)
{
    const auto *bridge = dynamic_cast<PyModelComponentBridge *>(component);
    return bridge ? bridge->exception() : nullptr;
}

} // namespace Python
} // namespace HydroCouple
