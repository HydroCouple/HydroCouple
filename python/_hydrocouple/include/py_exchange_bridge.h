/*
 * py_exchange_bridge.h
 *
 * The bridges of a Python component's arguments, inputs and outputs: C++ sees
 * an IArgument, IInput or IOutput and every question goes to the Python
 * object that implements the matching hydrocouple.core class.
 *
 * Connections. IOutput::addConsumer() is the one entry point for wiring, and
 * for a Python output the bridge carries it out: it asks the input, and keeps
 * the consumers and the adapted outputs. The Python output is not told and
 * its own add_consumer() is not called; it only has to answer update_values()
 * and get_values_into(). A Python input is told its provider: set_provider()
 * receives the provider's own Python object when it has one, and a wrapper
 * otherwise.
 */
#pragma once

#include "py_bridge_support.h"
#include "py_data_item_bridge.h"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace HydroCouple {
namespace Python {

/// The Python object for a C++ item: its own when it is a bridged Python
/// item, else a wrapper. None for null. Needs the GIL.
inline PyRef pythonItem(IComponentDataItem *item)
{
    if (!item)
        return PyRef(Py_NewRef(Py_None));
    if (const auto *bridge = dynamic_cast<PyComponentDataItemBridge *>(item))
        return PyRef(Py_NewRef(bridge->pyObject()));
    return PyRef(wrapperHooks().wrapItem(item));
}

/// Reads the (ok, text..., message) tuple a Python method returned. Needs the GIL.
inline bool readOutcome(const PyRef &result, std::string *value, std::string &message)
{
    message.clear();
    if (!result)
    {
        message = takeExceptionText();
        return false;
    }
    const Py_ssize_t size = value ? 3 : 2;
    if (!PyTuple_Check(result.get()) || PyTuple_GET_SIZE(result.get()) != size)
    {
        message = value ? "it did not return (ok, value, message)"
                        : "it did not return (ok, message)";
        return false;
    }
    if (value)
        *value = textOf(PyTuple_GET_ITEM(result.get(), 1));
    message = textOf(PyTuple_GET_ITEM(result.get(), size - 1));
    return PyObject_IsTrue(PyTuple_GET_ITEM(result.get(), 0)) == 1;
}

// ============================================================================
// PyArgumentBridge
// ============================================================================
class PyArgumentBridge final : public PyComponentDataItemBridge, public virtual IArgument
{
    /// An int attribute (the enums are IntEnum).
    int number(const char *attribute) const
    {
        const GilGuard gil;
        const PyRef value(PyObject_GetAttrString(pyObject(), attribute));
        const long result = value ? PyLong_AsLong(value.get()) : -1;
        if (PyErr_Occurred())
            throwPythonError();
        return static_cast<int>(result);
    }

    bool flag(const char *attribute) const
    {
        const GilGuard gil;
        const PyRef value(PyObject_GetAttrString(pyObject(), attribute));
        const int result = value ? PyObject_IsTrue(value.get()) : -1;
        if (result < 0)
            throwPythonError();
        return result == 1;
    }

public:
    using PyComponentDataItemBridge::PyComponentDataItemBridge;

    [[nodiscard]] ArgumentRole role() const override
    {
        return static_cast<ArgumentRole>(number("role"));
    }

    [[nodiscard]] bool isOptional() const override { return flag("is_optional"); }

    [[nodiscard]] bool isReadOnly() const override { return flag("is_read_only"); }

    [[nodiscard]] std::string toString() const override
    {
        const GilGuard gil;
        const PyRef text(PyObject_Str(pyObject()));
        if (!text)
            throwPythonError();
        return textOf(text.get());
    }

    void saveData() override
    {
        const GilGuard gil;
        if (!PyRef(PyObject_CallMethod(pyObject(), "save_data", nullptr)))
            throwPythonError();
    }

    [[nodiscard]] std::vector<std::string> fileFilters() const override
    {
        const GilGuard gil;
        const PyRef value(PyObject_GetAttrString(pyObject(), "file_filters"));
        const PyRef list(value ? PySequence_Fast(value.get(), "file_filters must be a sequence")
                               : nullptr);
        if (!list)
            throwPythonError();
        std::vector<std::string> filters;
        for (Py_ssize_t i = 0; i < PySequence_Fast_GET_SIZE(list.get()); ++i)
            filters.push_back(textOf(PySequence_Fast_GET_ITEM(list.get(), i)));
        return filters;
    }

    /// None: Python types have no C++ type_info.
    [[nodiscard]] std::vector<const std::type_info *> validComponentDataItemTypes() const override
    {
        return {};
    }

    [[nodiscard]] bool isValidArgType(ArgumentInputType type) const override
    {
        const GilGuard gil;
        const PyRef result(PyObject_CallMethod(pyObject(), "is_valid_arg_type", "i",
                                               static_cast<int>(type)));
        if (!result)
            throwPythonError();
        return PyObject_IsTrue(result.get()) == 1;
    }

    [[nodiscard]] ArgumentInputType currentArgumentInputType() const override
    {
        return static_cast<ArgumentInputType>(number("current_argument_input_type"));
    }

    [[nodiscard]] bool initialize(const std::string &value, ArgumentInputType type,
                                  std::string &message) override
    {
        const GilGuard gil;
        return readOutcome(PyRef(PyObject_CallMethod(
                               pyObject(), "initialize", "s#i", value.data(),
                               static_cast<Py_ssize_t>(value.size()), static_cast<int>(type))),
                           nullptr, message);
    }

    [[nodiscard]] bool initialize(const IComponentDataItem &item, std::string &message) override
    {
        const GilGuard gil;
        const PyRef source = pythonItem(const_cast<IComponentDataItem *>(&item));
        return readOutcome(PyRef(source ? PyObject_CallMethod(pyObject(), "initialize", "O",
                                                              source.get())
                                        : nullptr),
                           nullptr, message);
    }

