/*
 * py_metadata_bridge.h
 *
 * C++ copies of the dimensions and value definitions of Python data items.
 * They only describe, so a copy of what they say is enough; an item makes a
 * new one when its Python side says something else.
 */
#pragma once

#include <Python.h>
#include "hydrocouple.h"
#include "py_bridge_support.h"

#include <array>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace HydroCouple {
namespace Python {

/// Reads a Python object's attributes, and keeps in key() what it has read, so
/// that two objects that say the same have the same key. Use only with the
/// GIL held; what the object raises is thrown as a C++ exception.
class AttributeReader
{
    PyObject *m_object; // borrowed
    std::string &m_key;

public:
    AttributeReader(PyObject *object, std::string &key) : m_object(object), m_key(key) {}

    PyObject *object() const { return m_object; }
    std::string &key() const { return m_key; }

    PyRef get(const char *name) const
    {
        PyRef value(PyObject_GetAttrString(m_object, name));
        if (!value)
            throwPythonError();
        return value;
    }

    std::string add(std::string text) const
    {
        m_key += std::to_string(text.size()) + ':' + text;
        return text;
    }

    double add(PyObject *value) const
    {
        const double number = PyFloat_AsDouble(value);
        if (PyErr_Occurred())
            throwPythonError();
        m_key.append(reinterpret_cast<const char *>(&number), sizeof number);
        return number;
    }

    std::string text(const char *name) const { return add(textOf(get(name).get())); }
    double number(const char *name) const { return add(get(name).get()); }

    template <typename Enum>
    Enum choice(const char *name) const
    {
        return static_cast<Enum>(static_cast<int>(number(name)));
    }
};

/// Caption and description. A copy does not change, so its signals are quiet.
template <typename Interface>
class DescriptionCopy : public virtual Interface
{
    std::string m_caption, m_description;

public:
    explicit DescriptionCopy(const AttributeReader &from)
        : m_caption(from.text("caption")), m_description(from.text("description")) {}

    [[nodiscard]] const std::string &caption() const override { return m_caption; }
    void setCaption(const std::string &caption) override { m_caption = caption; }
    [[nodiscard]] const std::string &description() const override { return m_description; }
    void setDescription(const std::string &text) override { m_description = text; }

    void connect(const std::shared_ptr<ISlot<std::string>> &) override {}
    void disconnect(const std::shared_ptr<ISlot<std::string>> &) override {}
    void blockSignals(bool) override {}

protected:
    void emit(std::string) override {}
};

class DimensionCopy final : public DescriptionCopy<IDimension>
{
    std::string m_id;
    LengthType m_lengthType;
    DimensionRole m_role;

public:
    explicit DimensionCopy(const AttributeReader &from)
        : DescriptionCopy(from), m_id(from.text("id")),
          m_lengthType(from.choice<LengthType>("length_type")),
          m_role(from.choice<DimensionRole>("role")) {}

    [[nodiscard]] const std::string &id() const override { return m_id; }
    [[nodiscard]] LengthType lengthType() const override { return m_lengthType; }
    [[nodiscard]] DimensionRole role() const override { return m_role; }
};

class UnitDimensionsCopy final : public DescriptionCopy<IUnitDimensions>
{
    std::array<double, 10> m_powers{}; // by FundamentalUnitDimension

public:
    explicit UnitDimensionsCopy(const AttributeReader &from) : DescriptionCopy(from)
    {
        const PyRef core(PyImport_ImportModule("hydrocouple.core"));
        for (size_t i = 0; core && i < m_powers.size(); ++i)
        {
            const PyRef dimension(PyObject_CallMethod(
                core.get(), "FundamentalUnitDimension", "i", static_cast<int>(i)));
            if (!dimension)
                break;
            const PyRef power(PyObject_CallMethod(from.object(), "power", "O", dimension.get()));
            if (!power)
                break;
            m_powers[i] = from.add(power.get());
        }
        if (PyErr_Occurred())
            throwPythonError();
    }

