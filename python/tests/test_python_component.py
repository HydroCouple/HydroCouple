"""A component written in Python, seen from C++.

Adding it to a compiled workflow puts it behind a bridge; the workflow then
hands out a wrapper of the bridge. Every call in these tests through that
wrapper goes from Python into C++ and, through the bridge, back to the Python
component, which is the way a compiled host reaches it.
"""

import gc
import weakref

import numpy as np
import pytest

from hydrocouple.core import (
    ArgumentInputType,
    ArgumentRole,
    ComponentStatus,
    DimensionRole,
    ErrorEntry,
    FundamentalUnitDimension,
    IQuality,
    IQuantity,
    IUnit,
    IUnitDimensions,
    LengthType,
    ValueKind,
)
from python_component import START, Described, Elements, Multiplier, Source

from _hydrocouple import _temporal
from _hydrocouple._testing import BindingFixture

JSON = ArgumentInputType.JSON


@pytest.fixture
def native():
    return BindingFixture()


def bridged(native, component):
    """``component`` as the workflow sees it."""
    assert native.workflow.add_model_component(component)
    return native.workflow.model_components[-1]


def read(item, size=4):
    values = np.empty(size)
    ok, message = item.get_values_into(values, (0,), (size,))
    assert ok, message
    return values.tolist()


class TestConfiguration:
    def test_an_argument_is_read_and_set(self, native):
        component = Multiplier()
        (factor,) = bridged(native, component).arguments
        assert factor.id == "factor"
        assert factor.role == ArgumentRole.Parameter
        assert factor.is_optional and not factor.is_read_only
        assert factor.file_filters == ["Text (*.txt)"]
        assert factor.is_valid_arg_type(JSON)
        assert not factor.is_valid_arg_type(ArgumentInputType.XML)
        assert factor.current_argument_input_type == JSON
        assert factor.initialize("2.5", JSON) == (True, "")
        assert component.factor.values[0] == 2.5
        assert str(factor) == "2.5"
        assert factor.serialize(JSON) == (True, "2.5", "")
        factor.save_data()
        assert component.factor.saved

    def test_an_argument_says_why_it_refuses(self, native):
        (factor,) = bridged(native, Multiplier()).arguments
        assert factor.initialize("fast", JSON) == (
            False, "factor: 'fast' is not a number")

    def test_an_argument_reads_a_compiled_item(self, native):
        component = Multiplier()
        (factor,) = bridged(native, component).arguments
        discharge = native.component.outputs[0]
        discharge.set_values_from(np.array([7.0]), (0,), (1,))
        assert factor.initialize(discharge, None) == (True, "")
        assert component.factor.values[0] == 7.0

    def test_the_reference_directory_reaches_python(self, native):
        component = Multiplier()
        wrapper = bridged(native, component)
        wrapper.reference_directory = "/data/río"
        assert component.reference_directory == "/data/río"
        assert wrapper.reference_directory == "/data/río"


class Velocity(Described, IQuantity, IUnit, IUnitDimensions):
    """Feet per second: the quantity, its unit and the unit's dimensions."""

    value_kind = ValueKind.Intensive
    standard_name = "sea_water_speed"
    concept_uri = ""
    missing_value = float("nan")
    default_value = 0.5
    min_value, max_value = 0.0, 30.0
    unit = dimensions = property(lambda self: self)
    conversion_factor_to_si, offset_to_si = 0.3048, 0.0
    symbol, ucum_code = "ft s-1", "[ft_i]/s"

    def power(self, dimension):
        assert isinstance(dimension, FundamentalUnitDimension)
        return {FundamentalUnitDimension.Length: 1, FundamentalUnitDimension.Time: -1}.get(dimension, 0)


class Cover(Described, IQuality):
    value_kind = ValueKind.Unknown
    standard_name = concept_uri = ""
    missing_value, default_value = -1, 0
    categories = ["bare", "forêt"]
    is_ordered = True


