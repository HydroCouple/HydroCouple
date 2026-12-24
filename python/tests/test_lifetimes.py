"""
Memory safety of the C++ wrappers: what Python drops, and in what order,
never leaves C++ holding a pointer to a destroyed object.

Three rules are tested:

* wiring keeps both ends alive, and the connection is removed before either
  end is destroyed (the interface's teardown order);
* an array that views C++ memory keeps the object it was read from alive,
  and cannot be made writable;
* a write C++ makes into a ``torch`` tensor is visible to autograd.
"""

import gc

import numpy as np
import pytest

_core = pytest.importorskip("_hydrocouple._core")
_spatial = pytest.importorskip("_hydrocouple._spatial")
_spatiotemporal = pytest.importorskip("_hydrocouple._spatiotemporal")
_testing = pytest.importorskip("_hydrocouple._testing")


@pytest.fixture
def native():
    return _testing.BindingFixture()


@pytest.fixture
def info(native):
    return native.info


def collect():
    for _ in range(3):
        gc.collect()


@pytest.fixture
def baseline(native):
    """Counts with the fixture alive and nothing else."""
    collect()
    return (_testing.live_components(), _testing.live_adapted_outputs(),
            _testing.wired_at_destruction())


def counts():
    collect()
    return (_testing.live_components(), _testing.live_adapted_outputs(),
            _testing.wired_at_destruction())


# ---------------------------------------------------------------------------
# Wiring
# ---------------------------------------------------------------------------

class TestConsumers:
    def test_each_end_keeps_the_other_alive(self, info, baseline):
        a, b = info.create_component_instance(), info.create_component_instance()
        output = a.outputs[0]
        output.add_consumer(b.inputs[0])
        del b
        assert counts()[0] == baseline[0] + 2       # the consumer survives
        (consumer,) = output.consumers
        assert consumer.id == "inflows"
        assert consumer.providers == [output]

        del a, output
        assert counts()[0] == baseline[0] + 2       # and so does the provider
        (provider,) = consumer.providers
        assert provider.id == "discharge"

    def test_the_pair_is_freed_together_and_unwired_first(self, info, baseline):
        a, b = info.create_component_instance(), info.create_component_instance()
        a.outputs[0].add_consumer(b.inputs[0])
        b.outputs[0].add_consumer(a.inputs[0])      # feedback: a cycle in C++
        del a, b
        # Both destroyed, and no item was destroyed while still connected.
        assert counts() == baseline

    def test_remove_consumer_ends_the_keeping(self, info, baseline):
        a, b = info.create_component_instance(), info.create_component_instance()
        output, consumer = a.outputs[0], b.inputs[0]
        output.add_consumer(consumer)
        assert output.remove_consumer(consumer)
        assert output.consumers == []
        del b, consumer
        gc.disable()                # plain reference counting is enough now
        try:
            assert _testing.live_components() == baseline[0] + 1
        finally:
            gc.enable()
        del a, output
        assert counts() == baseline

    def test_consumers_are_the_wrappers_that_were_wired(self, info):
        a, b = info.create_component_instance(), info.create_component_instance()
        output, consumer = a.outputs[0], b.inputs[0]
        output.add_consumer(consumer)
        assert output.consumers[0] is consumer
        assert consumer.providers[0] is output

    def test_a_refused_consumer_is_not_kept(self, native, info, baseline):
        b = info.create_component_instance()
        with pytest.raises(ValueError, match="refused by fixture"):
            native.refused_output.add_consumer(b.inputs[0])
        del b
        assert counts() == baseline


class TestProviders:
    def test_set_provider_keeps_the_provider(self, info, baseline):
        a, b = info.create_component_instance(), info.create_component_instance()
        consumer = b.inputs[0]
        assert consumer.set_provider(a.outputs[0])
        del a
        assert counts()[0] == baseline[0] + 2
        assert consumer.provider.id == "discharge"
        assert consumer.set_provider(None)
        assert counts()[0] == baseline[0] + 1
        del b, consumer
        assert counts() == baseline

    def test_add_provider_keeps_the_provider(self, info, baseline):
        a, b = info.create_component_instance(), info.create_component_instance()
        consumer = b.inputs[0]
        assert consumer.add_provider(a.outputs[0])
        del a
        assert counts()[0] == baseline[0] + 2
        (provider,) = consumer.providers
        assert provider.id == "discharge"
        assert consumer.remove_provider(provider)
        del provider
        assert counts()[0] == baseline[0] + 1
        del b, consumer
        assert counts() == baseline

    def test_providers_are_removed_before_destruction(self, info, baseline):
        a, b = info.create_component_instance(), info.create_component_instance()
        assert b.inputs[0].add_provider(a.outputs[0])
        del a, b
        assert counts() == baseline


