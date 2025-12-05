# Release Checklist

Use this checklist when preparing a tagged CVAL release. Checked items were
completed for 1.0.0 on the development machine; unchecked items require a
different toolchain or infrastructure and were not performed locally. Do not
rewrite history or publish claims for unchecked items until they have actually
been run.

## Source and API review

- [x] Working tree contains no build artifacts or generated files; `.gitignore`
  covers `build/` and local tool output.
- [x] `LICENSE` contains the MIT license and the exact copyright line
  `Copyright (c) 2023 Muhammad Fiaz`.
- [x] Public headers compile standalone as C and as C++ (`test_headers_c`,
  `test_headers_cpp`).
- [x] Header version constants and exported version/ABI functions agree
  (`test_version`, `CVAL_ABI_VERSION` = 1).
- [x] CMake project version, `CVAL_VERSION_*` macros, package version file, and
  release notes state 1.0.0.
- [x] Enum values and error codes remain append-only; no public `cval_`/`CVAL_`
  identifiers collide with private helpers.
- [x] New behavior is covered by unit, regression, property, allocator-failure,
  portability, or integration tests as appropriate.
- [x] `CHANGELOG.md` describes additions, changes, and what was actually
  verified for the release.

## Local verification on Windows (MSVC 19.52)

Run each preset from the repository root with the MSVC environment
initialized:

```sh
cmake --preset <preset>
cmake --build --preset <preset>
ctest --preset <preset> --output-on-failure
```

- [x] `dev-debug`: 26/26 tests passed.
- [x] `dev-release`: 26/26 tests passed; shared/static libraries, examples, and
  benchmarks built.
- [x] `dev-static`: 26/26 tests passed.
- [x] `dev-shared-only`: 26/26 tests passed.
- [x] `c-only` (`CVAL_ENABLE_CPP=OFF`): 21/21 tests passed without enabling
  the C++ language.
- [x] All four bundled example executables run and exit with status 0.
- [x] `test_package_install` covers installation into a staging prefix,
  `find_package(cval 1.0 REQUIRED)` consumer configure/build, and consumer run.
- [x] Allocator-failure and memory-pairing tests pass.
- [x] C++20 wrapper, C++23 build, and exception-disabled wrapper tests pass.
- [x] Concurrency test passes for shared finalized schemas.
- [x] Deterministic property suite passes.

## Cross-platform and toolchain checks (not run locally)

- [ ] Linux GCC `dev-debug` and `dev-static`.
- [ ] Linux Clang `dev-release`.
- [ ] macOS Clang `dev-debug`.
- [ ] C-only build on a machine without any C++ compiler installed.
- [ ] `asan` preset with AddressSanitizer and UndefinedBehaviorSanitizer on
  GCC or Clang.
- [ ] `coverage` preset on GCC or Clang.
- [ ] Unix-like install layout and runtime library loading for a staged
  `find_package` consumer.
- [ ] YAML schema validation and an actual GitHub Actions run for
  `.github/workflows/ci.yml` and `.github/workflows/release.yml`.

Record the results of these checks in `docs/verification.md` before claiming
them in release notes.

## Packaging and publishing (not performed in this local repository)

- [ ] Tag the verified commit and sign the tag with the project's normal
  signing process.
- [ ] Run the release workflow on the tag and confirm archives and checksums
  are produced for every target.
- [ ] Download the produced archives, extract each into a clean directory, and
  build and run an external consumer against the extracted package.
- [ ] Verify checksums published alongside the archives.
- [ ] Confirm release notes and changelog match the tagged commit.
- [ ] Publish the release and artifacts through the project's release channel.

This repository was prepared without contacting remotes or external services;
no tag, archive, checksum, or release has been published from the local
checkout.
