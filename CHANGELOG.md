# Changelog

All notable changes to CVAL are documented in this file. The project follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and Semantic
Versioning once releases are tagged.

## [1.0.0] - 2025-12-06

### Added

- C23 validation engine with a stable `cval_`/`CVAL_` C ABI, opaque
  reference-counted schemas, borrowed values, inline first errors, and
  explicit allocator support.
- Schema builders for strings, signed and unsigned integers, floating point,
  booleans, nulls, enums, arrays, objects, custom validators, and logical
  composition (`ALL_OF`, `ANY_OF`, `NOT`, `CONDITIONAL`).
- Built-in bounded ASCII format profiles: email, URL, URI, UUID, IPv4, IPv6,
  hostname, domain, slug, hex, base64, date, time, datetime, and semantic
  version.
- Optional header-only C++20 wrapper with move-only RAII types, fluent
  builders, `noexcept` validation, exception-based validation, and custom
  callable adapters. C++23 builds are covered by tests.
- CMake build system with shared and static targets, installation rules,
  `find_package(cval)` package configuration, and developer presets including
  C-only, static-only, sanitizer, and coverage configurations.
- Unit and portability tests covering values, allocators and allocation
  failures, errors, results, schema lifecycle and finalization, strings,
  numbers, scalars, logical composition, arrays, objects, formats, limits,
  memory pairing, C++ wrapper behavior, concurrency, C++23, and
  exception-disabled builds.
- Deterministic randomized property tests covering string constraints,
  numeric bounds, result determinism and error budgets, deep equality, array
  uniqueness, and error-storage allocation counts.
- Package integration test that installs to a staging prefix and builds a
  `find_package` consumer.
- C and C++ examples, reproducible micro-benchmarks, architecture and API
  references, user guides, a verification matrix, known-gaps notes, 1.0.0
  release notes, and a release checklist.
- Local GitHub Actions workflows for CI and release packaging.

### Changed

- Object exact-field violations now report either too few or too many fields
  based on the actual input count.
- Deep-copied nested object defaults and embedded-NUL string constraints free
  exact allocation sizes and are exercised under allocation failure injection.
- C API and architecture documentation now match the shipped status
  enumerations, duplicate-key object equality behavior, and logical-composition
  error isolation rules.

### Verified

- Windows with MSVC 19.52 using the `dev-debug`, `dev-release`, `dev-static`,
  `dev-shared-only`, and `c-only` presets, including the install/consumer
  package test.
- GCC, Clang, macOS, sanitizers, coverage, and the GitHub Actions workflows are
  configured but are not verified on the development machine. See
  `docs/verification.md` for the full matrix.
