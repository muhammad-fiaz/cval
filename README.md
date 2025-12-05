# CVAL

CVAL is a lightweight, zero-dependency validation library written in C23 with a
stable C ABI and an optional header-only C++20/C++23 wrapper.

It validates plain C values against schemas built in code. Values are borrowed
views, schemas are opaque reference-counted handles, and results are
caller-owned, so CVAL fits into existing C and C++ codebases without imposing
an object model or a parser.

## Features

- **C23 core, stable C ABI.** Public identifiers use the `cval_`/`CVAL_`
  prefixes. Enumerations and error codes are append-only.
- **Zero runtime dependencies.** Only the C standard library is required; the
  C++ wrapper is a single header over the C API.
- **Explicit ownership.** Caller-owned results, refcounted opaque schemas,
  borrowed values, and explicit allocators with matched size/alignment frees.
- **Broad schema surface.** Strings, signed/unsigned integers, floating point,
  booleans, nulls, enums, arrays, objects, logical composition (`ALL_OF`,
  `ANY_OF`, `NOT`, `CONDITIONAL`), and custom callbacks.
- **Practical formats.** Email, URL, URI, UUID, IPv4, IPv6, hostname, domain,
  slug, hex, base64, date, time, datetime, and semantic version profiles.
- **Deterministic errors.** First error stored inline, additional errors grown
  on demand, stable error codes, byte-bounded messages, and path reporting.
- **Thread-safe validation.** A finalized schema is immutable and can be used
  concurrently as long as each thread uses its own result.
- **Optional C++20 wrapper.** Move-only RAII types, fluent builders,
  `noexcept` validation, exception-based validation, and callable adapters.

## Quick start

### Build and test

```sh
cmake --preset dev-release
cmake --build --preset dev-release
ctest --preset dev-release --output-on-failure
```

A C-only build needs no C++ compiler:

```sh
cmake --preset c-only
cmake --build --preset c-only
ctest --preset c-only --output-on-failure
```

See [docs/guides/building.md](docs/guides/building.md) for all presets,
options, installation, and `find_package` usage.

### C example

```c
#include <cval/cval.h>

#include <stdio.h>
#include <string.h>

int main(void) {
    cval_schema_t *schema = NULL;
    cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema);
    cval_schema_string_min_length(schema, 3);
    cval_schema_string_max_length(schema, 20);
    cval_schema_finalize(schema);

    cval_value_t value = cval_value_string("hello", strlen("hello"));
    cval_result_t result;
    cval_result_init(&result, NULL);

    cval_status_t status = cval_validate(schema, &value, NULL, &result);
    if (status == CVAL_STATUS_OK && cval_result_is_valid(&result)) {
        puts("valid");
    } else if (status == CVAL_STATUS_OK) {
        const cval_error_t *error = cval_result_error(&result, 0);
        printf("%s: %s\n", error->path, error->message);
    } else {
        fprintf(stderr, "validation aborted: %s\n", cval_status_string(status));
    }

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    return status == CVAL_STATUS_OK ? 0 : 1;
}
```

### C++ example

```cpp
#include <cval/cval.hpp>

#include <iostream>

int main() {
    cval::schema name(CVAL_SCHEMA_STRING);
    name.string_min_length(1).string_max_length(64);

    cval::schema person(CVAL_SCHEMA_OBJECT);
    person.object_add_field("name", name, true).finalize();

    cval_value_t name_value = cval::make_string("Ada");
    cval_field_t fields[1] = {
        cval_field_make(cval_string_view_cstr("name"), &name_value),
    };
    cval_value_t value = cval::make_object(fields, 1);

    cval::result result = person.validate(value);
    std::cout << (result.valid() ? "valid" : "invalid") << '\n';
}
```

## Validation model

`cval_validate` separates operational status from value validity:

- `CVAL_STATUS_OK` means validation completed. Inspect
  `cval_result_is_valid` and the collected errors.
- `CVAL_STATUS_UNFINALIZED` means the schema was not finalized.
- `CVAL_STATUS_INVALID_ARGUMENT` means an argument, option, or value was
  malformed.
- `CVAL_STATUS_OUT_OF_MEMORY` and custom validator statuses abort the run.

Defaults: `CVAL_ERROR_MODE_ALL`, up to `CVAL_DEFAULT_MAX_ERRORS` (16) errors
with `max_errors = 0`, and `CVAL_DEFAULT_MAX_DEPTH` (64) levels with
`max_depth = 0`. Use `SIZE_MAX` for unlimited error collection.

String lengths are always byte counts. Case-insensitive comparisons are
ASCII-only. Built-in formats are bounded, practical ASCII profiles rather than
full RFC or ISO implementations.

## Documentation

- [Getting started](docs/getting-started.md)
- [Architecture](docs/architecture.md)
- [C API reference](docs/c-api.md)
- [C++ wrapper reference](docs/cpp-api.md)
- [Error handling and results](docs/guides/errors.md)
- [Schema composition and custom validators](docs/guides/composition.md)
- [Building, installing, and integrating](docs/guides/building.md)
- [Verification matrix and known gaps](docs/verification.md)
- [1.0.0 release notes](docs/release-notes-1.0.0.md) and
  [release checklist](docs/release-checklist.md)

## Examples and benchmarks

Runnable examples live in `examples/`:

- `examples/c/basic_validation.c` - primitive schema lifecycle and reporting
- `examples/c/object_schema.c` - nested objects, arrays, enums, and defaults
- `examples/c/custom_validator.c` - callback registration and ownership
- `examples/cpp/person_example.cpp` - C++ wrapper, exceptions, custom callable

`benchmarks/` contains small `clock()`-based micro-benchmarks enabled by the
`dev-release` preset. See [benchmarks/README.md](benchmarks/README.md) for how
to run them and what they do and do not measure.

## Project layout

```
include/cval/       Public C headers and the optional cval.hpp wrapper
src/core/           Status, values, errors, results, validation dispatcher
src/schema/         Opaque schema lifecycle, builders, finalization
src/validators/     String, numeric, array, and object validation
src/formats/        Built-in byte-oriented format profiles
src/memory/         Default allocator and allocator validation
tests/              Unit, portability, C++ wrapper, concurrency, and package tests
examples/           C and C++ example programs
benchmarks/         Micro-benchmarks
docs/               Architecture, references, and guides
```

## Verification

The repository is developed and verified locally on Windows with MSVC 19.52
using the `dev-debug`, `dev-release`, `dev-static`, `dev-shared-only`, and
`c-only` presets. Other compilers and platforms are targeted by the build
configuration and CI workflows but are not verified on this machine. See
[docs/verification.md](docs/verification.md) for the verification matrix,
intentional limits, and configured-but-unverified targets.

## License

MIT. See [LICENSE](LICENSE).
