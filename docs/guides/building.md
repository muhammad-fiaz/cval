# Building, Installing, and Integrating CVAL

CVAL uses CMake 3.21 or newer. The core is C23; C++ is only needed for the
optional header-only wrapper, its tests, and its examples.

## Presets

`CMakePresets.json` defines the supported developer configurations:

| Preset | Build type | Purpose |
| --- | --- | --- |
| `base` | inherited | Shared defaults for all presets |
| `dev-debug` | Debug | Warnings as errors, tests, examples, C++ enabled |
| `dev-release` | Release | Tests, examples, benchmarks, C++ enabled |
| `dev-static` | RelWithDebInfo | Static library only |
| `dev-shared-only` | Release | Shared library only |
| `c-only` | Release | `CVAL_ENABLE_CPP=OFF` |
| `asan` | Debug | ASan/UBSan where the toolchain supports it |
| `coverage` | Debug | Coverage instrumentation |

Typical loop:

```sh
cmake --preset dev-debug
cmake --build --preset dev-debug
ctest --preset dev-debug --output-on-failure
```

Preset output follows the generator. With the default Ninja generator,
executables and shared libraries land in `build/<preset>/bin` and archives in
`build/<preset>/lib`.

## Options

| Option | Default | Notes |
| --- | --- | --- |
| `CVAL_BUILD_SHARED` | `ON` | Shared library `cval` |
| `CVAL_BUILD_STATIC` | `ON` | Static library `cval_static` |
| `CVAL_BUILD_TESTS` | top-level only | Test executables and CTest registration |
| `CVAL_BUILD_EXAMPLES` | `OFF` | Example programs |
| `CVAL_BUILD_BENCHMARKS` | `OFF` | Micro-benchmarks |
| `CVAL_ENABLE_CPP` | `ON` | C++ tests and examples |
| `CVAL_WARNINGS_AS_ERRORS` | `OFF` | Treat warnings as errors |
| `CVAL_ENABLE_SANITIZERS` | `OFF` | ASan/UBSan instrumentation |
| `CVAL_ENABLE_COVERAGE` | `OFF` | Coverage instrumentation |

At least one of `CVAL_BUILD_SHARED` and `CVAL_BUILD_STATIC` must be enabled.

## Targets

| Target | Kind | Alias |
| --- | --- | --- |
| `cval` | shared | `cval::cval` |
| `cval_static` | static | `cval::cval_static` |

When `CVAL_BUILD_SHARED=OFF`, the static library is exported as `cval::cval`
and no separate shared target exists. When both are enabled, link
`cval::cval` for the shared library or `cval::cval_static` for static linking.
C consumers should not need `CVAL_ENABLE_CPP`.

## C-only builds

A C-only configuration must configure, build, and test without a C++ compiler:

```sh
cmake -S . -B build/c-only -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCVAL_ENABLE_CPP=OFF \
  -DCVAL_BUILD_TESTS=ON
cmake --build build/c-only
ctest --test-dir build/c-only --output-on-failure
```

The core uses only C23 and the C standard library. The bundled C++ tests and
the C++ example are skipped when `CVAL_ENABLE_CPP=OFF`.

## Installing

```sh
cmake --preset dev-release
cmake --build --preset dev-release
cmake --install build/dev-release --prefix /path/to/prefix
```

The install tree contains:

```
bin/        shared library runtime (Windows DLLs)
lib/        static and import libraries
include/cval/*.h and cval.hpp
lib/cmake/cval/cvalConfig.cmake
lib/cmake/cval/cvalConfigVersion.cmake
lib/cmake/cval/cvalTargets.cmake
```

Install locations follow the usual CMake `GNUInstallDirs` variables, so
`CMAKE_INSTALL_LIBDIR` and `CMAKE_INSTALL_INCLUDEDIR` can be overridden.

## Consuming an installed package

```cmake
cmake_minimum_required(VERSION 3.21)
project(consumer LANGUAGES C)

find_package(cval 1.0 REQUIRED)
add_executable(consumer main.c)
target_link_libraries(consumer PRIVATE cval::cval)
```

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/prefix
cmake --build build
```

`find_package(cval)` also defines `cval::cval_static` when the static library
was installed with a distinct name. The package config does not download or
contact anything.

## Consuming from a source tree

```cmake
add_subdirectory(external/cval)
target_link_libraries(my_app PRIVATE cval::cval)
```

Set `CVAL_BUILD_TESTS=OFF` and `CVAL_BUILD_EXAMPLES=OFF` in the parent project
to avoid building CVAL's own tests and examples. `CVAL_BUILD_TESTS` already
defaults to `OFF` when CVAL is not the top-level project.

## Sanitizers and coverage

The `asan` preset enables AddressSanitizer and UndefinedBehaviorSanitizer
on GCC and Clang. The `coverage` preset enables coverage instrumentation. Both
presets are intended for local development; MSVC does not support the same
sanitizer flags, so use them with a GCC or Clang toolchain.

## Toolchain notes

- **MSVC C mode:** MSVC 19.52 compiles the core in C mode but lacks several C23
  conveniences. The implementation avoids `nullptr`, `constexpr`, C atomics,
  and `[[nodiscard]]` in C mode, using compiler intrinsics for reference
  counting and internal alignment helpers instead of `max_align_t`.
- **GCC and Clang:** the core uses `__atomic_*` builtins for reference counts
  and standard aligned allocation where available.
- **C++ standard:** the wrapper requires C++20. C++23 is supported and tested
  through the same header.
- **Windows DLLs:** copy or install the DLL next to the consumer executable, or
  add the install `bin` directory to `PATH` when running tests.

## Verifying an install

A minimal smoke test after installation is to configure a tiny consumer
project with `CMAKE_PREFIX_PATH` pointing at the install prefix, build it, and
run it. `tests/package/` contains the consumer used by the automated package
integration test and is a working example. See
[verification.md](../verification.md) for what has been verified locally and
what remains untested.
