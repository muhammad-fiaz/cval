# Verification Matrix and Known Gaps

This page records what has actually been built and tested on the development
machine, what is configured but unverified, and the intentional limits of the
library. It is meant to keep documentation claims aligned with observed
results.

## Verified locally

Environment: Windows, MSVC 19.52 (C and C++ modes), CMake with the Ninja
generator, default Debug/Release presets as configured in `CMakePresets.json`.
Every row below was configured, built, and tested with `ctest` on this
machine.

| Preset | Library targets | Tests registered | Result |
| --- | --- | --- | --- |
| `dev-debug` | shared `cval` + static `cval_static` | 26 | 26/26 passed |
| `dev-release` | shared + static, examples, benchmarks | 26 | 26/26 passed |
| `dev-static` | static only | 26 | 26/26 passed |
| `dev-shared-only` | shared only | 26 | 26/26 passed |
| `c-only` | shared + static, `CVAL_ENABLE_CPP=OFF` | 21 | 21/21 passed |

All configurations build with warnings treated as errors. The `c-only`
configuration never enables the C++ language and registers only the 21 C and
package tests; no C++ compiler is required on that path.

The test suite includes deterministic unit tests for every public module,
allocation-failure injection, custom allocator size/alignment pairing,
concurrency tests for shared finalized schemas, C++20 and C++23 wrapper
tests, an exception-disabled C++ build, a deterministic randomized property
suite, and an end-to-end `find_package` install/consumer test. See
[tests/CMakeLists.txt](../tests/CMakeLists.txt) for the exact list.

The four bundled example executables (`basic_validation`, `object_schema`,
`custom_validator`, and the C++ `person_example`) were also run from the
`dev-debug` build and exited with status 0.

The `dev-release` benchmarks are built, but they are manual tools and are not
part of CTest. Any numbers printed by them are machine- and load-specific;
they are not verification thresholds.

## Configured but not verified on this machine

The following are present in the repository and wired into CMake or the local
GitHub Actions workflow files, but were not executed here because the required
toolchains or infrastructure are unavailable:

- Linux builds with GCC and with Clang, including the shared/static aliases.
- macOS builds with Clang.
- The `asan` preset with AddressSanitizer and UndefinedBehaviorSanitizer on
  GCC or Clang.
- The `coverage` preset on GCC or Clang (MSVC coverage instrumentation is not
  supported by the build and only emits a configure warning).
- The `dev-static` and `dev-shared-only` presets on non-MSVC toolchains.
- `.github/workflows/ci.yml` and `.github/workflows/release.yml`. These files
  have only been reviewed as text; they have not run on GitHub Actions and the
  YAML has not been parsed by a schema validator on this machine.
- Release archive creation, install layout on Unix-like systems, and runtime
  library path handling on those systems. The package integration test does
  exercise the install layout and a `find_package` consumer on Windows.

Do not treat the matrix above as evidence for those configurations until they
have been run.

## Intentional behavior and limits

- **No parser.** CVAL validates `cval_value_t` views that callers construct.
  It does not parse JSON, YAML, or any wire format.
- **Byte-oriented strings.** All string lengths and numeric constraints on
  strings are byte counts. Case-insensitive comparison is ASCII-only and does
  not perform Unicode case folding. Schema field names are NUL-terminated C
  strings, so they cannot contain embedded NUL bytes; value object field views
  may contain embedded NULs.
- **Practical formats.** `CVAL_FORMAT_*` profiles are bounded ASCII
  validators, not complete RFC or ISO implementations. For example, calendar
  dates and hostname edge cases are checked by practical range and syntax
  rules, not by a full standards test suite.
- **Bounded error text.** `cval_error_t` stores messages, paths, fields, and
  constraints in fixed inline buffers. Long text is truncated safely. Paths
  append field names verbatim, so field names containing `.` or brackets can
  make display paths ambiguous.
- **Error budgets.** `CVAL_DEFAULT_MAX_ERRORS` is 16 and
  `CVAL_DEFAULT_MAX_DEPTH` is 64, with a hard depth limit of 256. When the
  budget is reached, validation stops early, sets the truncated flag, and
  still returns `CVAL_STATUS_OK`.
- **Allocation.** Primitive validation and single-error reporting do not
  allocate for error storage. Multi-error validation allocates an error array
  from the result's allocator. Schema builders allocate for constraints,
  metadata, defaults, and children when those features are used.
- **Default values.** Optional object fields with defaults validate a
  deep-copied default when absent. Required fields with defaults are rejected
  at finalization. Input objects are never mutated.
- **Logical composition.** `ANY_OF`, `NOT`, and `CONDITIONAL` conditions
  discard trial errors; `ALL_OF` and the selected `CONDITIONAL` branch report
  errors to the caller. See
  [guides/composition.md](guides/composition.md).
- **Concurrency.** A finalized schema is immutable for validation and metadata
  reads. Building, finalizing, retaining, or destroying shared schemas requires
  external synchronization. Each thread needs its own result or wrapper result.
  Custom validator `user_data` is not synchronized by CVAL.
- **ABI.** Enum values are append-only and `cval_`/`CVAL_` names are reserved
  for the public surface. Applications must compile against matching headers
  and library versions; cross-compiler binary compatibility is not claimed.
- **MSVC C mode.** The C sources avoid C23 features that MSVC 19.52 lacks in
  C mode (`nullptr`, `constexpr`, C atomics, `[[nodiscard]]` placement). C23
  language mode is still requested and verified with this compiler; full C23
  conformance beyond the features used is not claimed.

## Reproducing the local verification

From the repository root with the MSVC environment initialized:

```sh
cmake --preset dev-debug
cmake --build --preset dev-debug
ctest --preset dev-debug --output-on-failure
```

Repeat with `dev-release`, `dev-static`, `dev-shared-only`, and `c-only` to
reproduce the full locally verified matrix. On Windows, `ctest` uses the
runtime output directories configured by CMake so the shared library is found
without changing the global `PATH`. The package integration test installs into
a staging directory under the build tree and builds a separate consumer, so it
does not touch the machine's global install prefix.