    [[nodiscard]] double power(FundamentalUnitDimension dimension) const override
    {
        return m_powers.at(static_cast<size_t>(dimension));
    }
};

class UnitCopy final : public DescriptionCopy<IUnit>
{
    std::unique_ptr<IUnitDimensions> m_dimensions;
    double m_factor, m_offset;
    std::string m_symbol, m_ucumCode;

public:
    explicit UnitCopy(const AttributeReader &from)
        : DescriptionCopy(from), m_factor(from.number("conversion_factor_to_si")),
          m_offset(from.number("offset_to_si")), m_symbol(from.text("symbol")),
          m_ucumCode(from.text("ucum_code"))
    {
        const PyRef dimensions = from.get("dimensions");
        m_dimensions = std::make_unique<UnitDimensionsCopy>(
            AttributeReader(dimensions.get(), from.key()));
    }

    [[nodiscard]] IUnitDimensions *dimensions() const override { return m_dimensions.get(); }
    [[nodiscard]] double conversionFactorToSI() const override { return m_factor; }
    [[nodiscard]] double offsetToSI() const override { return m_offset; }
    [[nodiscard]] std::string symbol() const override { return m_symbol; }
    [[nodiscard]] std::string ucumCode() const override { return m_ucumCode; }
};

/// What quantities and qualities have in common.
template <typename Interface>
class ValueDefinitionCopy : public DescriptionCopy<Interface>
{
    ValueKind m_kind;
    std::string m_standardName, m_conceptURI;
    double m_missing, m_default;

public:
    explicit ValueDefinitionCopy(const AttributeReader &from)
        : DescriptionCopy<Interface>(from), m_kind(from.choice<ValueKind>("value_kind")),
          m_standardName(from.text("standard_name")), m_conceptURI(from.text("concept_uri")),
          m_missing(from.number("missing_value")), m_default(from.number("default_value")) {}

    [[nodiscard]] ValueKind valueKind() const override { return m_kind; }
    [[nodiscard]] std::string standardName() const override { return m_standardName; }
    [[nodiscard]] std::string conceptURI() const override { return m_conceptURI; }
    [[nodiscard]] double missingValue() const override { return m_missing; }
    [[nodiscard]] double defaultValue() const override { return m_default; }
};

class QuantityCopy final : public ValueDefinitionCopy<IQuantity>
{
    std::unique_ptr<IUnit> m_unit;
    double m_min, m_max;

public:
    explicit QuantityCopy(const AttributeReader &from)
        : ValueDefinitionCopy(from), m_min(from.number("min_value")), m_max(from.number("max_value"))
    {
        const PyRef unit = from.get("unit");
        if (unit.get() != Py_None)
            m_unit = std::make_unique<UnitCopy>(AttributeReader(unit.get(), from.key()));
    }

    [[nodiscard]] IUnit *unit() const override { return m_unit.get(); }
    [[nodiscard]] double minValue() const override { return m_min; }
    [[nodiscard]] double maxValue() const override { return m_max; }
};

class QualityCopy final : public ValueDefinitionCopy<IQuality>
{
    std::vector<std::string> m_categories;
    bool m_ordered;

public:
    explicit QualityCopy(const AttributeReader &from)
        : ValueDefinitionCopy(from), m_ordered(from.number("is_ordered") != 0)
    {
        const PyRef categories(PySequence_List(from.get("categories").get()));
        if (!categories)
            throwPythonError();
        for (Py_ssize_t i = 0; i < PyList_GET_SIZE(categories.get()); ++i)
            m_categories.push_back(from.add(textOf(PyList_GET_ITEM(categories.get(), i))));
    }

    [[nodiscard]] std::vector<std::string> categories() const override { return m_categories; }
    [[nodiscard]] bool isOrdered() const override { return m_ordered; }
};

/// The copies an item has given out. They stay until the item goes, because
/// C++ may hold on to them.
template <typename Interface>
class Copies
{
    std::map<std::string, std::unique_ptr<Interface>> m_byKey;

public:
    template <typename Copy>
    Interface *of(PyObject *object, std::string key = {})
    {
        auto copy = std::make_unique<Copy>(AttributeReader(object, key));
        return m_byKey.try_emplace(std::move(key), std::move(copy)).first->second.get();
    }
};

} // namespace Python
} // namespace HydroCouple