def facts(definition, *names):
    return {name: getattr(definition, name) for name in names}


VALUE = ("caption", "description", "value_kind", "standard_name", "concept_uri", "default_value")
UNIT = ("caption", "conversion_factor_to_si", "offset_to_si", "symbol", "ucum_code")


class TestDescriptions:
    """Dimensions and value definitions reach C++ as copies."""

    def test_dimensions(self, native):
        component = Multiplier()
        outflow = bridged(native, component).outputs[0]
        (axis,) = outflow.dimensions
        assert (axis.id, axis.length_type, axis.role) == (
            "element", LengthType.Static, DimensionRole.Entity)
        component.product.dimensions = [Elements("row"), Elements("column", "Column")]
        assert [axis.id for axis in outflow.dimensions] == ["row", "column"]
        assert outflow.dimensions[1].caption == "Column"
        assert axis.id == "element"  # what C++ still holds stays valid

    def test_a_quantity(self, native):
        component = Multiplier()
        outflow = bridged(native, component).outputs[0]
        assert outflow.value_definition is None
        speed = component.product.value_definition = Velocity("speed", "Speed", "Of the water")
        seen = outflow.value_definition
        assert facts(seen, *VALUE, "min_value", "max_value") == facts(speed, *VALUE, "min_value", "max_value")
        assert np.isnan(seen.missing_value)
        assert facts(seen.unit, *UNIT) == facts(speed, *UNIT)
        powers = {dimension: seen.unit.dimensions.power(dimension) for dimension in FundamentalUnitDimension}
        assert {d: p for d, p in powers.items() if p} == {
            FundamentalUnitDimension.Length: 1, FundamentalUnitDimension.Time: -1}
        speed.symbol = "m s-1"
        assert outflow.value_definition.unit.symbol == "m s-1"
        assert seen.unit.symbol == "ft s-1"

    def test_a_quantity_passed_on_from_cpp(self, native):
        component = Multiplier()
        outflow = bridged(native, component).outputs[0]
        discharge = native.component.outputs[0].value_definition
        component.product.value_definition = discharge
        seen = outflow.value_definition
        assert facts(seen, *VALUE, "missing_value") == facts(discharge, *VALUE, "missing_value")
        assert facts(seen.unit, *UNIT) == facts(discharge.unit, *UNIT)

    def test_a_quality(self, native):
        component = Multiplier()
        outflow = bridged(native, component).outputs[0]
        cover = component.product.value_definition = Cover("cover", "Land cover")
        seen = outflow.value_definition
        assert facts(seen, *VALUE, "missing_value", "categories", "is_ordered") == facts(
            cover, *VALUE, "missing_value", "categories", "is_ordered")

    def test_one_that_cannot_be_read_says_why(self, native):
        component = Multiplier()
        outflow = bridged(native, component).outputs[0]
        component.product.value_definition = "feet"
        with pytest.raises(RuntimeError, match="AttributeError: 'str' object has no attribute"):
            outflow.value_definition
        component.product.dimensions = None
        with pytest.raises(RuntimeError, match="TypeError: 'NoneType' object is not iterable"):
            outflow.dimensions


