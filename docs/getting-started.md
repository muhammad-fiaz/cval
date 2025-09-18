# Getting Started with CVAL

CVAL validates plain C values against schemas you build in code. It does not
parse JSON or own your data: you construct a `cval_value_t` that points at
storage you already have, then ask a finalized schema whether the value is
valid.

## Requirements

- A C23 compiler for the core. C++20 or newer is only needed for the optional
  header-only wrapper.
- CMake 3.21 or newer when using the bundled build.
- No runtime dependencies beyond the C standard library.

## Build from source

```sh
cmake --preset dev-release
cmake --build --preset dev-release
ctest --preset dev-release
```

The `dev-debug` preset builds with warnings as errors and is the recommended
developer loop:

```sh
cmake --preset dev-debug
cmake --build --preset dev-debug
ctest --preset dev-debug
```

Build options:

| Option | Default | Purpose |
| --- | --- | --- |
| `CVAL_BUILD_SHARED` | `ON` | Build the shared library |
| `CVAL_BUILD_STATIC` | `ON` | Build the static library |
| `CVAL_BUILD_TESTS` | top-level only | Build the test suite |
| `CVAL_BUILD_EXAMPLES` | `OFF` | Build C and C++ examples |
| `CVAL_BUILD_BENCHMARKS` | `OFF` | Build micro-benchmarks |
| `CVAL_ENABLE_CPP` | `ON` | Build C++ tests and examples |
| `CVAL_WARNINGS_AS_ERRORS` | `OFF` | Fail on compiler warnings |
| `CVAL_ENABLE_SANITIZERS` | `OFF` | Enable ASan/UBSan where supported |
| `CVAL_ENABLE_COVERAGE` | `OFF` | Enable coverage instrumentation |

A C-only build does not require a C++ compiler:

```sh
cmake -S . -B build/c-only -DCVAL_ENABLE_CPP=OFF -DCVAL_BUILD_TESTS=ON
cmake --build build/c-only
ctest --test-dir build/c-only
```

## Add CVAL to your project

With the source tree available:

```cmake
add_subdirectory(path/to/cval)
target_link_libraries(my_app PRIVATE cval::cval)
```

When shared libraries are enabled, `cval::cval` is the shared target and
`cval::cval_static` is the static target. When shared libraries are disabled,
the static library is exported as `cval::cval` as well. Installed packages are
consumed with:

```cmake
find_package(cval 1.0 REQUIRED)
target_link_libraries(my_app PRIVATE cval::cval)
```

## First validation in C

```c
#include <cval/cval.h>

#include <stdio.h>
#include <string.h>

int main(void) {
    cval_schema_t *schema = NULL;
    if (cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema) != CVAL_STATUS_OK) {
        return 1;
    }
    cval_schema_string_min_length(schema, 3);
    cval_schema_string_max_length(schema, 20);
    cval_schema_finalize(schema);

    cval_value_t value = cval_value_string("hello", strlen("hello"));
    cval_result_t result;
    cval_result_init(&result, NULL);

    cval_status_t status = cval_validate(schema, &value, NULL, &result);
    if (status != CVAL_STATUS_OK) {
        fprintf(stderr, "validation aborted: %s\n", cval_status_string(status));
    } else if (cval_result_is_valid(&result)) {
        puts("valid");
    } else {
        for (size_t i = 0; i < cval_result_error_count(&result); ++i) {
            const cval_error_t *error = cval_result_error(&result, i);
            printf("%s: %s\n", error->path, error->message);
        }
    }

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    return status == CVAL_STATUS_OK ? 0 : 1;
}
```

Three rules cover most usage:

1. Build the schema, then call `cval_schema_finalize` before validating.
2. Builders retain attached child schemas, but values are borrowed: keep value
   storage alive and unmodified for the duration of validation.
3. Always destroy results and schemas you own.

## First validation in C++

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

The C++ wrapper handles cleanup automatically and throws from builder methods
on failure. See [cpp-api.md](cpp-api.md) for the full surface.

## Understanding results

`cval_validate` returns a status for the *operation*, not for the value:

- `CVAL_STATUS_OK` means validation completed. The value may still be invalid;
  check `cval_result_is_valid`.
- `CVAL_STATUS_UNFINALIZED` means the schema was not finalized.
- `CVAL_STATUS_INVALID_ARGUMENT` means an argument, option, or value was
  malformed.
- `CVAL_STATUS_OUT_OF_MEMORY` and custom validator statuses abort validation.

The first error is stored inline in the result. Additional errors grow a
dynamic array, which is retained across `cval_result_reset` so repeated
validation can reuse capacity.

## Next steps

- [architecture.md](architecture.md) explains ownership and the validation
  pipeline.
- [guides/errors.md](guides/errors.md) covers statuses, result reuse, error
  budgets, and formatting.
- [c-api.md](c-api.md) and [cpp-api.md](cpp-api.md) are the full references.
- `examples/` contains runnable C and C++ programs.
