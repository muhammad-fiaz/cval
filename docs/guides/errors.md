# Error Handling and Results Guide

CVAL separates two questions: did validation run, and was the value valid?
The return status of `cval_validate()` answers the first; the caller-owned
`cval_result_t` answers the second. Keeping those channels separate lets
callers treat invalid input as ordinary data while reserving non-OK statuses
for operational problems.

## Status versus validity

`cval_validate()` returns `CVAL_STATUS_OK` whenever validation ran to
completion, even when the value is invalid and errors were recorded. Always
check both the returned status and the result:

```c
cval_result_t result;
cval_result_init(&result, NULL);

cval_status_t status = cval_validate(schema, &value, NULL, &result);
if (status != CVAL_STATUS_OK) {
    fprintf(stderr, "validation aborted: %s\n", cval_status_string(status));
} else if (!cval_result_is_valid(&result)) {
    char text[256];
    cval_result_format(&result, text, sizeof(text));
    fprintf(stderr, "invalid value:\n%s\n", text);
}

cval_result_destroy(&result);
```

`cval_result_is_valid()` is true only when the result's status is
`CVAL_STATUS_OK` and no errors are recorded.

Operational statuses that callers should expect:

| Status | Meaning |
| --- | --- |
| `CVAL_STATUS_OK` | Operation completed. Inspect the result for validation errors. |
| `CVAL_STATUS_UNFINALIZED` | The schema was not finalized before validation. |
| `CVAL_STATUS_INVALID_ARGUMENT` | A NULL argument, invalid option, invalid allocator, or malformed value was supplied. |
| `CVAL_STATUS_OUT_OF_MEMORY` | Growing the result's error array failed. |
| Any custom validator status | A callback returned a status other than `OK` or `VALIDATION_FAILED`; validation aborted. |
| `CVAL_STATUS_ABI_MISMATCH` | Reported by wrappers or embedders when ABI expectations do not match. |
| `CVAL_STATUS_INVALID_STATE` | Reported by wrappers or embedders for invalid object state. |

`CVAL_STATUS_VALIDATION_FAILED` exists so custom validator callbacks can report
an invalid value. `cval_validate()` translates that callback result into a
recorded error and still returns `OK`. `CVAL_STATUS_LIMIT_EXCEEDED` is returned
by `cval_result_add_error()` when the error limit has already been reached; it
is not the normal return value of `cval_validate()`.

On an operational failure, `cval_validate()` records the status in the result
and returns it. `cval_result_is_valid()` is then false even if no error entries
were collected. Errors collected before the failure remain accessible.

## Result lifecycle

A `cval_result_t` is plain caller-owned storage. Put it on the stack or inside
another structure; CVAL never allocates the structure itself.

1. Initialize once with `cval_result_init(&result, allocator)`. Pass `NULL` for
   the default allocator.
2. Validate any number of values into it. `cval_validate()` resets the result
   at the start of every call while retaining any allocated error-array
   capacity.
3. Destroy with `cval_result_destroy(&result)` when finished.

`cval_result_reset(&result)` clears errors, flags, and status without freeing
the error array, so a long-lived result can be reused without further
allocation once it has grown large enough. `cval_result_destroy()` frees the
dynamic array and zeroes the structure; it is safe on a NULL pointer or an
already-destroyed structure.

For storage in containers or C++ wrappers, `cval_result_move(&dst, &src)` moves
all error storage from `src` into uninitialized `dst` and leaves `src` as an
initialized, empty result that must still be destroyed. Moving into an
already-initialized destination is not supported.

## Options and error budgets

Defaults come from `cval_validation_options_default()`, and passing `NULL`
options to `cval_validate()` selects the same values:

| Option | Default | Behavior |
| --- | --- | --- |
| `error_mode` | `CVAL_ERROR_MODE_ALL` | Collect up to `max_errors`; `FIRST` stops after one error. |
| `max_errors` | `0` | `0` selects `CVAL_DEFAULT_MAX_ERRORS` (16). `SIZE_MAX` is unlimited. Ignored in `FIRST` mode. |
| `max_depth` | `0` | `0` selects `CVAL_DEFAULT_MAX_DEPTH` (64). Values above `CVAL_MAX_DEPTH_LIMIT` are rejected. |

`struct_size` must equal `sizeof(cval_validation_options_t)` and `reserved`
must be zero. Forgetting to set `struct_size` on a zero-initialized options
structure makes validation return `CVAL_STATUS_INVALID_ARGUMENT`.

When `max_errors` is reached in `ALL` mode, the error that would exceed the
budget is not stored, `CVAL_RESULT_FLAG_TRUNCATED` is set, and validation stops
early. The run still returns `CVAL_STATUS_OK`. Check
`cval_result_truncated()` when distinguishing "exactly this many errors" from
"at least this many errors":

```c
cval_validation_options_t options = cval_validation_options_default();
options.max_errors = 3;

cval_status_t status = cval_validate(schema, &value, &options, &result);
if (status == CVAL_STATUS_OK && cval_result_truncated(&result)) {
    /* More errors existed than the budget allowed. */
}
```

Error order is deterministic: string and numeric constraints report in their
defined check order, array items report by increasing index, and object
structural errors (duplicates, unknown fields) report before declared fields,
which are then processed in schema declaration order. Use
`FIRST` mode when only the earliest error matters; it avoids growing the error
array entirely.

## Error fields

Each collected error is a `cval_error_t` with inline, NUL-terminated text
buffers sized by `CVAL_ERROR_*_CAPACITY`. The accessor
`cval_result_error(&result, index)` returns a borrowed pointer valid until the
next validation, reset, destroy, or move on that result.