class TestAdaptedOutputs:
    def make(self, info):
        component = info.create_component_instance()
        output = component.outputs[0]
        (factory,) = info.adapted_output_factories
        (scale,) = factory.get_available_adapted_output_ids(output)
        return component, output, factory.create_adapted_output(scale, output)

    def test_an_adapter_keeps_its_adaptee_alive(self, info, baseline):
        component, output, adapted = self.make(info)
        del component, output
        assert counts()[:2] == (baseline[0] + 1, baseline[1] + 1)
        assert adapted.adaptee.id == "discharge"
        assert adapted.adaptee.model_component.id.startswith("made-")
        del adapted
        assert counts() == baseline

    def test_a_chained_adapter_is_kept_and_freed(self, info, baseline):
        component, output, adapted = self.make(info)
        output.add_adapted_output(adapted)
        del adapted
        assert counts()[1] == baseline[1] + 1       # still chained
        (chained,) = output.adapted_outputs
        assert chained.id == "scaled"
        assert output.remove_adapted_output(chained)
        del chained
        assert counts()[1] == baseline[1]
        del component, output
        assert counts() == baseline

    def test_a_chain_left_in_place_is_freed_with_its_output(self, info,
                                                           baseline):
        component, output, adapted = self.make(info)
        output.add_adapted_output(adapted)
        del component, output, adapted
        assert counts() == baseline


class TestWorkflows:
    def test_a_member_outlives_its_last_reference(self, native, info,
                                                  baseline):
        workflow = native.workflow
        (driver,) = workflow.model_component_labels
        assert workflow.add_model_component(
            info.create_component_instance(), driver)
        assert counts()[0] == baseline[0] + 1
        (member,) = workflow.model_components
        assert member.id.startswith("made-")
        assert member.workflow == workflow
        assert workflow.remove_model_component(member)
        del member
        assert counts() == baseline

    def test_a_refused_member_is_not_kept(self, native, info, baseline):
        component = info.create_component_instance()
        assert not native.workflow.add_model_component(component, component)
        del component
        assert counts() == baseline

    def test_the_workflow_setter_keeps_and_releases(self, native, info):
        component = info.create_component_instance()
        workflow = native.workflow
        component.workflow = workflow
        assert component.workflow == workflow
        component.workflow = None
        assert component.workflow is None


# ---------------------------------------------------------------------------
# Arrays over C++ memory
# ---------------------------------------------------------------------------

def owner_of(array):
    """The object at the end of an array's ``base`` chain."""
    while isinstance(array, np.ndarray) and array.base is not None:
        array = array.base
    return array


class TestViews:
    def test_a_profile_keeps_its_wrapper_and_the_fixture_alive(self):
        fixture = _testing.LayeredFixture()
        vertical = _spatial.as_layered(fixture.network).vertical_coordinate
        profile = vertical.interface_elevations
        assert owner_of(profile) is vertical
        expected = profile.copy()
        del fixture, vertical
        collect()
        junk = [np.full(profile.size, 7.0) for _ in range(2000)]
        np.testing.assert_array_equal(profile, expected)
        del junk

    def test_times_keep_their_item_alive(self):
        fixture = _testing.LayeredFixture()
        mesh = _spatiotemporal.as_spatiotemporal(fixture.time_mesh)
        times = mesh.times
        assert isinstance(owner_of(times),
                          _core.CppComponentDataItemWrapper)
        del fixture, mesh
        collect()
        junk = [np.full(times.size, 7.0) for _ in range(2000)]
        np.testing.assert_allclose(times, [2461000.5, 2461000.75])
        del junk

    @pytest.mark.parametrize("take", [
        lambda f: _spatial.as_layered(
            f.network).vertical_coordinate.interface_elevations,
        lambda f: _spatiotemporal.as_spatiotemporal(f.time_mesh).times,
    ], ids=["interface_elevations", "times"])
    def test_a_view_cannot_be_made_writable(self, take):
        view = take(_testing.LayeredFixture())
        assert not view.flags.writeable
        with pytest.raises(ValueError):
            view.flags.writeable = True
        base = view
        while isinstance(base, np.ndarray):
            assert not base.flags.writeable
            with pytest.raises(ValueError):
                base.flags.writeable = True
            base = base.base
        # The end of the chain is the wrapper, which is not a buffer.
        with pytest.raises(TypeError):
            memoryview(base)

    def test_an_empty_view_is_an_empty_array(self):
        empty = _testing.empty_view()
        assert empty.shape == (0,) and empty.dtype == np.float64


# ---------------------------------------------------------------------------
# torch: a C++ write is an in-place write
# ---------------------------------------------------------------------------

class TestTorchVersionCounter:
    def test_a_read_into_a_tensor_advances_its_version(self):
        torch = pytest.importorskip("torch")
        probe = _testing.Probe()
        buffer = torch.zeros((3, 4), dtype=torch.float64)
        before = buffer._version
        ok, message = probe.item.get_values_into(buffer, (0, 0), (3, 4))
        assert ok, message
        assert buffer._version > before

    def test_autograd_refuses_a_buffer_cpp_overwrote(self):
        torch = pytest.importorskip("torch")
        probe = _testing.Probe()
        buffer = torch.zeros((3, 4), dtype=torch.float64)
        weights = torch.ones((3, 4), dtype=torch.float64, requires_grad=True)
        loss = (weights * buffer).sum()     # d loss / d weights = buffer = 0
        ok, message = probe.item.get_values_into(buffer, (0, 0), (3, 4))
        assert ok, message
        # Without the version bump this returned the new values as the
        # gradient, with no error.
        with pytest.raises(RuntimeError, match="modified by an inplace"):
            loss.backward()

    def test_a_write_from_a_tensor_leaves_its_version(self):
        torch = pytest.importorskip("torch")
        probe = _testing.Probe()
        source = torch.ones((3, 4), dtype=torch.float64)
        before = source._version
        ok, message = probe.item.set_values_from(source, (0, 0), (3, 4))
        assert ok, message
        assert source._version == before
