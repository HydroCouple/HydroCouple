# HydroCouple 2.0.0-beta.1 — pre-release review

**Date:** 2026-12-24
**Reviewed:** `dev` at `6481de3` (one commit ahead of `origin/dev`): the eight interface headers (ABI 5), the Python package (`hydrocouple` + `_hydrocouple`), tests, packaging and CI.
**Method:** the core header was read line by line; five parallel reviewers covered the spatial headers, the temporal/distributed/helpers/ABI headers, the Cython core, the DLPack/overlay/spatial wrappers, and the pure-Python mirror; a sixth covered packaging and CI. Every release-blocking item below was then rechecked against the source, and most were reproduced.

**Fixed since, in the working tree on `dev` (uncommitted, 2026-12-24):**

- 2.3 (use-after-free on wiring), 2.4 (NumPy views), 2.5 (null wrappers and `None` arguments), 2.7 (`canConsume` ambiguity);
- the first and third rows of the 4.1 table (proxy method names, role-aware `can_consume`), 4.2 item 4 (`except +`), 4.3 item 1 (torch version counter);
- the three `CITATION.cff` errors in 5 item 6 (the article title as the software title is left for the owner);
- 2.2 (the loader reads the ABI stamp, refuses a mismatch and loads `HYDROCOUPLE_DECLARE_COMPONENT` libraries) and 4.2 item 8 (`load()` destroys its component before the library closes and calls `setLibraryFilePath`);
- 2.6 (the WKB header): names are in `HydroCouple::Spatial::WKB`, each structure has a real type field and the unions a `header` member, the three identifier typos are fixed, the header and README no longer call the structures a byte layout or C-compatible, and `hydrocouplehelpers.h` has stream readers and writers tested against GEOS output. The alternative this review suggested, leaving the header out of 2.0, was not taken;
- section 5, items 1 to 3, 5, 7 and 10, and in the repository's files items 4 (`tools/check_release.py`), 8 (NuGet pushes on tags only) and 9 (README, `usage`), and in item 11 the version parity test and the README's counts. Left for the owner: the `pypi` environment and its reviewers, the PyPI trusted publisher, adding `main` to the `github-pages` environment's branches (it allows `dev` and `master`), the port's SHA512 (needs a pushed tag), bringing `main` up to `dev`, pushing the `v2.0.0-alpha.2` tag, and folding `Unreleased` into the release's changelog. The GitHub release still carries Python files only. **The changed workflows have been linted, not run;**
- 2.1 in source only: `posix.dlfcn` is gone and `_hydrocouple/src/dynamic_library.cpp` has a `LoadLibraryExW` path, type-checked against stub declarations of the Win32 calls. **No Windows build has been made**, so 2.1 stays open until one green `workflow_dispatch` run of `release_wheels.yml`. The test components are now built with the extension's own toolchain (`tests/component_build.py`), not `g++` first.