| Field | Meaning |
| --- | --- |
| `code` | Stable `CVAL_ERROR_*` enum value. Codes are grouped by category and append-only. |
| `expected_type`, `actual_type` | Value types involved, or `CVAL_TYPE_NONE` when not applicable. |
| `field` | Immediate object field name; empty outside an object field. |
| `path` | Dotted/indexed path from the root, for example `orders[2].quantity`; empty at the root. |
| `message` | Human-readable English description. |
| `constraint` | Short constraint description such as `min_length=3` or `type`. |
| `has_index`, `index` | Innermost array index when `has_index != 0`. |

Array item errors carry an empty `field` and set `has_index`/`index`; object
field errors carry the field name. Field names are appended verbatim to paths,
so names containing `.` or brackets can produce an ambiguous display path.
Actual application values are not copied into errors automatically, which
keeps error records bounded in size.

Error categories in `error.h`:

- Structural: `INVALID_TYPE`, `REQUIRED`, `UNKNOWN_FIELD`, `DUPLICATE_FIELD`.
- String: `STRING_TOO_SHORT`, `STRING_TOO_LONG`, `STRING_LENGTH`,
  `STRING_NOT_EQUAL`, `STRING_PREFIX`, `STRING_SUFFIX`, `STRING_SUBSTRING`,
  `STRING_FORMAT`.
- Signed and unsigned integers share the `INT_*` codes, including
  `INT_TOO_SMALL`, `INT_TOO_LARGE`, `INT_NOT_EQUAL`, `INT_MULTIPLE`, and the
  sign/zero checks.
- Floating point: `FLOAT_TOO_SMALL`, `FLOAT_TOO_LARGE`, `FLOAT_NOT_EQUAL`,
  `FLOAT_NOT_FINITE`, `FLOAT_NAN`, sign checks, and `FLOAT_ZERO`.
- Scalars: `BOOL_NOT_EQUAL`, `NULL_EXPECTED`.
- Arrays: `ARRAY_TOO_SHORT`, `ARRAY_TOO_LONG`, `ARRAY_LENGTH`,
  `ARRAY_NOT_UNIQUE`.
- Objects: `OBJECT_TOO_FEW_FIELDS`, `OBJECT_TOO_MANY_FIELDS`.
- Enumeration and composition: `ENUM_MISMATCH`, `ANY_OF`, `NOT_MATCHED`.
- Runtime: `CUSTOM`, `MAX_DEPTH`.

`cval_error_code_string(code)` returns the stable lowercase name of a code
(for example `"string_too_short"`), and `cval_error_code_string(unknown)`
returns `"unknown error"`.

## Formatting errors

`cval_error_format(error, buffer, size)` renders one error as
`[code] path: message`, omitting the path prefix when the path is empty and
omitting the message separator when the message is empty. Both
`cval_error_format()` and `cval_result_format()` return the number of
characters the complete text requires, excluding the NUL terminator, even when
the provided buffer is too small. Output is always truncated safely and
NUL-terminated when the buffer has room.

```c
size_t needed = cval_result_format(&result, NULL, 0);
char *buffer = malloc(needed + 1);
if (buffer != NULL) {
    cval_result_format(&result, buffer, needed + 1);
    fputs(buffer, stderr);
    free(buffer);
}
```

`cval_result_format()` joins collected errors with `'\n'` and formats an empty
result as an empty string. Neither formatting function allocates.

## Allocation and failure behavior

Validation of primitives and reporting of a single error never allocate for
error storage: the first error lives inline in `cval_result_t`. A dynamic
array is allocated only when a second error is about to be recorded, using the
result's allocator. `cval_result_reset()` retains that capacity for reuse.

If growing the error array fails, validation aborts with
`CVAL_STATUS_OUT_OF_MEMORY`, the result becomes invalid, and previously
collected errors remain available. Custom allocators must return memory aligned
to the requested alignment and pair every allocation with a free using the same
size and alignment.

## Custom validator failures

A custom callback receives a pre-populated error with
`code = CVAL_ERROR_CUSTOM`, `expected_type`, and `actual_type`. Returning
`CVAL_STATUS_VALIDATION_FAILED` records that error; if the callback leaves the
code as `CVAL_ERROR_NONE`, CVAL restores `CVAL_ERROR_CUSTOM`, and an empty
message is replaced with a generic message. Any other non-OK status aborts
validation and is propagated to the caller unchanged. See
[composition.md](composition.md#custom-validators) for the callback contract.

## Logical composition and error budgets

`ALL_OF` and the selected `CONDITIONAL` branch write errors directly to the
caller's result and therefore consume the caller's budget in declaration or
evaluation order. `ANY_OF`, `NOT`, and the condition of `CONDITIONAL` evaluate
in isolation with a private one-error result: failing branch errors are
discarded, and a failed `ANY_OF` or `NOT` emits a single error only. Branch
tests still count toward `max_depth`.

## C++ wrapper

`cval::result` owns a `cval_result_t` and is move-only. `schema.validate()`
never throws and returns the result; check `valid()` and `status()`. Use
`schema.validate_or_throw()` when invalid input is exceptional; it throws
`cval::validation_error` carrying the result. See
[cpp-api.md](../cpp-api.md#exceptions).

## Checklist

- Check the returned `cval_validate()` status before reading errors.
- Inspect `cval_result_is_valid()` even when the status is `OK`.
- Destroy every result and schema you own, including after operational failures.
- Use `cval_result_truncated()` when error completeness matters.
- Keep result accessors' borrowed error pointers within the result's lifetime.