    [[nodiscard]] bool serialize(ArgumentInputType type, std::string &value,
                                 std::string &message) const override
    {
        const GilGuard gil;
        return readOutcome(PyRef(PyObject_CallMethod(pyObject(), "serialize", "i",
                                                     static_cast<int>(type))),
                           &value, message);
    }
};

// ============================================================================
// PyInputBridge
// ============================================================================
class PyInputBridge final : public PyComponentDataItemBridge, public virtual IInput
{
    IOutput *m_provider = nullptr; // borrowed; removed through removeConsumer()

public:
    using PyComponentDataItemBridge::PyComponentDataItemBridge;

    [[nodiscard]] IOutput *provider() const override { return m_provider; }

    [[nodiscard]] bool setProvider(IOutput *provider) override
    {
        const GilGuard gil;
        const PyRef source = pythonItem(provider);
        const PyRef taken(source ? PyObject_CallMethod(pyObject(), "set_provider", "O",
                                                       source.get())
                                 : nullptr);
        if (!taken)
            throwPythonError();
        if (PyObject_IsTrue(taken.get()) != 1)
            return false;
        m_provider = provider;
        return true;
    }

    [[nodiscard]] bool canConsume(IOutput *provider, std::string &message) const override
    {
        const GilGuard gil;
        const PyRef source = pythonItem(provider);
        return readOutcome(PyRef(source ? PyObject_CallMethod(pyObject(), "can_consume", "O",
                                                              source.get())
                                        : nullptr),
                           nullptr, message);
    }
};

// ============================================================================
// PyOutputBridge
// ============================================================================
class PyOutputBridge final : public PyComponentDataItemBridge, public virtual IOutput
{
    std::vector<IInput *> m_consumers;       // borrowed, as IOutput says
    std::vector<IAdaptedOutput *> m_adapted; // borrowed, as IOutput says

public:
    using PyComponentDataItemBridge::PyComponentDataItemBridge;

    [[nodiscard]] std::vector<IInput *> consumers() const override { return m_consumers; }

    void addConsumer(IInput *consumer, const IIdentity *providerRole = nullptr) override
    {
        if (!consumer || std::find(m_consumers.begin(), m_consumers.end(), consumer) !=
                             m_consumers.end())
            return;
        std::string why;
        bool wired = false;
        if (auto *multi = dynamic_cast<IMultiInput *>(consumer))
            wired = multi->canConsume(this, why, providerRole) &&
                    multi->addProvider(this, providerRole);
        else if (providerRole)
            why = "provider role \"" + providerRole->id() +
                  "\" given for an input that is not a multi-input";
        else
            wired = consumer->canConsume(this, why) && consumer->setProvider(this);
        if (!wired)
            throw std::invalid_argument("Output \"" + id() + "\" cannot be consumed by input \"" +
                                        consumer->id() + "\"" + (why.empty() ? "" : ": " + why));
        m_consumers.push_back(consumer);
    }

    [[nodiscard]] bool removeConsumer(IInput *consumer) override
    {
        const auto found = std::find(m_consumers.begin(), m_consumers.end(), consumer);
        if (found == m_consumers.end())
            return false;
        m_consumers.erase(found);
        if (auto *multi = dynamic_cast<IMultiInput *>(consumer))
            (void)multi->removeProvider(this);
        else
            (void)consumer->setProvider(nullptr);
        return true;
    }

    [[nodiscard]] std::vector<IAdaptedOutput *> adaptedOutputs() const override
    {
        return m_adapted;
    }

    void addAdaptedOutput(IAdaptedOutput *adapted) override
    {
        if (adapted && std::find(m_adapted.begin(), m_adapted.end(), adapted) == m_adapted.end())
            m_adapted.push_back(adapted);
    }

    [[nodiscard]] bool removeAdaptedOutput(IAdaptedOutput *adapted) override
    {
        const auto found = std::find(m_adapted.begin(), m_adapted.end(), adapted);
        if (found == m_adapted.end())
            return false;
        m_adapted.erase(found);
        return true;
    }

    void updateValues(const IInput *query) override
    {
        const GilGuard gil;
        const PyRef asking = pythonItem(const_cast<IInput *>(query));
        if (!asking || !PyRef(PyObject_CallMethod(pyObject(), "update_values", "O", asking.get())))
            throwPythonError();
    }
};

/*!
 * \brief The bridge a Python data item needs: that of an argument, an input or
 *        an output, by the hydrocouple.core class it implements. Needs the GIL.
 * \throws std::runtime_error for an item that cannot be bridged.
 */
inline std::unique_ptr<PyComponentDataItemBridge> makeItemBridge(PyObject *item,
                                                                IModelComponent *owner)
{
    const PyRef core(PyImport_ImportModule("hydrocouple.core"));
    const auto implements = [&](const char *name) {
        const PyRef type(core ? PyObject_GetAttrString(core.get(), name) : nullptr);
        const int answer = type ? PyObject_IsInstance(item, type.get()) : -1;
        if (answer < 0)
            throwPythonError();
        return answer == 1;
    };
    if (implements("IArgument"))
        return std::make_unique<PyArgumentBridge>(item, owner);
    if (implements("IMultiInput"))
        throw std::runtime_error("an input with several providers (IMultiInput) written in "
                                 "Python cannot be used from C++ yet");
    if (implements("IInput"))
        return std::make_unique<PyInputBridge>(item, owner);
    if (implements("IOutput"))
        return std::make_unique<PyOutputBridge>(item, owner);
    return std::make_unique<PyComponentDataItemBridge>(item, owner);
}

} // namespace Python
} // namespace HydroCouple
