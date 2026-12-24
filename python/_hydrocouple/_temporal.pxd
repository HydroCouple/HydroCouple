# distutils: language = c++
# cython: language_level = 3
"""
Cython declarations for the C++ v2.0.0 interfaces in ``hydrocoupletemporal.h``.
"""

from libcpp.vector cimport vector
from libcpp.string cimport string
from libc.stdint cimport int64_t, uint8_t

cimport _hydrocouple._core as cpp
from _hydrocouple._core cimport (
    CppComponentDataItemWrapper,
    CppModelComponentWrapper,
    CppPropertyChangedWrapper,
)


cdef extern from "<span>" namespace "std":
    cdef cppclass const_double_span "std::span<const double>":
        const_double_span()
        const double* data() const
        size_t size() const
        bint empty() const


cdef extern from "hydrocoupletemporal.h" namespace "HydroCouple::Temporal":

    cdef enum class TimeKind(uint8_t):
        Unknown
        Instantaneous
        IntervalMean
        IntervalMinimum
        IntervalMaximum
        Accumulated

    # C++ spells the second enumerator None, which Cython cannot.
    cdef enum class TimeInterpolation(uint8_t):
        Unknown
        NoInterpolation "HydroCouple::Temporal::TimeInterpolation::None"
        Previous
        Nearest
        Linear

    cdef enum class TimeExtrapolation(uint8_t):
        Unknown
        Refuse
        HoldLast
        Linear

    cdef cppclass IDateTime(cpp.IPropertyChanged):
        double julianDay() except + nogil const
        double modifiedJulianDay() except + nogil const
        double serialDate() except + nogil const

    cdef cppclass ITimeSpan(IDateTime):
        double duration() except + nogil const
        double endJulianDay() except + nogil const

    cdef cppclass ITimeModelComponent(cpp.IModelComponent):
        IDateTime* currentDateTime() except + nogil const
        ITimeSpan* simulationPeriod() except + nogil const
        double nextDateTimeJulianDay() except + nogil const

    cdef cppclass ITimeSeriesComponentDataItem(cpp.IComponentDataItem):
        const IDateTime* time(int64_t timeIndex) except + nogil const
        int64_t timeCount() except + nogil const
        const_double_span times() except + nogil const
        ITimeSpan* timeSpan() except + nogil const
        cpp.IDimension* timeDimension() except + nogil const
        TimeKind timeKind() except + nogil const
        double intervalLength() except + nogil const
        TimeInterpolation timeInterpolation() except + nogil const
        TimeExtrapolation timeExtrapolation() except + nogil const

    cdef cppclass ITimeIdBasedComponentDataItem(ITimeSeriesComponentDataItem):
        vector[string] identifiers() except + nogil const
        cpp.IDimension* identifierDimension() except + nogil const


cdef extern from "interface_casts.h" namespace "HydroCouple::Python":
    ITimeModelComponent* asTimeModelComponent(cpp.IModelComponent* component)
    ITimeSeriesComponentDataItem* asTimeSeries(cpp.IComponentDataItem* item)
    ITimeIdBasedComponentDataItem* asTimeIdBased(cpp.IComponentDataItem* item)


# ---------------------------------------------------------------------------
# Shared cdef classes (implemented in _temporal.pyx)
# ---------------------------------------------------------------------------
cdef class CppDateTimeWrapper(CppPropertyChangedWrapper):
    cdef IDateTime* _ptr

    @staticmethod
    cdef CppDateTimeWrapper wrap(IDateTime* ptr)


cdef class CppTimeSpanWrapper(CppDateTimeWrapper):
    cdef ITimeSpan* _span


cdef class CppTimeSeriesComponentDataItemWrapper(CppComponentDataItemWrapper):
    cdef ITimeSeriesComponentDataItem* _series

    @staticmethod
    cdef CppTimeSeriesComponentDataItemWrapper wrap_series(
            ITimeSeriesComponentDataItem* ptr)


cdef object wrap_time_span(ITimeSpan* ptr)
