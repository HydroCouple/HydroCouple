"""A component written in Python with everything C++ may ask of one: an
argument, an input, an output and a clock. It multiplies what it receives by
its ``factor``, one day per step."""

import numpy as np

from hydrocouple.core import (
    ArgumentInputType,
    ArgumentRole,
    ComponentStatus,
    DataKind,
    DimensionRole,
    IArgument,
    IDimension,
    IInput,
    IOutput,
    LengthType,
)
from hydrocouple.temporal import ITimeModelComponent, ITimeSpan

START = 2461000.5


class Described:
    """Identity and the signal methods, which these classes never fire."""

    def __init__(self, identifier, caption="", description=""):
        self._id = identifier
        self.caption = caption or identifier
        self.description = description

    caption = description = None

    @property
    def id(self):
        return self._id

    def connect(self, slot):
        pass

    def disconnect(self, slot):
        pass

    def block_signals(self, block):
        pass


class Elements(Described, IDimension):
    """The one axis of the items."""

    length_type = LengthType.Static
    role = DimensionRole.Entity


class Item(Described):
    """A one-dimensional Float64 item over an array."""

    def __init__(self, identifier, values, component=None):
        super().__init__(identifier)
        self.values = np.asarray(values, dtype=np.float64)
        self.component = component
        self.dimensions = [Elements("element")]
        self.value_definition = None

    dimensions = value_definition = None
    model_component = property(lambda self: self.component)
    shape = property(lambda self: self.values.shape)
    data_kind = property(lambda self: DataKind.Float64)

    def get_values_into(self, destination, start, count):
        if start[0] + count[0] > self.values.size:
            return False, f"{self.id} has {self.values.size} values"
        destination[...] = self.values[start[0]:start[0] + count[0]]
        return True, ""

    def set_values_from(self, source, start, count):
        self.values[start[0]:start[0] + count[0]] = source
        return True, ""


class Factor(Item, IArgument):
    def __init__(self, component):
        super().__init__("factor", [1.0], component)
        self.saved = False

    role = property(lambda self: ArgumentRole.Parameter)
    is_optional = property(lambda self: True)
    is_read_only = property(lambda self: False)
    file_filters = property(lambda self: ["Text (*.txt)"])
    valid_component_data_item_types = property(lambda self: [])
    current_argument_input_type = property(lambda self: ArgumentInputType.JSON)

    def __str__(self):
        return repr(float(self.values[0]))

    def save_data(self):
        self.saved = True

    def is_valid_arg_type(self, arg_type):
        return arg_type == ArgumentInputType.JSON

    def initialize(self, value, arg_type=None):
        if not isinstance(value, str):
            source = np.empty(1)
            ok, message = value.get_values_into(source, (0,), (1,))
            self.values[0] = source[0]
            return ok, message
        try:
            self.values[0] = float(value)
        except ValueError:
            return False, f"factor: {value!r} is not a number"
        return True, ""

    def serialize(self, arg_type):
        return True, str(self), ""


class Source(Item, IInput):
    def __init__(self, component, size):
        super().__init__("inflow", np.zeros(size), component)
        self._provider = None

    provider = property(lambda self: self._provider)

    def set_provider(self, provider):
        self._provider = provider
        return True

    def can_consume(self, provider):
        if tuple(provider.shape) != self.shape:
            return False, f"it needs {self.shape[0]} values, not {provider.shape[0]}"
        return True, ""

    def read(self):
        if self._provider is None:
            return
        self._provider.update_values(self)
        ok, message = self._provider.get_values_into(
            self.values, (0,), (self.values.size,))
        if not ok:
            raise RuntimeError(message)


class Product(Item, IOutput):
    def __init__(self, component, size):
        super().__init__("outflow", np.zeros(size), component)
        self.asked_by = []

    consumers = property(lambda self: [])
    adapted_outputs = property(lambda self: [])

    def add_consumer(self, consumer, provider_role=None):
        raise AssertionError("C++ wires this output")

    def remove_consumer(self, consumer):
        raise AssertionError("C++ wires this output")

    def add_adapted_output(self, adapted_output):
        raise AssertionError("C++ wires this output")

    def remove_adapted_output(self, adapted_output):
        raise AssertionError("C++ wires this output")

    def update_values(self, query_specifier):
        self.asked_by.append(query_specifier)


class Day(Described, ITimeSpan):
    def __init__(self, julian_day, duration=0.0):
        super().__init__("day")
        self._day, self._duration = julian_day, duration

    julian_day = property(lambda self: self._day)
    modified_julian_day = property(lambda self: self._day - 2400000.5)
    serial_date = property(lambda self: self._day - 1721058.5)
    duration = property(lambda self: self._duration)
    end_julian_day = property(lambda self: self._day + self._duration)


class Multiplier(Described, ITimeModelComponent):
    """``outflow = factor * inflow``, for ``days`` steps of a day each."""

    def __init__(self, identifier="multiplier", size=4, days=3):
        super().__init__(identifier, "Multiplier", "Multiplies its input")
        self._status = ComponentStatus.Created
        self.factor = Factor(self)
        self.source = Source(self, size)
        self.product = Product(self, size)
        self.days, self.day = days, 0
        self.fails_on = None  # the lifecycle method that raises
        self.required = None
        self.reference_directory = ""
        self.workflow = None

    reference_directory = workflow = None

    component_info = property(lambda self: None)
    status = property(lambda self: self._status)
    arguments = property(lambda self: [self.factor])
    inputs = property(lambda self: [self.source])
    outputs = property(lambda self: [self.product])
    results = property(lambda self: [self.product])
    states = property(lambda self: [])
    current_date_time = property(lambda self: Day(START + self.day))
    simulation_period = property(lambda self: Day(START, self.days))
    next_date_time_julian_day = property(
        lambda self: START + min(self.day + 1, self.days))

    def _enter(self, method, status):
        if self.fails_on == method:
            raise ArithmeticError(f"{self.id} cannot {method}")
        self._status = status

    def initialize(self):
        self._enter("initialize", ComponentStatus.Initialized)

    def validate(self):
        self._enter("validate", ComponentStatus.Valid)
        return []

    def prepare(self):
        self._enter("prepare", ComponentStatus.Updated)

    def update(self, required_outputs=None):
        self.required = required_outputs
        self._enter("update", ComponentStatus.Updated)
        self.source.read()
        self.product.values[:] = self.factor.values[0] * self.source.values
        self.day += 1
        if self.day == self.days:
            self._status = ComponentStatus.Done

    def finish(self):
        self._enter("finish", ComponentStatus.Finished)

    def capabilities(self):
        return set()

    def errors(self, clear_after_read=False):
        return []
