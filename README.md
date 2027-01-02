# HydroCouple

**HydroCouple** is a header-only C++20 interface standard for component-based, integrated water-resources modeling, designed for HPC, GPU, and cloud execution. It provides pure-virtual (`I`-prefixed) abstract interfaces for model components, exchange items, spatial/temporal data, and geospatial geometry — analogous to and extending the Open Modeling Interface (OpenMI) standard — with a typed, zero-copy hyperslab data plane, transport-neutral distributed-execution contracts, and first-class Python bindings.

Two principles govern the standard: the interface headers contain **no executable code** (pure declarations, enums, and plain aggregates only — shared conveniences live in the explicitly non-normative `hydrocouplehelpers.h`), and **no speculative abstraction** (every interface earns its place against a concrete consumer).

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](https://github.com/HydroCouple/HydroCouple/blob/main/License) | [![Build and Package](https://github.com/HydroCouple/HydroCouple/actions/workflows/build_and_package.yml/badge.svg)](https://github.com/HydroCouple/HydroCouple/actions/workflows/build_and_package.yml) | [![Build and Unit Test](https://github.com/HydroCouple/HydroCouple/actions/workflows/build_and_unit_test.yml/badge.svg)](https://github.com/HydroCouple/HydroCouple/actions/workflows/build_and_unit_test.yml) | [![Build Docs](https://github.com/HydroCouple/HydroCouple/actions/workflows/build_docs.yml/badge.svg)](https://github.com/HydroCouple/HydroCouple/actions/workflows/build_docs.yml)

---

## Table of Contents

- [Overview](#overview)
- [Features](#features)
- [Requirements](#requirements)
- [Project Structure](#project-structure)
- [Building](#building)
  - [CMake Presets](#cmake-presets)
  - [Manual CMake Configure](#manual-cmake-configure)
  - [CMake Options](#cmake-options)
  - [Installing](#installing)
  - [Packaging with CPack](#packaging-with-cpack)
- [Consuming with CMake](#consuming-with-cmake)
- [Consuming with vcpkg](#consuming-with-vcpkg)
- [API Overview](#api-overview)
- [Vocabulary](#vocabulary)
- [Python Bindings](#python-bindings)
- [Testing](#testing)
- [Continuous Integration](#continuous-integration)
- [Documentation](#documentation)
- [Citation](#citation)
- [License](#license)
- [References](#references)

---

## Overview

HydroCouple version **2.0.0-beta.2** defines eight header files — each targeting a distinct modeling concern — that together describe a full component coupling framework:

| Header | Namespace | Concern |
|---|---|---|
| `hydrocouple.h` | `HydroCouple` | Core model component lifecycle, the typed `BufferDescriptor` hyperslab data plane, exchange items, signals/slots, capabilities, error queues |
| `hydrocoupledistributed.h` | `HydroCouple::Distributed` | Transport-neutral distributed execution: transports, remote-component proxies, partitioned data items with local virtual (ghost/halo) entities |
| `hydrocouplehelpers.h` | `HydroCouple::Helpers` | Conveniences (`DataKind` metadata, descriptor arithmetic, typed wrappers) plus the two normative lifecycle transition tables |
| `hydrocouplecomponentabi.h` | *(global, `extern "C"`)* | The component-loading convention: two C entry points and a toolchain/interface ABI stamp a host checks before crossing a vtable |
| `hydrocoupletemporal.h` | `HydroCouple::Temporal` | Time representation, time-marching components, time-series data items |
| `hydrocouplespatial.h` | `HydroCouple::Spatial` | OGC Simple Features geometry, UGRID-congruent bulk mesh views, networks, rasters, regular grids |
| `hydrocouplespatialwkb.h` | `HydroCouple::Spatial::WKB` | OGC WKB type codes and plain structures for decoded geometries |
| `hydrocouplespatiotemporal.h` | `HydroCouple::SpatioTemporal` | Combined spatio-temporal component data items |

All interfaces have virtual destructors and are designed to be implemented by concrete model components, with a name convention of `I` prefix (e.g., `IModelComponent`, `IOutput`). Field data moves exclusively through the typed hyperslab API (`getValuesInto`/`setValuesFrom` over `BufferDescriptor` — a DLPack-style dtype/shape/strides/memory-space descriptor), making exchange `memcpy`-able and directly compatible with SIMD, MPI datatypes, HDF5 hyperslabs, GPU staging, and NumPy.

---

## Features

- **Header-only, implementation-free** — zero compiled artifacts and no executable code in the interface headers; link with `HydroCouple::HydroCouple` as a CMake INTERFACE target.
- **Typed hyperslab data plane** — all field exchange goes through `getValuesInto`/`setValuesFrom` over `BufferDescriptor` (dtype, `int64_t` shape, byte strides, memory space): zero-copy, `memcpy`-able, strided-view aware, and GPU/MPI/HDF5/NumPy compatible.
- **Distributed-execution contracts** — `ITransport` (MPI-neutral tagged messaging), remote-component proxies with normative failure semantics, and `IPartitionedComponentDataItem` with local virtual (ghost/halo) entity representation and epoch-stamped asynchronous halo synchronization.
- **Normative lifecycle** — 15-state component and workflow state machines with the legal transitions encoded in `Helpers::isValidComponentStatusTransition()` / `isValidWorkflowStatusTransition()`; `capabilities()` discovery and `errors()` diagnostic queues that cross process/ABI/language boundaries; one stated ownership rule and one stated error channel for every interface.
- **C++20** — `std::span`, `std::unique_ptr`, `constexpr`, and `[[nodiscard]]` throughout.
- **ABI-versioned** — `HydroCouple::HYDROCOUPLE_ABI_VERSION = 5`, stamped into every component library and checked by the host before any vtable is crossed.
- **Signal/Slot** — lightweight, type-safe observer pattern (`ISignal<Args...>` / `ISlot<Args...>`) built into the interface hierarchy, with no Qt or OpenMI dependencies.
- **OGC + UGRID friendly** — geometry hierarchy follows the OGC Simple Features Access (SFA) specification; WKB type codes and decoded structures follow the ISO 19125 definitions (the packed byte stream is read and written with the helpers, never overlaid with the structures); `IMeshView` exposes UGRID-congruent structure-of-arrays mesh access.
- **Python bindings** — a 1:1 ABC mirror of the standard plus a zero-copy Cython bridge in both directions: load compiled C++ components from Python, or hand Python components to C++ workflows (see [`python/`](python/README.md)).
- **Cross-platform** — tested on Linux (x64), macOS (Apple Silicon), and Windows (x64) via GitHub Actions.
- **CMake package** — installs `HydroCoupleConfig.cmake` and `HydroCoupleConfigVersion.cmake` with `SameMajorVersion` compatibility.
- **vcpkg port** — an overlay port in [`ports/`](ports/hydrocouple), installable as `hydrocouple`.
- **NuGet packaging** — CPack generates `.nupkg` files per platform via GitHub Packages.

---

## Requirements

| Tool | Minimum Version |
|---|---|
| CMake | 3.19 |
| C++ Compiler | C++20-capable (GCC 11+, Clang 13+, MSVC 19.29+) |
| vcpkg *(optional)* | any recent version |
| GoogleTest *(tests only)* | any version compatible with vcpkg `gtest` port |

No runtime library dependencies are required — all headers use only the C++ standard library.

---

## Project Structure

```
HydroCouple/
├── CMakeLists.txt              # Build configuration (v2.0.0-beta.2, header-only INTERFACE target)
├── CMakePresets.json           # Presets for Windows, Linux, macOS
├── vcpkg.json                  # vcpkg manifest (hydrocouple 2.0.0-beta.2)
├── vcpkg-configuration.json    # vcpkg registry configuration
├── License                     # MIT License
├── CHANGELOG.md                # Release notes
├── CITATION.cff                # Citation metadata
├── .zenodo.json                # Metadata for the Zenodo archive of each release
├── cmake/
│   └── HydroCoupleConfig.cmake.in  # CMake package config template
├── include/
│   ├── hydrocouple.h           # Core interfaces + typed data plane (HydroCouple)
│   ├── hydrocouplecomponentabi.h # Component-loading convention + ABI stamp (extern "C")
│   ├── hydrocoupledistributed.h # Distributed execution (HydroCouple::Distributed)
│   ├── hydrocouplehelpers.h    # Helpers + normative transition tables (HydroCouple::Helpers)
│   ├── hydrocoupletemporal.h   # Temporal interfaces (HydroCouple::Temporal)
│   ├── hydrocouplespatial.h    # Geospatial interfaces + IMeshView (HydroCouple::Spatial)
│   ├── hydrocouplespatialwkb.h # WKB type codes and decoded geometry structures
│   ├── hydrocouplespatiotemporal.h # Spatio-temporal interfaces (HydroCouple::SpatioTemporal)
│   └── hydrocoupleversion.h.in # Version header template (configure_file input)
├── python/                     # Python bindings (ABCs + zero-copy Cython bridge)
│   ├── hydrocouple/            # Pure-Python ABC mirror of the standard
│   ├── _hydrocouple/           # Cython bridge (both directions)
│   ├── docs/                   # Sphinx docs (deployed under /python/)
│   └── tests/                  # pytest suite incl. C++/Python interop proof
├── docs/                       # Doxygen configuration (deployed at site root)
│   └── vocabulary/             # Generated OWL/SKOS vocabulary (Turtle, JSON-LD, term index)
├── tools/
│   ├── check_release.py        # Refuses a release tag that would publish the wrong thing
│   └── generate_vocabulary.py  # Regenerates docs/vocabulary/ from the headers
├── tests/
│   ├── CMakeLists.txt          # Test executable: hydrocouple_tests (GTest)
│   ├── test_core_types.cpp     # Data plane, lifecycle table, reference data item
│   ├── test_hydrocouple.cpp    # Interface property and enum tests
│   ├── test_spatial_wkb.cpp    # WKB codes, structures, and stream read/write against GEOS bytes
│   └── test_spatial_wkb_names.cpp # WKB header beside global names spelled like its own
└── .github/workflows/
    ├── build_and_unit_test.yml # CI: ctest + Python suite on Linux/macOS/Windows
    ├── build_and_package.yml   # CI: CPack; NuGet publish on a version tag
    ├── build_docs.yml          # CI: Doxygen + Sphinx co-deployed to GitHub Pages
    └── release_wheels.yml      # Release: wheels + sdist to PyPI, GitHub release
```

---

## Building

### CMake Presets

Three platform presets are provided in `CMakePresets.json`. All inherit from the `default` (Ninja) preset which sets `CMAKE_TOOLCHAIN_FILE` to `$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake`.

| Configure Preset | Generator | Condition |
|---|---|---|
| `default` | Ninja | any host |
| `windows` | Visual Studio 17 2022 (x64) | `hostSystemName == Windows` |
| `linux` | Unix Makefiles | `hostSystemName == Linux` |
| `macos` | Xcode | `hostSystemName == Darwin` |

```bash
# Configure using a preset (requires VCPKG_ROOT set)
cmake --preset linux

# Build
cmake --build --preset linux
```

### Manual CMake Configure

```bash
cmake -B build \
  -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build
```

### CMake Options

| Option | Default | Description |
|---|---|---|
| `HYDROCOUPLE_BUILD_TESTS` | `OFF` | Build the GoogleTest unit test suite. Requires the `gtest` vcpkg port. |

```bash
cmake -B build -DHYDROCOUPLE_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

### Installing

```bash
cmake --install build --prefix /usr/local
```

This installs:

- **Headers** (`hydrocouple.h`, `hydrocouplecomponentabi.h`, `hydrocoupledistributed.h`, `hydrocouplehelpers.h`, `hydrocouplespatial.h`, `hydrocouplespatialwkb.h`, `hydrocouplespatiotemporal.h`, `hydrocoupletemporal.h`, and the generated `hydrocoupleversion.h`, whose macros are all `HYDROCOUPLE_`-prefixed) → `${prefix}/include/`
- **CMake config files** (`HydroCoupleConfig.cmake`, `HydroCoupleConfigVersion.cmake`, `HydroCoupleTargets.cmake`) → `${prefix}/lib/cmake/HydroCouple/`
- **License** → `${prefix}/share/HydroCouple/`

### Packaging with CPack

```bash
cmake --build build --target package
```

Generates:
- **Windows:** `HydroCouple-2.0.0-beta.2-win64.zip` + `HydroCouple.amd64.windows.2.0.0-beta.2.nupkg`
- **Linux:** `HydroCouple-2.0.0-beta.2-Linux.tar.gz` + `HydroCouple.x86_64.linux.2.0.0-beta.2.nupkg`
- **macOS:** `HydroCouple-2.0.0-beta.2-Darwin.tar.gz` + `HydroCouple.arm64.darwin.2.0.0-beta.2.nupkg`

A version tag publishes the NuGet packages to the [HydroCouple GitHub Packages feed](https://nuget.pkg.github.com/HydroCouple/index.json).

---

## Consuming with CMake

After installation or using a vcpkg-integrated build:

```cmake
find_package(HydroCouple REQUIRED)

target_link_libraries(my_model PRIVATE HydroCouple::HydroCouple)
```

`HydroCouple_VERSION` is numeric (`2.0.0`) and the same for every pre-release; `HydroCouple_FULL_VERSION` is the full one (`2.0.0-beta.2`).

The `HydroCouple::HydroCouple` target is an `INTERFACE` library. Linking it propagates:
- Include directory for the HydroCouple headers
- The `HYDROCOUPLE_LIBRARY` compile definition
- The `cxx_std_20` compile feature requirement

---

## Consuming with vcpkg

The port is not in the Microsoft vcpkg registry. Use the copy in this repository as an [overlay port](https://learn.microsoft.com/vcpkg/concepts/overlay-ports). In your `vcpkg.json`:

```json
{
  "dependencies": [
    "hydrocouple"
  ]
}
```

and in your `vcpkg-configuration.json`, with the path to a checkout of this repository:

```json
{
  "overlay-ports": [ "path/to/HydroCouple/ports" ]
}
```

A version installs this way once it is tagged and its archive's hash is in `ports/hydrocouple/portfile.cmake`. For the current `dev` branch:

```bash
vcpkg install hydrocouple --head --overlay-ports=path/to/HydroCouple/ports
```

The manifest in the repository root is for building HydroCouple itself. It declares the following:

| Field | Value |
|---|---|
| `name` | `hydrocouple` |
| `version-semver` | `2.0.0-beta.2` |
| `license` | `MIT` |
| `homepage` | `https://hydrocouple.org` |
| Host dependencies | `vcpkg-cmake`, `vcpkg-cmake-config` |
| Optional feature `tests` | adds `gtest` |
| Default features | `tests` |

The registry is configured to the official Microsoft vcpkg registry at baseline `13bde2ff13192e1b2fdd37bd9b475c7665ae6ae5`.

---

## API Overview

HydroCouple version 2.0.0-beta.2 provides eight header files defining interfaces for component-based integrated modeling:

| Header | Namespace | Purpose |
|---|---|---|
| **`hydrocouple.h`** | `HydroCouple` | Core component lifecycle (`IModelComponent`), the typed hyperslab data plane (`IComponentDataItem::getValuesInto`/`setValuesFrom` over `BufferDescriptor`), exchange items (`IInput`/`IOutput`), `capabilities()` discovery, `errors()` diagnostic queues, signal/slot pattern, units, value definitions, and component metadata |
| **`hydrocoupledistributed.h`** | `HydroCouple::Distributed` | Transport-neutral distributed execution: `ITransport`, `IDistributedModelComponent`, `IProxyModelComponent` (remote-component stand-ins), and `IPartitionedComponentDataItem` (local virtual ghost/halo entities with epoch-stamped asynchronous synchronization) |
| **`hydrocouplehelpers.h`** | `HydroCouple::Helpers` | The single deliberate exception to the no-implementation rule: non-normative conveniences (`DataKind` metadata, `BufferDescriptor` arithmetic, typed get/set wrappers, byte-order-aware WKB stream readers and writers) and the two lifecycle transition tables, which are normative |
| **`hydrocouplecomponentabi.h`** | *(global, `extern "C"`)* | How a shared library publishes a component: `hydrocouple_component_abi_v1()` (a pure-C stamp of compiler, standard library and its ABI-affecting settings, the Windows C runtime, pointer width and interface ABI) and `hydrocouple_component_info_v1()`, emitted by `HYDROCOUPLE_DECLARE_COMPONENT(InfoType)`. Macros only — code exists only where a component invokes the macro. The interface ABI in the stamp is `static_assert`ed against `HYDROCOUPLE_ABI_VERSION` |
| **`hydrocoupletemporal.h`** | `HydroCouple::Temporal` | Time representation (`IDateTime`, `ITimeSpan`), time-marching components (`ITimeModelComponent`), and time-series data items with bulk `times()` access |
| **`hydrocouplespatial.h`** | `HydroCouple::Spatial` | OGC Simple Features geometry hierarchy (`IGeometry`, `IPoint`, `IPolygon`, etc.), `IMeshView` UGRID-congruent bulk mesh access, spatial reference systems, networks, rasters, and regular grids with bulk coordinate/activity arrays |
| **`hydrocouplespatialwkb.h`** | `HydroCouple::Spatial::WKB` | OGC WKB (Well-Known Binary) byte-order and type codes, and plain structures that hold a decoded geometry (a type field in each, so a collection's elements can be told apart). The structures are not the wire layout: a WKB stream is packed and is read and written value by value with the `wkbRead…`/`wkbWrite…` functions in `hydrocouplehelpers.h` |
| **`hydrocouplespatiotemporal.h`** | `HydroCouple::SpatioTemporal` | Combined spatio-temporal data items (e.g., `ITimeGeometryComponentDataItem`, `ITimeSeriesRasterComponentDataItem`) with canonical dimension orderings (time outermost) |

All interfaces are pure-virtual with an `I` prefix (e.g., `IModelComponent`) and designed for implementation by concrete model components. The interface headers contain no executable code; each specialization documents a canonical dimension ordering so producers and consumers agree on hyperslab layouts without negotiation.

For detailed API documentation, see [https://hydrocouple.org/HydroCouple/](https://hydrocouple.org/HydroCouple/) (C++) and [https://hydrocouple.org/HydroCouple/python/](https://hydrocouple.org/HydroCouple/python/) (Python). For concrete base classes implementing this standard, see [HydroCoupleSDK](https://hydrocouple.org/HydroCoupleSDK/).

---

## Vocabulary

The standard's concepts are also published as a vocabulary that tools can load
without a C++ parser. Every interface and aggregate is an OWL class, with its C++
bases as `rdfs:subClassOf`. Every accessor is a property with its domain and range,
every enumeration a SKOS concept scheme carrying its numeric values, and the two
lifecycle state machines are `hc:mayTransitionTo` links between status concepts.
Each data item's canonical dimension ordering is attached to its class.

Term IRIs live under `https://hydrocouple.org/HydroCouple/vocabulary/#` and resolve
to the [term index](https://hydrocouple.org/HydroCouple/vocabulary/); the same graph
is published as [Turtle](https://hydrocouple.org/HydroCouple/vocabulary/hydrocouple.ttl)
and [JSON-LD](https://hydrocouple.org/HydroCouple/vocabulary/hydrocouple.jsonld).
This vocabulary names the *standard's* concepts. The physical quantities components
exchange are named in external vocabularies (CF standard names, QUDT, CSDMS) through
`IValueDefinition::standardName()` and `conceptURI()`.

The files under `docs/vocabulary/` are generated by `python tools/generate_vocabulary.py`
and committed; the Python test suite fails when they no longer match the headers,
which remain the normative definition.

---

## Python Bindings

The [`python/`](python/README.md) package (`hydrocouple`, PEP 440 version `2.0.0b2`) mirrors the standard 1:1 as Python abstract base classes and bridges both directions through Cython:

- **Python consuming C++:** `hydrocouple.loader.load()` opens a compiled component library and drives it from Python, exchanging fields as NumPy arrays through the zero-copy hyperslab data plane (the ndarray *is* the `BufferDescriptor` — data pointer, dtype, shape, strides), with the GIL released around C++ compute.
- **C++ consuming Python:** `PyComponentBridge` presents a Python component to C++ workflows as a real `IModelComponent*`, including its data items, `capabilities()`, and `errors()` queue.

```bash
cd python
pip install .
python setup.py build_ext --inplace   # the tests run against the source tree
python -m pytest
```

---

## Testing

Unit tests are built when `HYDROCOUPLE_BUILD_TESTS=ON`. The test executable is `hydrocouple_tests` (153 Google Tests), linked against the `HydroCouple`, `GTest::gtest`, and `GTest::gtest_main` targets, and uses `gtest_discover_tests()` for CTest integration.

**Test file `test_core_types.cpp`** covers:
- `DataKind` element sizes and the `DataKindOf<T>` trait mapping
- `BufferDescriptor` arithmetic: element counts, contiguity (packed, pitched, strided, broadcast), byte offsets
- The normative lifecycle transition table (`isValidComponentStatusTransition`)
- A functional reference `IComponentDataItem` implementation exercising hyperslab correctness: interior slabs, strided/pitched destinations, and kind/bounds/rank rejection

**Test file `test_hydrocouple.cpp`** covers:
- Enum class values and implicit-conversion behavior across all headers
- Interface type properties (abstractness, virtual destructors, inheritance chains) for the core, temporal, spatial, spatiotemporal, and distributed interfaces
- Hyperslab parameter acceptance through a stub data item

**Test file `test_spatial_wkb.cpp`** covers:
- `WKBByteOrder` enum class values, underlying type (`uint8_t`)
- `WKBGeometryType` enum class: 2D, Z, M, and ZM type codes, held equal to `IGeometry::GeometryType`
- `Point`, `PointZ`, `PointM`, `PointZM` struct sizes, `trivially_copyable`, `standard_layout`, `trivially_default_constructible`
- Decoded geometry structures and the `WKBGeometry` unions, told apart through `header.wkbType`
- Reading and writing WKB byte streams in both byte orders, against streams written by GEOS, and refusing truncated or hostile input

**Test file `test_spatial_wkb_names.cpp`** compiles the WKB header after global declarations of `Point`, `LinearRing`, `WKBPoint` and others (on macOS, the system's own `::Point`).

```bash
# Build and run tests
cmake -B build -DHYDROCOUPLE_BUILD_TESTS=ON \
  -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake
cmake --build build
ctest --test-dir build --output-on-failure
```

The Python bindings carry their own pytest suite, including enum-parity checks that parse these headers directly and an end-to-end C++/Python interop proof; see [`python/README.md`](python/README.md).

---

## Continuous Integration

Four GitHub Actions workflows build, test and release the project:

| Workflow file | Name | Runs on | What it does | Platforms |
|---|---|---|---|---|
| `build_and_unit_test.yml` | **Build and Unit Test** | pushes and pull requests to `main` and `dev` | Builds with `HYDROCOUPLE_BUILD_TESTS=ON` and runs `ctest`; builds the Python extension and runs its suite, once with PyTorch and JAX installed | Linux x64, macOS arm64, Windows x64 (Python 3.13), and Linux on Python 3.10 and 3.15 |
| `build_and_package.yml` | **Build and Package** | the same, and `v*` tags | Runs CPack and keeps the `.tar.gz`/`.zip`/`.nupkg` as artifacts; a version tag also pushes the NuGet packages to GitHub Packages | Linux x64, macOS arm64, Windows x64 |
| `build_docs.yml` | **Documentation** | the same, when documented files change | Builds the Doxygen C++ docs and the Sphinx Python docs; a push to `main` or `dev` deploys them to GitHub Pages | Linux x64 |
| `release_wheels.yml` | **Release Wheels** | `v*` tags, or by hand | Builds and tests the wheels and the sdist; a version tag publishes them to PyPI and creates the GitHub release, a manual run only builds | Linux x64 and arm64, macOS x64 and arm64, Windows x64 |

A version tag publishes only if `tools/check_release.py` accepts it: the tag must name the version `CMakeLists.txt` declares and its commit must be on `main` or `dev`.

The C++ workflows use vcpkg at ref `2026.07.29` and cache packages via the GitHub NuGet feed (`https://nuget.pkg.github.com/HydroCouple/index.json`).

---

## Documentation

Both documentation sites are co-deployed by `build_docs.yml` and cross-linked (the Doxygen navbar carries a *Python API* tab; the Sphinx navbar links back to the *C++ Interface Docs*):

- **C++ interface standard (Doxygen):** [https://hydrocouple.org/HydroCouple/](https://hydrocouple.org/HydroCouple/)
- **Python bindings (Sphinx):** [https://hydrocouple.org/HydroCouple/python/](https://hydrocouple.org/HydroCouple/python/)
- **HydroCoupleSDK (reference implementation):** [https://hydrocouple.org/HydroCoupleSDK/](https://hydrocouple.org/HydroCoupleSDK/) — concrete base classes implementing this standard ([source](https://github.com/HydroCouple/HydroCoupleSDK))

Release notes live in [CHANGELOG.md](CHANGELOG.md).

---

## Citation

If you use HydroCouple in your research, please cite:

```
Buahin, C.A., Horsburgh, J.S., 2018. Advancing the Open Modeling Interface (OpenMI)
for integrated water resources modeling. Environmental Modelling & Software 108, 133–153.
https://doi.org/10.1016/j.envsoft.2018.07.015
```

**BibTeX:**
```bibtex
@article{buahin2018openmi,
  author  = {Buahin, Caleb A. and Horsburgh, Jeffery S.},
  title   = {Advancing the Open Modeling Interface ({OpenMI}) for integrated water resources modeling},
  journal = {Environmental Modelling \& Software},
  year    = {2018},
  volume  = {108},
  pages   = {133--153},
  doi     = {10.1016/j.envsoft.2018.07.015}
}
```

Please also cite the version of the software you used. Releases from 2.0.0-beta.1 on
are archived on Zenodo, each with a DOI of its own:

- 2.0.0-beta.2: [10.5281/zenodo.25885407](https://doi.org/10.5281/zenodo.25885407)
- 2.0.0-beta.1: [10.5281/zenodo.25661618](https://doi.org/10.5281/zenodo.25661618)
- all versions (resolves to the latest): [10.5281/zenodo.25661617](https://doi.org/10.5281/zenodo.25661617)

ORCID: [0000-0002-9859-2264](https://orcid.org/0000-0002-9859-2264)

---

## License

HydroCouple — including the C++ interface headers, the Python bindings, the tests, and the documentation — is released under the [MIT License](License).  
Copyright © 2014–2026 HydroCouple / Caleb Buahin.

---

## References

### Foundational Publications

* Buahin, C.A., Horsburgh, J.S., 2018. Advancing the Open Modeling Interface (OpenMI) for integrated water resources modeling. *Environmental Modelling & Software* 108, 133–153. https://doi.org/10.1016/j.envsoft.2018.07.015

* Buahin, C. and J. Horsburgh, 2016. From OpenMI to HydroCouple: Advancing OpenMI to Support Experimental Simulations and Standard Geospatial Datasets. *International Congress on Environmental Modelling and Software*. Toulouse, France. http://scholarsarchive.byu.edu/iemssconference/2016/Stream-A/11

### Applications

* Buahin, C.A., Horsburgh, J.S., Neilson, B.T., 2019. Parallel multi-objective calibration of a component-based river temperature model. *Environmental Modelling & Software* 116, 57–71. https://doi.org/10.1016/j.envsoft.2019.02.012

* Mihalevich, B.A., Neilson, B.T., Buahin, C.A., Yackulic, C.B., Schmidt, J.C., 2020. Water Temperature Controls for Regulated Canyon-Bound Rivers. *Water Resources Research* 56, e2020WR027566. https://doi.org/10.1029/2020WR027566

* Mihalevich, B.A., Neilson, B.T., Buahin, C.A., 2022. Evaluation of the ERA5-Land Reanalysis Data Set for Process-Based River Temperature Modeling Over Data Sparse and Topographically Complex Regions. *Water Resources Research* 58, e2021WR031294. https://doi.org/10.1029/2021WR031294

* Leach, J.A., Neilson, B.T., Buahin, C.A., Moore, R.D., Laudon, H., 2021. Lake Outflow and Hillslope Lateral Inflows Dictate Thermal Regimes of Forested Streams Draining Small Lakes. *Water Resources Research* 57, e2020WR028136. https://doi.org/10.1029/2020WR028136

* Leach, J.A., Moore, R.D., Laudon, H., Buahin, C.A., Neilson, B.T., 2022. Do headwater lakes moderate downstream temperature response to forest harvesting? Illustrating opportunities and obstacles associated with virtual experiments. *Hydrological Processes* 36, e14593. https://doi.org/10.1002/hyp.14593