class TestConnections:
    def test_a_python_input_reads_a_compiled_output(self, native):
        component = Multiplier()
        wrapper = bridged(native, component)
        discharge, inflow = native.component.outputs[0], wrapper.inputs[0]
        discharge.add_consumer(inflow)
        assert discharge.consumers == [inflow]
        assert component.source.provider.id == "discharge"
        wrapper.arguments[0].initialize("3", JSON)
        wrapper.update()
        assert read(wrapper.outputs[0]) == [3.0, 6.0, 9.0, 12.0]
        # The output was asked on behalf of this input.
        assert native.discharge_updates == 1
        assert native.discharge_queried_by(inflow)

        assert discharge.remove_consumer(inflow)
        assert component.source.provider is None
        assert inflow.provider is None

    def test_a_python_output_feeds_a_compiled_multi_input(self, native):
        component = Multiplier()
        wrapper = bridged(native, component)
        outflow, inflows = wrapper.outputs[0], native.component.inputs[0]
        (upstream,) = inflows.provider_labels
        outflow.add_consumer(inflows, upstream)
        outflow.add_consumer(inflows, upstream)  # once is enough
        assert outflow.consumers == [inflows]
        assert [provider.id for provider in inflows.providers] == ["outflow"]
        outflow.update_values(inflows)
        assert [asked.id for asked in component.product.asked_by] == ["inflows"]
        assert outflow.remove_consumer(inflows)
        assert inflows.providers == [] and outflow.consumers == []
        assert not outflow.remove_consumer(inflows)

    def test_two_python_components_see_each_other(self, native):
        first, second = Multiplier("first"), Multiplier("second")
        a, b = bridged(native, first), bridged(native, second)
        a.outputs[0].add_consumer(b.inputs[0])
        assert second.source.provider is first.product
        second.update()
        assert first.product.asked_by == [second.source]

    def test_a_refusal_says_why(self, native):
        wrapper = bridged(native, Multiplier(size=5))
        discharge, inflow = native.component.outputs[0], wrapper.inputs[0]
        assert inflow.can_consume(discharge) == (False, "it needs 5 values, not 4")
        with pytest.raises(ValueError, match="it needs 5 values, not 4"):
            discharge.add_consumer(inflow)
        outflow = bridged(native, Multiplier()).outputs[0]
        with pytest.raises(ValueError, match='Output "outflow" cannot be consumed by '
                                             'input "inflow": it needs 5 values'):
            outflow.add_consumer(inflow)
        assert outflow.consumers == [] and inflow.provider is None

    def test_a_role_is_refused_for_a_plain_input(self, native):
        a, b = bridged(native, Multiplier("a")), bridged(native, Multiplier("b"))
        (upstream,) = native.component.inputs[0].provider_labels
        with pytest.raises(ValueError, match="not a multi-input"):
            a.outputs[0].add_consumer(b.inputs[0], upstream)

    def test_an_adapter_takes_a_python_output(self, native):
        wrapper = bridged(native, Multiplier())
        outflow = wrapper.outputs[0]
        factory = native.info.adapted_output_factories[0]
        (identifier, *_) = factory.get_available_adapted_output_ids(outflow)
        adapted = factory.create_adapted_output(identifier, outflow)
        if adapted not in outflow.adapted_outputs:
            outflow.add_adapted_output(adapted)
        assert outflow.adapted_outputs == [adapted]
        assert adapted.adaptee == outflow
        assert outflow.remove_adapted_output(adapted)
        assert outflow.adapted_outputs == []

    def test_items_keep_their_identity(self, native):
        wrapper = bridged(native, Multiplier())
        assert wrapper.outputs[0] == wrapper.outputs[0] == wrapper.results[0]
        assert wrapper.inputs[0].model_component == wrapper

    def test_required_outputs_reach_python(self, native):
        component = Multiplier()
        wrapper = bridged(native, component)
        wrapper.update([wrapper.outputs[0]])
        assert component.required == [component.product]
        wrapper.update()
        assert component.required is None

    def test_a_multi_input_is_refused(self, native):
        from hydrocouple.core import IMultiInput

        class Many(Source, IMultiInput):
            provider_labels = providers = property(lambda self: [])
            add_provider = remove_provider = is_required_provider = (
                lambda self, *_: False)

        component = Multiplier()
        component.source = Many(component, 4)
        with pytest.raises(RuntimeError, match="IMultiInput"):
            bridged(native, component).inputs

    def test_an_item_of_another_kind_is_refused(self, native):
        class Mixed(Multiplier):
            inputs = property(lambda self: [self.product])

        with pytest.raises(RuntimeError, match="item 0 of inputs"):
            bridged(native, Mixed()).inputs


