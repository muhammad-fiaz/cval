# CVAL C++ Wrapper Reference

`include/cval/cval.hpp` is an optional, header-only C++20 facade over the C
API. It adds no runtime dependency and does not change the ABI: every operation
ultimately calls the exported `cval_*` functions. C++23 works without changes.

```cpp
#include <cval/cval.hpp>
```

The wrapper requires `CVAL_ENABLE_CPP=ON` for the bundled tests and examples,
but consumers can include the header directly. Link the same `cval::cval` (or
`cval::cval_static`) target used by C consumers.

## Design

- `cval::schema` owns exactly one schema reference and is move-only.
- `cval::result` owns result error storage and is move-only.
- Builder methods return `schema&` so calls can be chained.
- `validate()` is `noexcept` and returns a `result` by value.
- `validate_or_throw()` throws `cval::validation_error` when the value is
  invalid or validation aborts operationally.
- Custom callables are stored in a `std::function` owned by the schema.

Both classes are non-copyable and movable. Moving leaves the source empty and
safe to destroy.

## Values

The C value constructors are re-exported as small helpers:

```cpp
cval_value_t n = cval::make_int(42);
cval_value_t s = cval::make_string("hello");
cval_value_t a = cval::make_array(items, count);
cval_value_t o = cval::make_object(fields, count);
```

Values remain borrowed views. Keep strings, arrays, and object storage alive
for the duration of validation, exactly as with the C API. `make_string`
accepts `std::string_view`, so the view must outlive the value.

## Schema construction

```cpp
cval::schema name(CVAL_SCHEMA_STRING);
name.string_min_length(1).string_max_length(64);

cval::schema age(CVAL_SCHEMA_INT);
age.int_range(0, 150);

cval::schema person(CVAL_SCHEMA_OBJECT);
person.object_add_field("name", name, true)
      .object_add_field("age", age, false)
      .finalize();
```

Builder families mirror the C API:

| Family | Methods |
| --- | --- |
| metadata | `set_name`, `set_description`, `set_user_tag`, `name`, `description`, `user_tag` |
| string | `string_min_length`, `string_max_length`, `string_length`, `string_equals`, `string_equals_ignore_case`, `string_starts_with`, `string_ends_with`, `string_contains`, `string_format` |
| signed integer | `int_min`, `int_max`, `int_exclusive_min`, `int_exclusive_max`, `int_range`, `int_equals`, `int_not_equals`, `int_positive`, `int_negative`, `int_non_zero`, `int_multiple_of` |
| unsigned integer | `uint_min`, `uint_max`, `uint_exclusive_min`, `uint_exclusive_max`, `uint_range`, `uint_equals`, `uint_not_equals`, `uint_positive`, `uint_non_zero`, `uint_multiple_of` |
| floating point | `float_min`, `float_max`, `float_exclusive_min`, `float_exclusive_max`, `float_range`, `float_equals`, `float_positive`, `float_negative`, `float_non_zero`, `float_finite`, `float_allow_nan` |
| boolean/enum | `boolean_equals`, `enum_add_string`, `enum_add_int`, `enum_add_uint` |
| array | `array_min_items`, `array_max_items`, `array_length`, `array_set_items`, `array_unique` |
| object | `object_add_field`, `object_min_fields`, `object_max_fields`, `object_field_count`, `object_unknown_fields`, `object_duplicate_fields` |
| logical | `all_of_add`, `any_of_add`, `not_set`, `conditional_set_if`, `conditional_set_then`, `conditional_set_else` |
| lifecycle | `finalize`, `finalized`, `type`, `expected_type`, `native` |

`cval::schema::enumeration(CVAL_TYPE_STRING)` creates an enum schema.
`cval::schema::custom(callable)` creates a custom schema and registers the
callable in one step. Call `finalize()` explicitly before validating; the
wrapper does not auto-finalize, and validating an unfinalized schema reports
`CVAL_STATUS_UNFINALIZED` through `result::status()`.

`object_add_field` takes a NUL-terminated `const char *` name, matching the C
API, so field names cannot contain embedded NUL bytes.

## Validation

```cpp
cval::result outcome = person.validate(value);
if (!outcome.valid()) {
    for (std::size_t i = 0; i < outcome.error_count(); ++i) {
        const cval_error_t *error = outcome.error(i);
        // error->code, error->path, error->message, ...
    }
    std::string text = outcome.format();
}
```

`result` exposes `valid`, `operator bool`, `status`, `error_count`, `error`,
`truncated`, `format`, `reset`, and `native`. Validation options are forwarded
unchanged:

```cpp
cval_validation_options_t options = cval_validation_options_default();
options.error_mode = CVAL_ERROR_MODE_FIRST;
cval::result first = person.validate(value, &options);
```

`validate()` never throws, including when validation aborts with an
operational status. Inspect `status()` for operational failures.

## Exceptions

`validate_or_throw()` throws `cval::validation_error`, which derives from
`std::runtime_error` and carries the failed `cval::result`:

```cpp
try {
    cval::result ok = person.validate_or_throw(value);
} catch (const cval::validation_error &error) {
    std::cerr << error.what() << '\n';
    std::cerr << error.errors().format();
}
```

Builder methods throw `std::runtime_error` on failure when exceptions are
enabled. If exceptions are disabled, the wrapper calls `std::abort()` instead;
`validate()` remains non-throwing and usable.

`cval::validation_error` stores its result through `std::shared_ptr`, so the
exception remains copyable as required by the standard library even though
`cval::result` itself is move-only.

## Custom callables

```cpp
int threshold = 10;
cval::schema even = cval::schema::custom(
    [threshold](const cval_value_t &value, const cval_validation_context_t &,
                cval_error_t &error) -> cval_status_t {
        if (value.type != CVAL_TYPE_INT || value.as.integer <= threshold) {
            cval_error_set_message(&error, "integer above threshold required");
            return CVAL_STATUS_VALIDATION_FAILED;
        }
        return CVAL_STATUS_OK;
    });
even.finalize();
```

The callable signature is checked at compile time. It must be invocable as
`cval_status_t(const cval_value_t&, const cval_validation_context_t&,
cval_error_t&)`. The callable is copied or moved into the schema and released
when the schema is destroyed. Exceptions escaping a callable are caught at the
C boundary and reported as `CVAL_STATUS_INTERNAL`.

## Thread safety

A finalized `cval::schema` is immutable and may be validated concurrently from
multiple threads. Each thread must use its own `cval::result`. Building,
finalizing, moving, retaining, and destroying a shared schema still require
external synchronization, matching the C API.
