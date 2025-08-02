# CVAL C API Reference

All public declarations live under `include/cval/` and are included by the
umbrella header:

```c
#include <cval/cval.h>
```

Public identifiers use the `cval_` prefix and public macros use `CVAL_`.
Enumerations are ABI-stable and append-only.

## Status and version

| Function | Purpose |
| --- | --- |
| `cval_status_string(status)` | Static human-readable status text (for example `"ok"` or `"out of memory"`). |
| `cval_version()`, `cval_version_major/minor/patch()` | Library version. |
| `cval_abi_version()` | Compiled ABI version (`CVAL_ABI_VERSION`). |

`cval_status_t` values: `OK`, `VALIDATION_FAILED`, `INVALID_ARGUMENT`,
`OUT_OF_MEMORY`, `UNSUPPORTED`, `UNFINALIZED`, `INVALID_SCHEMA`,
`LIMIT_EXCEEDED`, `INTERNAL`, `ABI_MISMATCH`, and `INVALID_STATE`.
`VALIDATION_FAILED` is reserved for custom validator callbacks; validation
itself reports invalid values through result errors while returning `OK`.

## Values (`types.h`)

```c
cval_value_t v = cval_value_string("abc", 3);
cval_value_t n = cval_value_int(-1);
cval_value_t u = cval_value_uint(1u);
cval_value_t f = cval_value_float(1.5);
cval_value_t b = cval_value_bool(true);
cval_value_t z = cval_value_null();
```

Constructors: `cval_value_null`, `cval_value_bool`, `cval_value_int`,
`cval_value_uint`, `cval_value_float`, `cval_value_string`,
`cval_value_array`, `cval_value_object`. String views use
`cval_string_view`, `cval_string_view_cstr`, or `CVAL_STRING_VIEW`.
Object fields use `cval_field_make`.

- `cval_type_name(type)` returns `"none"`, `"null"`, `"boolean"`, `"int"`,
  `"uint"`, `"float"`, `"string"`, `"array"`, `"object"`, or `"unknown"`.
- `cval_value_equals(lhs, rhs)` performs deep equality. Object equality is
  order-independent and compares field names as byte views; objects containing
  duplicate keys are never equal to anything, including themselves. `NaN` never
  equals anything, while `-0.0` equals `0.0`. `NULL` equals only `NULL`.
- Values are borrowed views. The caller owns all referenced storage and must
  keep it alive and unmodified during validation.

## Allocator (`allocator.h`)

```c
typedef struct cval_allocator {
    void *user_data;
    void *(*alloc)(void *user_data, size_t size, size_t alignment);
    void (*free)(void *user_data, void *ptr, size_t size, size_t alignment);
} cval_allocator_t;
```

- `cval_allocator_default()` returns the process default allocator.
- `cval_allocator_is_valid(allocator)` returns true for `NULL` or an allocator
  with both callbacks non-NULL.
- Allocation and free calls are always paired with the same size and alignment.
  A custom allocator must return memory aligned to the requested alignment and
  must tolerate `free(NULL, ...)`.

## Errors (`error.h`)

`cval_error_t` is a flat, copyable value with inline buffers sized by
`CVAL_ERROR_*_CAPACITY` and fields: `struct_size`, `code`, `message`, `path`,
`field`, `constraint`, `has_index`, `index`, `expected_type`, `actual_type`.

- `cval_error_init(error)` resets the structure.
- `cval_error_set_code`, `cval_error_set_message`, `cval_error_set_messagef`,
  and `cval_error_set_constraint` write bounded, NUL-terminated text.
- `cval_error_code_string(code)` maps codes to stable lowercase names.
- `cval_error_message/path/field(error)` return safe strings (`""` for NULL).
- `cval_error_format(error, buffer, capacity)` formats
  `[code] path: message` (omitting empty path/message) and returns the required
  length excluding NUL, truncating safely.

## Results (`result.h`)

```c
cval_result_t result;
cval_result_init(&result, NULL);       /* NULL selects the default allocator */
cval_validate(schema, &value, NULL, &result);
if (!cval_result_is_valid(&result)) { /* inspect errors */ }
cval_result_destroy(&result);
```

- `cval_result_init` initializes storage. `cval_result_reset` clears errors
  while retaining allocated capacity. `cval_result_destroy` releases storage.
- `cval_result_is_valid` is true when status is `OK` and no error is recorded.
- `cval_result_status`, `cval_result_set_status`, `cval_result_error_count`,
  `cval_result_error(result, index)`, and `cval_result_truncated` inspect state.
- `cval_result_add_error` stores the first error inline, grows an array for
  additional errors, and returns `LIMIT_EXCEEDED` when `result->max_errors` is
  reached (setting `CVAL_RESULT_FLAG_TRUNCATED`).
- `cval_result_move(dst, src)` moves storage between results.
- `cval_result_format(result, buffer, capacity)` formats all errors separated
  by newlines and returns the required length.

## Schemas (`schema.h`)

### Lifecycle and metadata

- `cval_schema_create(type, allocator, &schema)` creates a schema. Use
  `cval_schema_create_enum(base_type, allocator, &schema)` for enums.
- `cval_schema_destroy` releases one reference. `cval_schema_retain` adds one.
- `cval_schema_finalize` validates the definition, finalizes children, and
  freezes the graph. Validation requires a finalized schema.
- `cval_schema_is_finalized`, `cval_schema_get_type`,
  `cval_schema_expected_type`.
