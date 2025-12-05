# CVAL 1.0.0 Release Notes

CVAL 1.0.0 is the initial stable release of the library: a small, dependency-free
validation engine written in C23 with a stable C ABI and an optional header-only
C++20/C++23 wrapper. It validates caller-constructed values against schemas
built in code, without a parser, an object model, or hidden global state.

## Highlights

- **C23 core with a stable C ABI.** Public identifiers use `cval_`/`CVAL_`
  prefixes, enumerations are append-only, and `CVAL_ABI_VERSION` is 1.
- **Opaque, reference-counted schemas.** Builders cover strings, signed and
  unsigned integers, floating point, booleans, nulls, enums, arrays, objects,
  custom callbacks, and logical composition (`ALL_OF`, `ANY_OF`, `NOT`,
  `CONDITIONAL`). Finalization validates definitions, recursively finalizes
  children, freezes the graph, and enables concurrent read-only validation.
- **Explicit ownership.** Values are borrowed views; results are caller-owned
  with the first error stored inline and dynamic storage only for additional
  errors; schemas are owned references; allocators are passed explicitly and
  receive matched size/alignment pairs.
- **Deterministic errors.** Stable `CVAL_ERROR_*` codes, bounded inline text,
  dotted/indexed paths, structured fields, safe truncation, and deterministic
  ordering. `cval_validate()` separates operational status from value validity.
- **Practical built-in formats.** Email, URL, URI, UUID, IPv4, IPv6, hostname,
  domain, slug, hex, base64, date, time, datetime, and semantic version profiles
  are bounded ASCII validators, not full RFC or ISO implementations.
- **Optional C++20 wrapper.** Header-only `cval::schema` and `cval::result`
  types provide move-only RAII ownership, fluent builders, `noexcept`
  validation, exception-based validation, and custom callable adapters. C++23
  and exception-disabled builds are tested; C builds do not require a C++
  compiler.
- **CMake packaging.** Shared and static libraries, installed headers, a
  `find_package(cval 1.0)` package config, developer presets, an install and
  consumer integration test, examples, micro-benchmarks, guides, and API
  references.

## Compatibility and versioning

- CVAL follows semantic versioning once releases are tagged. The 1.x line keeps
  the C ABI compatible: enum values and error codes are append-only, and
  structures passed across the ABI carry `struct_size` or a documented layout.
- Applications must compile against headers matching the library version they
  link. `cval_abi_version()` and `CVAL_ABI_VERSION` allow consumers to compare
  the compiled and linked ABI version.
- `CVAL_ERROR_*_CAPACITY`, default limits, and the hard depth limit are
  documented compile-time values in `cval/config.h`; callers should not rely on
  them staying identical across future releases.
- The C++ wrapper is a thin header over the C ABI. It adds no runtime
  dependency beyond the standard library and does not change the C ABI.

## Verification snapshot

On the development machine (Windows, MSVC 19.52, Ninja), the following
configurations were built with warnings as errors and tested with `ctest`:

| Preset | Tests run | Result |
| --- | --- | --- |
| `dev-debug` | 26 | 26/26 passed |
| `dev-release` | 26 | 26/26 passed |
| `dev-static` | 26 | 26/26 passed |
| `dev-shared-only` | 26 | 26/26 passed |
| `c-only` (`CVAL_ENABLE_CPP=OFF`) | 21 | 21/21 passed |

The four bundled examples were run and exited with status 0. The release
benchmark binary is built by `dev-release` but is a manual tool, not a test
threshold. GCC, Clang, macOS, sanitizers, coverage, and the GitHub Actions
workflow files are configured but were not verified locally; see
[verification.md](verification.md) for the full matrix and known gaps.

## Packaging

- `dev-release` builds shared and static libraries, examples, and benchmarks.
- Installation places runtime libraries in `bin/`, archives and import
  libraries in `lib/`, public headers in `include/cval/`, and CMake package
  files in `lib/cmake/cval/` (subject to `GNUInstallDirs` overrides).
- The `test_package_install` CTest case installs into a staging prefix, builds
  a separate `find_package(cval 1.0 REQUIRED)` consumer, and runs it against the
  staged runtime library.
- Release archives and checksums are produced by the local release workflow
  file for tagged builds; that workflow has not been executed in this
  environment, so no archive hashes are published here.

## Known limitations

CVAL is not a parser, does not implement Unicode normalization or full case
folding, validates strings by byte count, and uses practical bounded format
profiles. Error text is bounded and long values are not copied into errors.
See [verification.md](verification.md#intentional-behavior-and-limits) for the
complete list and for concurrency and ABI constraints.

## Getting started

- [README](../README.md) for the overview and quick examples.
- [Getting started](getting-started.md) for the first validation.
- [C API reference](c-api.md) and [C++ wrapper reference](cpp-api.md).
- [Error handling and results](guides/errors.md),
  [composition and custom validators](guides/composition.md), and
  [building, installing, and integrating](guides/building.md).
- [Verification matrix](verification.md) and [release checklist](release-checklist.md).