Verified on a clean build: C++ 194/194 under ASan and UBSan (after the WKB work), Python 587 passed and 4 skipped (3.13, from the installed wheel and from the sdist; 3.10, 3.14 and 3.15 pass 512 without PyTorch and JAX), and the lifetime and loader tests again under `MallocScribble`. Still open in 2.3's area: 4.2 item 9 (geometries made by C++ operations). The loader's exact stamp comparison makes 3.3 item 5 (the stamp carries the compiler's major version) bite Python users too; `allow_abi_mismatch=True` is the stopgap. Everything else below is open.

How each finding was established:

- **[reproduced]** — rerun in this review on a clean build of `HEAD`.
- **[probe]** — a reviewer compiled or ran a probe; the cited source was rechecked by reading.
- **[read]** — reading only.

## 1. Test results

Built from a `git archive HEAD` copy, outside the repository.

| Suite | Result |
|---|---|
| C++ (`hydrocouple_tests`, AddressSanitizer + UBSan, `-Wall -Wextra`) | 163 of 163 passed, no warnings |
| All eight headers, `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Woverloaded-virtual` | no warnings |
| Python (`pytest`, CPython 3.13, NumPy 2.5, torch and JAX installed) | 441 passed, 4 skipped (3 need a GPU, 1 needs `rdflib`) |

The suites pass while every finding below exists. The tests check enum values, inheritance and one fixture component; they do not exercise object lifetimes across wrappers, threads, exceptions through the bridge, the loader, Windows, or most of the spatial contracts.

**The compiled extension in the working tree is stale.** `python/_hydrocouple/*.so` date from 29 September and 2 October; `_core.pyx` is from 13 November and `hydrocouple.h` from 27 November. Running `pytest` in the tree without rebuilding tests pre-ABI-5 binaries.

## 2. Release would fail or publish something wrong

These stop the tag.

### 2.1 The Windows wheel cannot compile, so nothing would publish [read]

`python/_hydrocouple/_core.pyx:2215` does `from posix.dlfcn cimport dlopen, dlsym, dlclose, dlerror, RTLD_LAZY` unconditionally. There is no `LoadLibrary` path anywhere in the bindings. `release_wheels.yml:40` builds on `windows-latest`, and the `publish` job (`:85`) needs every wheel job, so a failed Windows leg means no PyPI upload and no GitHub release. The workflow has never run (`gh run list` shows no runs), and the only bindings CI is Ubuntu.

Fix: move loading behind a small `#ifdef _WIN32` header (`LoadLibraryExW`/`GetProcAddress`/`FreeLibrary`), or drop Windows from the matrix and from `python/README.md:169` for this beta. Either way, get one green `workflow_dispatch` run before tagging. The Windows tests also pick `g++` first and build a `.so` (`tests/test_interop.py:314`, `test_examples.py:52`), which would load a MinGW library into an MSVC extension.

### 2.2 The README promises an ABI check the loader does not make [reproduced by reading; probe]

`python/README.md:176-179` says "the loader compares the component's ABI stamp and refuses a mismatch". `load_component` (`_core.pyx:2243-2299`) opens the library, looks up `CreateComponentInfo` and calls it. Nothing in `python/` reads `hydrocouple_component_abi_v1`. Two consequences:

- A library built at another ABI or with another toolchain is called through mismatched vtables with no diagnostic.
- A library written to the standard's own convention (`HYDROCOUPLE_DECLARE_COMPONENT`, which exports `hydrocouple_component_info_v1`) cannot be loaded at all: `OSError: Symbol 'CreateComponentInfo' not found` [probe].

A PyPI page cannot be edited after upload. Implement the check (stamped entry points first, legacy only with an explicit opt-in), or remove the sentence.

### 2.3 Use-after-free when two wrapped C++ objects are wired together [reproduced]

`add_consumer`, `set_provider`, `add_provider`, `add_adapted_output`, `create_adapted_output`, `add_model_component` and the `workflow` setter (`_core.pyx:1122-1253`, `1443-1466`, `1854-1862`, `2088-2099`) hand C++ a raw pointer to an object owned by another Python wrapper and keep no reference to that wrapper.

Reproduced: create an adapted output on a component's output, drop the component, read `adapted.adaptee`. Without a debug allocator it returns `<CppOutputWrapper id='discharge'>` from freed memory; with `MallocScribble=1` it segfaults (exit 139). The same holds for `workflow.add_model_component(info.create_component_instance(), role)` and for a consumer whose component is dropped [probe].

Fix: a keep-alive table keyed by the holder's C++ address, filled on `add_*`/`set_*`/`create_*` and emptied on the matching `remove_*` and on the holder's deallocation.

### 2.4 NumPy views over C++ spans do not keep their owner alive [reproduced]

`_spatial.pyx:44-71` and `_temporal.pyx:33-44` build arrays over a raw pointer through a Cython memoryview. Every `mesh_view` property, the grid `node_xs/node_ys/node_zs/active_cells`, `interface_elevations` and `times` use them.

Reproduced: taking the view leaves the wrapper's reference count unchanged; `view.flags.writeable = True` is accepted; `np.asarray(view.base…)` is writable. A reviewer's probe read `[7. 7. 7. 7. 7.]` from a view that had held `[2. -1. -4. -7. -10.]` after the fixture was dropped.

Fix: `PyArray_SimpleNewFromData` + `PyArray_SetBaseObject(arr, owner)`, then clear the writeable flag. With a non-buffer base NumPy also refuses to re-enable writing.

### 2.5 Any wrapper class can be built holding a null pointer [reproduced]

`_core.CppModelComponentWrapper().status` segfaults (exit 139). `workflow.add_model_component(None)` and `remove_model_component(None)` do too [probe], because a typed Cython argument accepts `None`. Add `not None` and make the wrappers non-instantiable from Python.

### 2.6 `hydrocouplespatialwkb.h` is not ready to be a stable header [reproduced]

- **Global, unprefixed names.** `Point`, `PointZ`, `LinearRing`, `WKB*` and others are in the global namespace. Including the header after `<CoreFoundation/CoreFoundation.h>` fails: `redefinition of 'Point'`, and the header's own `static_assert(sizeof(Point) == 2 * sizeof(double))` fires.
- **The structs are not WKB.** `sizeof(WKBPoint)` is 24 with coordinates at offset 8; a WKB point is 21 bytes with coordinates at offset 5. `wkbType` is a `static constexpr`, so there is no per-instance type to inspect, and the unions have no discriminator. The header says a raw WKB byte stream can be interpreted through them; it cannot. "C-compatible" (also `README.md:49`, `:269`) is false: `enum class` and `static constexpr` do not compile as C.
- **Identifier typos that become permanent.** `wkbTinZM` beside `wkbTIN`/`wkbTINZ`/`wkbTINM`; `byte_order` in the four collection structs against `byteOrder` everywhere else; union members `Polyhedralsurfacez/m/zm` against `polyhedralsurface`.

Nothing in HydroCouple, its bindings, the SDK, HydroCoupleOgc or HydroCoupleComponents includes this header. The cheapest sound option is to leave it out of the 2.0 surface.

### 2.7 `IMultiInput::canConsume(provider, message)` does not compile [reproduced]

`hydrocouple.h:2680` adds `using IInput::canConsume;` next to a three-argument overload whose third parameter has a default (`:2708`). A two-argument call through an `IMultiInput` is ambiguous:

```
error: call to member function 'canConsume' is ambiguous
```

Remove the using-declaration (the defaulted overload then serves two-argument calls) or drop the default. The Python side has the mirror-image hole: there is no role-aware `can_consume` (`core.py:1517`), although `core.py:1282` tells an output to call `consumer.can_consume(self, provider_role)`; against the wrapper that raises `TypeError` [probe].

## 3. Decide before the interface freezes

None of these crashes today. Each changes a vtable, a base list or a data layout rule, so it cannot be changed after a stable 2.0 without another ABI break.

### 3.1 Core (`hydrocouple.h`)

1. **Wiring and adapter methods have no failure channel.** The conventions page (`:123-138`) says every failure takes one of two shapes: lifecycle methods set `Failed`, and `bool` + message methods return false. These are `void` and fit neither: `IOutput::addConsumer` (`:2211`), `addAdaptedOutput` (`:2254`), `updateValues` (`:2293`), `IAdaptedOutput::initialize` (`:2345`), `refresh` (`:2367`), `IArgument::saveData` (`:2082`). An adapted output has no status and may have no owning component, so a failed `addConsumer` or `initialize` on one is reported only by an optional exception — the channel the same page says must not be the only one. `IAdaptedOutputFactory::createAdaptedOutput` (`:2576`) returns `nullptr` "with an entry queued on the factory's component", but a factory has no component accessor and `IAdaptedOutputFactoryComponent` has no `errors()`. Give these `bool` + message.
2. **`WaitingForData` cannot be torn down.** The table (`hydrocouplehelpers.h:292`) allows only `Updating` or `Failed` from it; `finish()` is not legal, and no API lets an orchestrator fail a component. The `update()` text (`:1037-1039`) tells the orchestrator to "declare the composition deadlocked and fail it". Add `WaitingForData → Finishing`. `tests/test_core_types.cpp:461` ("torn down from any resting state") omits this status.
3. **The `Refuse` rule asks a provider for an illegal transition.** `hydrocoupletemporal.h:304-306` and `hydrocouple.h:2275-2277`: a provider that refuses "must set its owning component to WaitingForData". A queried provider rests at `Updated` or `Done`, and the table rejects both transitions. The waiting party is the consumer. A `Done` provider asked beyond its end has no defined answer, and `updateValues()` returns `void`.
4. **Predicates would flood the error queue.** `:132-133` and `:1096` say every `bool` method that returns false queues an `Error`. That covers `IInput::canConsume` (a `const` query a GUI calls while the user explores connections), `validateLicense`, and in the distributed header `ping()`, `test()` and `isConnected()`. Exempt queries.
5. **Two message styles.** `getValuesInto`, `setValuesFrom`, `vjp`, `jvp`, `addModelComponent` take `std::string *message = nullptr`; `saveState`, `restoreState`, `IArgument::initialize`, `serialize`, `canConsume`, `validateLicense` take `std::string &message`. Pick one.
6. **Destination rank is unspecified.** `getValuesInto` (`:1905-1909`) requires only that the destination's element count equal the product of `count`. `Helpers::getValue` passes a rank-1 `{1}` descriptor for an item of any rank; the reference item in `tests/test_core_types.cpp` accepts a flat `{6}` destination for a 2×3 selection, returns true and fills two of six elements, and accepts negative counts [probe]. State one rule: shape equals `count`, or C-order mapping by element count.
7. **Re-initialization after validation.** `initialize()` is legal from `Created`, `Failed` and `Initialized` only. A user who validates and then edits an argument must `finish()` to `Created`, which only restartable components support. Decide whether `Valid`/`Invalid → Initializing` should be legal.
8. **`Done` contradicts the table.** `:798-799` says a further `update()` leaves the state unchanged; the table does not allow `Done → Updating`.
9. **Roles cannot be read back.** `IMultiInput::providers()` and `IWorkflowComponent::modelComponents()` return the objects but not the role each was added with, so a host that saves a composition must track roles itself. `IWorkflowComponent` also has no `arguments()`, which leaves workflow settings outside the "configuration is expressible through arguments" rule (`:2132-2134`), and the header does not say who calls `initialize()`, `validate()` and `finish()` on managed components (only `prepare()` is stated).
10. **Naming that becomes permanent.** `ArgumentInputType::MEMORY_OBJECT` beside PascalCase enumerators; `getAvailableAdaptedOutputIds` beside get-less accessors; `clone_optional_arguments`; `providerLabels()` against `providerRole`/`providerRoleIdentifier` parameters. `IDimension::LengthType`, `FundamentalUnitDimension`, `DistanceUnits` and `ArgumentInputType` have no fixed underlying type or pinned values, unlike the status enums, though the Python mirror depends on the values.
11. **`emit` collides with Qt.** `ISignal::emit` (`:412`) does not compile where Qt's `emit` macro is defined [reproduced]. HydroCoupleComposer already sets `QT_NO_KEYWORDS` and calls it mandatory; say so in the header and README, or rename.
12. **`validComponentDataItemTypes()` returns `std::type_info` pointers** (`:2096`), which cannot cross a process or a language; the Python wrapper returns name strings while the ABC is annotated `list[type]`.

Documentation slips in the same file: `setDescription` brief says "Gets" (`:467`); "will when" (`:737`); `Created` "must and will be followed by Initializing" though `Created → Failed` is legal (`:713`); `:879` and `:961` disagree on what is accessible in `Created` (and neither lists `setReferenceDirectory`); `adaptedOutputFactories()` says factories "can be added and removed" with no such method (`:687`); `modelComponentLabels()` has the brief of a renamed method (`:2865`); "All rights reserved" sits beside an MIT grant (`:16`); `<array>`, `<list>`, `<functional>` are unused.

### 3.2 Spatial (`hydrocouplespatial.h`)

1. **Three orderings for the Component, Layer and Entity dimensions.** `:73-75` says Component is trailing; `:1835-1838` and `:1878-1881` say `{entity, Component, additional…}`; `:2203-2205` says `{entity, layer}` and "before any Component dimension". `hydrocouple.h:1873-1876` makes the ordering normative, so two conforming producers can lay out a layered vector field differently. The base items also say "dimension 0 of shape()" where every `ITime*` subtype puts time at 0. State one rule once and have accessors say "locate through `role()`".
2. **`INetwork` has no spatial reference system** (`:1169-1207`), yet `:2115-2117`, `:2279-2282` and `:157-162` rely on the parent geometry's vertical datum and units for layered-network and cross-section data. Adding a pure virtual later breaks every implementer.
3. **`ITimeSeriesTINComponentDataItem` is not an `ITINComponentDataItem`** [reproduced: `is_base_of` is false] (`hydrocouplespatiotemporal.h:102`). `ITimeIdBasedComponentDataItem` has the same gap against `IIdBasedComponentDataItem`. `dynamic_cast` to the non-temporal interface fails, and `as_spatiotemporal()` in the bindings raises `TypeError` on a conforming time-TIN item [read]. The nine spatiotemporal class names also mix `ITime…` and `ITimeSeries…`.
4. **`RasterDataType` says it mirrors GDAL but diverges at 12 and 13** (`:1297-1334`): GDAL has `UInt64`, `Int64`, `Int8` at 12–14; here 12 and 13 are `ARGB32` and `ARGB32_Premultiplied`. `Int8`, `Int64` and `UInt64` have no raster type, and a cast from `GDALDataType` turns 64-bit rasters into colour. `tests/test_hydrocouple.cpp:502` pins the colliding values.
5. **Regular-grid items do not define non-cell data** (`:1976-2072`): `location()` may be Node, Edge or Face, but the canonical shape stays `{yCell, xCell}`; and grid, raster and geometry items have no `SpatialDataType`/`vectorBasis()`, while the same concept is `networkDataType()` on one item and `meshDataType()` on another.
6. **`MeshLocation::Face` carries two meanings on layered meshes** (`:2231`): cell face in plan, and layer interface vertically (where the layer dimension is `layerCount()+1`, stated nowhere). A separate vertical location on `ILayering` is cheap now.
7. **`ICrossSection`** exists only on the layered network item, so depth-averaged models (the HEC-RAS and SWMM cases the docs name) would have to invent a layering; `stations(double*, double*)` takes unsized raw buffers beside span-taking neighbours.
8. **DE-9IM predicates and `distance()` cannot say "not supported"** (`:427-506`). The SDK's adapter returns false for `disjoint` and `intersects` alike, which is logically impossible.
9. Smaller contract gaps: variable active layers per column (`:2134`); `AlongEntity` with `Scalar` (`:83`, `:103`); object accessors not tied to `IMeshView` indexes or edge direction (`:1180-1243`); span invalidation is undetectable except on `IVerticalCoordinate`; `z()`/`m()` "return NIL" for a `double` (`:613`); `coordinateDimension()` counting (`:349`); the raster's `addRasterBand()`/`IRasterBand::write()` bypass the item's data plane (`:1359`, `:1420`).

### 3.3 Temporal, distributed, helpers, component ABI

1. **Julian-day doubles and the equality tolerance** (`hydrocoupletemporal.h:46-57`). Resolution near the present is 40 µs; the tolerance is 0.86 ms. Reproduced: accumulating a 1 s step for 30 days drifts **14 s**. The comment says the tolerance covers "an accumulated step on one, a parsed timestamp on the other"; it does not. Require times as `t0 + n·dt`, require `times()` strictly increasing by more than the tolerance, and decide now whether the bulk accessor should be modified Julian days or seconds from a declared epoch (about 64 times finer).
2. **CF calendar** (`:119-122`). CF `standard` is the mixed Julian/Gregorian calendar; proleptic Gregorian is `proleptic_gregorian`. The epoch "4713 BC January 1" is a proleptic-Julian date.
3. **String descriptors from the helpers have a zero element size** [reproduced: `itemSizeBytes=0`, `sizeof(std::string)=24`] (`hydrocouplehelpers.h:137-158`), against `hydrocouple.h:262-267`. `byteOffset` then returns 0 for every element.
4. **`Helpers::getValues`/`setValues` never compare the span size with the product of `count`** (`:393-414`), so a short span overruns [probe].
5. **Component ABI stamp** (`hydrocouplecomponentabi.h`):
   - An exception from `InfoType`'s constructor leaves an `extern "C"` function (`:244-249`). Wrap, return null, mark `noexcept`.
   - It rejects compatible pairs: it carries `clang-<major>`/`gcc-<major>` (`:115-118`), so wheels built in a pinned CI image would refuse most user-built components once the check exists. The MSVC branch already names only the family.
   - It accepts incompatible pairs: two static-CRT images both stamp `crt=mt` and match though the header says they cannot work; `"unknown"` matches `"unknown"`; RTTI is not in the stamp.
   - The header blesses the unstamped `CreateComponentInfo` fallback (`:197-214`). State that a present but mismatched stamp never falls back.
6. **Distributed** (`hydrocoupledistributed.h`): `IDistributedModelComponent` has getters only, and `ITransport` cannot map a partition rank to an endpoint (`:150-245`); after `IExchangeRequest::cancel()` nothing separates cancelled from succeeded, and the destructor blocks without cancelling (`:57-104`); one `requestTimeout` covers both liveness and an `update()` that may run for hours (`:257-262`); the partition epoch has no owner-side counterpart to compare with (`:348-351`).
7. Smaller: `elementCount` has no overflow or negative-extent guard; `isContiguous` is false for an empty array; `char` types map to integer kinds; the temporal constants should be `inline constexpr`.

## 4. Python bindings

### 4.1 Mirror drift

A parity script compared 97 classes, 424 pure virtuals, 27 enums and 255 enumerators. Enum names and values match throughout. Six real mismatches:

| Python | Header | Problem |
|---|---|---|
| `IProxyModelComponent.connect_remote`, `disconnect_remote` (`distributed.py:188,199`) | `connectToPeer`, `disconnectFromPeer` | pre-rename names; whitelisted in `test_abc_parity.py:46-49` |
| `IWorkflowComponent.add_model_component -> bool` (`core.py:1669`) | `bool` + message | the only such method not mirrored as `(ok, message)`; a later change is silently breaking because a tuple is truthy |
| no role-aware `IMultiInput.can_consume` | `canConsume(provider, message, role)` | see 2.7 |
| `IVertex.vertex_index` (`spatial.py:562`) | none | invented abstract member |
| none | `HYDROCOUPLE_ABI_VERSION` | no Python constant |

Three of these are hidden by allow-lists in `test_abc_parity.py` (`RENAMED`, `NOT_MIRRORED`, `PYTHON_ONLY`). That test compares name sets only: not parameter counts, return shapes, base classes or property-versus-method, and a C++ interface with no ABC passes silently.

Property-versus-method is inconsistent: `capabilities()` and the `differentiable_*()` getters are methods beside sibling properties, while C++ factories that return a new object (`IGeometry.boundary`, `ISurface.centroid`, `point_on_surface`) are properties. Pick one rule before the names freeze.

### 4.2 Bridge defects

1. **`states()` calls the C API without the GIL** (`py_component_bridge.h:399`); a C++ caller inside a `nogil` region segfaults [probe].
2. **`setReferenceDirectory()` calls `set_reference_directory`**, which no class defines (`py_component_bridge.h:524`; the ABC has a property). The directory is silently not set [probe].
3. **Python exceptions in callbacks are printed and dropped.** A Python component whose `initialize()` raises leaves C++ seeing `Created` with an empty error queue, and the driver carries on through `finish()`. A slot that raises `SystemExit` ends the process from inside a property setter; `KeyboardInterrupt` is swallowed [probe].
4. **Most `.pxd` virtuals lack `except +`** (`_core.pxd:156-535`, also the grid accessors and `time()`), so a C++ exception terminates the interpreter. `saveState`/`restoreState`/`releaseState` on the component lack it while the adapter versions have it.
5. **Only `update()` and the data plane release the GIL**; `initialize`, `validate`, `prepare`, `finish`, `refresh` and checkpointing hold it.
6. **`capabilities()` raises for any vendor capability** (`_core.pyx:1837`; `<int>` cast of a `uint32`, and `IntEnum` rejects unknown values) [probe].
7. **Signal emission holds a non-recursive mutex while calling slots**; a slot that disconnects itself hangs [probe].
8. **`load()` never destroys the component** and closes the library under it (`_core.pyx:2284-2299`; the comment refers to an explanation that is not there). `setLibraryFilePath` is never called.
9. **Geometries made by C++ operations keep nothing alive** (`_spatial.pyx:211-213`).
10. **Data-plane failures from a Python item always report "bridge error"** (`py_data_item_bridge.h:89-175`), and a return that is not exactly a 2-tuple is reported as failure after the data was written [probe].
11. **The reverse bridge is partial and has no public entry point.** From C++ a bridged Python component has no inputs, outputs or arguments, a null `componentInfo()`, and `dimensions()` empty beside a non-empty `shape()`. `PyComponentBridge.ptr()` is `cdef` and `add_model_component` accepts only C++ wrappers. `README.md` and `quickstart.rst:57-70` call it "a real `IModelComponent*` delegating every virtual call". Label it experimental or finish it.

### 4.3 DLPack and the overlays

The vendored `hc_dlpack.h` is token-identical to DLPack 1.3 up to `DLManagedTensorVersioned`; capsule renaming, the single deleter call on every path, stride conversion, `byte_offset`, read-only refusal and non-native byte order were all checked and are correct.

1. **A C++ write into a torch tensor does not bump its autograd version** [reproduced]: the version counter stays 0 and `w.grad` comes back `[0,1,2,3]` where zeros are correct, with no error. Call `torch.autograd.graph.increment_version` after a writable call.
2. **`backward` is not marked `once_differentiable`** (`torch.py:71`): with `create_graph=True` the component's second-order term is silently dropped [probe].
3. **`StepDriver` trusts its own step counter** (`differentiable.py:101-166`): an `update()` made outside it, or a second driver on the same component, changes the gradient with no error [probe].
4. **The device path ignores `BufferDescriptor::backend` and `queue`** (`dlpack_bridge.h:390-399`), which `hydrocouple.h:269-292` says name the address space. A CUDA tensor arrives as `{Device, backend=None}`. Not runnable here (no GPU).
5. **A producer that answers `__dlpack__` with a copy is accepted as a destination**; the call returns success and the caller's buffer is unchanged [probe].
6. **JAX**: fails with an unhelpful message in the default 32-bit mode; step records are single-use (a second pullback raises `KeyError`) and leak when the pullback never runs [probe].

### 4.4 Smaller items

`helpers.data_kind_of` maps every unmapped dtype (object, big-endian, complex, `float16`) to `Opaque`, where the C++ helper is a compile error; float indexes are truncated (`start=(0.5, 0)` is accepted); `(ok, message)` tuples are always truthy, so `if item.can_consume(x):` is always true — a small result type with `__bool__` is cheap now and breaking later; public entry points (`PyComponentBridge`, `as_spatial`, …) are documented under the private `_hydrocouple` package; the example and quickstart call `set_provider` and then `add_consumer`, the pattern ABI 5 replaced; diagnostics are decoded as strict UTF-8.

## 5. Packaging and CI

1. **Python versions.** `pyproject.toml:47` builds cp310–cp313 with cibuildwheel v3.3.1. CPython 3.14 and 3.15 are current and 3.10 is end-of-life. Users on 3.14/3.15 get a source build, or with `--only-binary` the `0.0.0.dev0` placeholder, whose import raises.
2. **No licence text in the sdist or wheel**; `License` is one directory above `python/`.
3. **The wheel is mostly generated C++** [reproduced]: 13.3 MB unpacked, of which `_hydrocouple/*.cpp` is 10.4 MB, plus the `.pyx` sources and the test-only `_testing` extension.
4. **Publishing is gated only by a tag name.** The `pypi` environment does not exist yet (it would be auto-created with no reviewer); any `v*` tag on any commit publishes; `skip-existing: true` turns a moved tag into a green run whose GitHub assets differ from PyPI's. The PyPI trusted-publisher setup could not be checked from here.
5. **CI triggers name `master`**; the remote has `main` and `dev`. Pushes and pull requests to `main` run nothing. `origin/main` is 62 commits behind `dev`.
6. **`CITATION.cff`** has the co-author's names swapped (`family-names: "Jeffery"`, `given-names: "Horsburgh"`), the key `orcird`, a URL in `doi`, and the 2018 article's title as the software title. It fails `cffconvert --validate`. Zenodo ingests this file.
7. **CMake package**: `write_basic_package_version_file` lacks `ARCH_INDEPENDENT`, so a 32-bit consumer (wasm32, armv7) rejects a header-only package built on x64; the version file says `2.0.0` for alpha.1, alpha.2 and beta.1 alike (ABI 3, 4, 5). Five `CPACK_NUGET_*` variable names are wrong and ignored, and the description is read before it is defined.
8. **NuGet packages at `2.0.0-beta.1` are pushed on every `dev` push** with skip-duplicate, so the feed's beta.1 is whichever built first. The package workflow does not run on tags, so the GitHub release would carry Python files only.
9. **vcpkg**: the README's instructions name no registry or overlay; the port has `SHA512 0`; the `tests` feature in the README exists only in the root manifest.
10. **Torch and JAX overlays are never tested in CI** (neither is installed there), and the sdist is published without being built or tested from.
11. **Bookkeeping**: `v2.0.0-alpha.2` exists only locally; `dev` is one commit ahead of `origin/dev`, and that commit is the tag check itself; `CHANGELOG.md` has an `Unreleased` section describing beta.1's own plumbing above the beta.1 heading; `__version__` and `docs/conf.py` are literals with no parity test; the README says 114 tests and three workflows.

## 6. Checked and found sound

- Enum names and values across all headers and the Python mirror; both transition tables against their prose, apart from the items in 3.1.
- Version strings (2.0.0-beta.1 / 2.0.0b1) and ABI 5 agree everywhere they are written.
- Every interface has a virtual destructor; all inheritance is `public virtual`; the spatiotemporal diamonds convert unambiguously; visibility pragmas are balanced.
- All counts and indexes are `int64_t`; ownership follows the stated convention (creators return `unique_ptr`, accessors return observers).
- `HYDROCOUPLE_DECLARE_COMPONENT` exports both symbols under `-fvisibility=hidden`, and a cross-image `dynamic_cast` works on macOS arm64.
- The sdist builds from a clean copy, vendors exactly the eight headers, and a wheel built from it imports with the right version.
- `find_package(HydroCouple 2.0 CONFIG)` works from an install prefix and from a moved copy.
- The `hydrocouple` name on PyPI holds only the placeholder, so `2.0.0b1` is free to upload.
- ndarray ⇄ `BufferDescriptor` for C-order, F-order, negative strides, 0-d and empty arrays; read-only and non-native destinations are refused.
- No stale references to the variant type, Qt types, `int` indexes or `mpi*` methods.

## 7. Not covered

Nothing was compiled or run on Windows, Linux, GCC or MSVC, or on a GPU. The device paths of the DLPack bridge were reviewed by reading only. The Doxygen and Sphinx builds were not run.