- `cval_schema_set_name`, `cval_schema_set_description`,
  `cval_schema_set_user_tag` and matching getters.

### String schemas

`cval_schema_string_min_length`, `cval_schema_string_max_length`,
`cval_schema_string_length`, `cval_schema_string_equals`,
`cval_schema_string_equals_ignore_case`, `cval_schema_string_starts_with`,
`cval_schema_string_ends_with`, `cval_schema_string_contains`, and
`cval_schema_string_format`. Lengths are byte counts. Case-insensitive
comparison is ASCII-only.

### Numeric schemas

- Signed: `cval_schema_int_min`, `_max`, `_exclusive_min`, `_exclusive_max`,
  `_range`, `_equals`, `_not_equals`, `_positive`, `_negative`, `_non_zero`,
  `_multiple_of`.
- Unsigned: `cval_schema_uint_min`, `_max`, `_exclusive_min`, `_exclusive_max`,
  `_range`, `_equals`, `_not_equals`, `_positive`, `_non_zero`,
  `_multiple_of`.
- Floating point: `cval_schema_float_min`, `_max`, `_exclusive_min`,
  `_exclusive_max`, `_range`, `_equals(expected, tolerance)`, `_positive`,
  `_negative`, `_non_zero`, `_finite`, `_allow_nan`.

NaN is allowed by default. `allow_nan(false)` rejects NaN explicitly. Ordered
range constraints also report NaN when NaN is allowed. Non-finite bounds are
rejected by builder functions.

### Boolean, null, and enum schemas

- `cval_schema_boolean_equals(schema, expected)`.
- `CVAL_SCHEMA_NULL` accepts only null values.
- `cval_schema_enum_add_string`, `cval_schema_enum_add_int`,
  `cval_schema_enum_add_uint`. Duplicate enum values are rejected.

### Array schemas

- `cval_schema_array_min_items`, `cval_schema_array_max_items`,
  `cval_schema_array_length`.
- `cval_schema_array_set_items(schema, item_schema)` is required before
  finalization and retains the item schema.
- `cval_schema_array_unique(schema, enabled)` uses deep equality.

### Object schemas

- `cval_schema_object_add_field(schema, name, field_schema, required, default)`
  retains the field schema and deep-copies the optional default value. Required
  fields cannot have defaults.
- `cval_schema_object_min_fields`, `cval_schema_object_max_fields`,
  `cval_schema_object_field_count`.
- `cval_schema_object_unknown_fields(policy)` with
  `CVAL_UNKNOWN_FIELD_REJECT` (default) or `CVAL_UNKNOWN_FIELD_ALLOW`.
- `cval_schema_object_duplicate_fields(policy)` with
  `CVAL_DUPLICATE_FIELD_REJECT` (default), `CVAL_DUPLICATE_FIELD_FIRST`, or
  `CVAL_DUPLICATE_FIELD_LAST`.
- Absent optional fields with defaults are validated against the default value;
  input objects are never mutated.

### Custom validators

`cval_schema_add_custom_validator(schema, callback, user_data, destroy_fn)`
registers a callback. `destroy_fn` releases `user_data` when the owning schema
is destroyed. Callbacks receive a borrowed value, a context with `root`,
`parent`, `path`, `depth`, and a pre-populated error. Return `OK` for valid,
`VALIDATION_FAILED` for invalid, or any other status to abort validation.

### Logical composition

- `cval_schema_all_of_add(schema, branch)` requires all branches to pass.
- `cval_schema_any_of_add(schema, branch)` requires at least one branch.
- `cval_schema_not_set(schema, inner)` requires the inner schema to fail.
- `cval_schema_conditional_set_if/then/else` select a branch based on the
  condition. `then` is required at finalization; `else` is optional.

Builder functions retain attached child schemas and reject cycles.

## Formats (`format.h`)

`cval_format_is_valid(format, data, length)` and `cval_format_name(format)`.
Formats are bounded, byte-oriented ASCII profiles:

`EMAIL`, `URL`, `URI`, `UUID`, `IPV4`, `IPV6`, `HOSTNAME`, `DOMAIN`, `SLUG`,
`HEX`, `BASE64`, `DATE`, `TIME`, `DATETIME`, and `SEMVER`.

They are practical validators, not full RFC/ISO implementations.

## Validation (`validator.h`)

```c
cval_validation_options_t options = cval_validation_options_default();
options.error_mode = CVAL_ERROR_MODE_ALL;
options.max_errors = 16;
options.max_depth = 64;
cval_status_t status = cval_validate(schema, &value, &options, &result);
```

- `CVAL_ERROR_MODE_FIRST` stops after the first error; `ALL` collects up to
  `max_errors`. `max_errors = 0` selects `CVAL_DEFAULT_MAX_ERRORS`; `SIZE_MAX`
  is unlimited.
- `max_depth = 0` selects `CVAL_DEFAULT_MAX_DEPTH`; values above
  `CVAL_MAX_DEPTH_LIMIT` are rejected. Exceeding the limit records
  `CVAL_ERROR_MAX_DEPTH`.
- `reserved` must be zero and `struct_size` must match.
- Returns `OK` whenever validation completes, even when the value is invalid.
  Inspect `cval_result_is_valid` and the collected errors.
- Returns `UNFINALIZED` for unfinalized schemas, `INVALID_ARGUMENT` for bad
  arguments or malformed values, and propagates allocation failures and custom
  validator operational statuses.