class TestFailures:
    @pytest.mark.parametrize("method", ["initialize", "validate", "prepare",
                                        "update", "finish"])
    def test_an_exception_fails_the_component(self, native, method, capfd):
        component = Multiplier()
        component.fails_on = method
        wrapper = bridged(native, component)
        outcome = getattr(wrapper, method)()
        text = f"ArithmeticError: multiplier cannot {method}"
        assert outcome == ([text] if method == "validate" else None)
        assert wrapper.status == ComponentStatus.Failed
        (entry,) = wrapper.errors()
        assert entry.severity == ErrorEntry.Severity.Fatal
        assert (entry.source, entry.message) == ("multiplier", text)
        assert capfd.readouterr() == ("", "")

        # The queue drains; the component stays failed until it starts anew.
        assert len(wrapper.errors(True)) == 1 and wrapper.errors() == []
        assert wrapper.status == ComponentStatus.Failed
        component.fails_on = None
        wrapper.initialize()
        assert wrapper.status == ComponentStatus.Initialized

    def test_the_exception_is_kept_for_a_python_host(self):
        from _hydrocouple._core import PyComponentBridge
        from _hydrocouple._testing import cpp_drive_lifecycle

        component = Multiplier()
        bridge = PyComponentBridge(component)
        assert bridge.exception is None
        component.fails_on = "update"
        trace = cpp_drive_lifecycle(bridge)
        assert ";updates=1;after_updates=Failed" in trace
        assert isinstance(bridge.exception, ArithmeticError)
        assert bridge.exception.__traceback__ is not None

    def test_the_data_plane_reports_an_exception(self, native):
        component = Multiplier()
        (outflow,) = bridged(native, component).outputs

        def broken(destination, start, count):
            raise KeyError("values")

        component.product.get_values_into = broken
        ok, message = outflow.get_values_into(np.empty(4), (0,), (4,))
        assert not ok and message == "KeyError: 'values'"

    def test_an_output_that_cannot_update_raises(self, native):
        component = Multiplier()
        (outflow,) = bridged(native, component).outputs

        def broken(query):
            raise LookupError("no such time")

        component.product.update_values = broken
        with pytest.raises(RuntimeError, match="LookupError: no such time"):
            outflow.update_values(None)


class TestClock:
    def test_a_python_clock_is_a_time_model_component(self, native):
        component = Multiplier(days=5)
        clock = _temporal.as_time_model_component(bridged(native, component))
        assert clock.current_date_time.julian_day == START
        assert clock.current_date_time.modified_julian_day == START - 2400000.5
        assert clock.simulation_period.duration == 5.0
        assert clock.simulation_period.end_julian_day == START + 5.0
        component.update()
        assert clock.current_date_time.julian_day == START + 1.0
        assert clock.next_date_time_julian_day == START + 2.0

    def test_a_component_without_a_clock_has_none(self, native):
        from conftest import DummyComponent

        assert _temporal.as_time_model_component(
            bridged(native, DummyComponent())) is None


class TestMembership:
    def test_a_workflow_keeps_and_releases_a_python_component(self):
        native = BindingFixture()
        workflow = native.workflow
        component = Multiplier()
        alive = weakref.ref(component)
        wrapper = bridged(native, component)
        assert workflow.add_model_component(wrapper)  # a wrapper is taken as it is
        assert workflow.remove_model_component(wrapper)
        assert workflow.remove_model_component(component)
        assert not workflow.remove_model_component(component)
        assert workflow.model_components == []
        del component, wrapper, workflow, native
        gc.collect()
        assert alive() is None

    def test_something_else_is_refused(self, native):
        with pytest.raises(TypeError, match="expected a model component, got str"):
            native.workflow.add_model_component("river")
        with pytest.raises(TypeError, match="expected a model component"):
            native.workflow.add_model_component(Described("river"))
