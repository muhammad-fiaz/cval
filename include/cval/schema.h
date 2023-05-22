#ifndef CVAL_SCHEMA_H
#define CVAL_SCHEMA_H

#include <cval/allocator.h>
#include <cval/error.h>
#include <cval/export.h>
#include <cval/format.h>
#include <cval/status.h>
#include <cval/types.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Opaque, reference-counted validation schema.
 *
 * Lifecycle:
 * 1. Create a schema with cval_schema_create() or cval_schema_create_enum().
 * 2. Configure it with the builder functions below. Builder functions copy
 *    all strings and values they need; borrowed input may be released after
 *    the call returns.
 * 3. Finalize it with cval_schema_finalize(). Finalization validates the
 *    schema definition, recursively finalizes child schemas, and freezes the
 *    entire reachable graph.
 * 4. Validate any number of values with cval_validate() (see validator.h).
 * 5. Release each owned reference with cval_schema_destroy().
 *
 * Ownership:
 * - cval_schema_create() returns one owned reference.
 * - Functions that add a child schema (array items, object fields, logical
 *   branches, NOT inner, conditional branches) retain the child and store the
 *   reference in the parent. The caller keeps its own reference and must still
 *   destroy it. Replacing a child releases the parent's previous reference.
 * - cval_schema_retain() returns the same pointer with one additional owned
 *   reference. cval_schema_destroy() releases one reference and destroys the
 *   schema when the count reaches zero.
 * - The schema graph may be shared (DAG) but cycles are rejected by builder
 *   functions with CVAL_STATUS_INVALID_ARGUMENT.
 * - user_data passed to cval_schema_add_custom_validator() is destroyed with
 *   destroy_fn when the schema is destroyed if destroy_fn is non-NULL. If
 *   destroy_fn is NULL, user_data is borrowed and must outlive every use of
 *   the schema.
 *
 * Thread safety:
 * - Building, finalizing, retaining, and destroying schemas must be
 *   synchronized by the caller when the same schema is shared between threads.
 * - After finalization, read-only operations (validation, metadata accessors,
 *   expected-type queries) are safe concurrently from multiple threads.
 * - Reference counting is atomic, so independent owned references may be
 *   released from different threads as long as no thread uses a pointer after
 *   releasing its own reference.
 */
typedef struct cval_schema cval_schema_t;

/* Schema kinds. Values are ABI-stable and append-only. */
typedef enum cval_schema_type {
    CVAL_SCHEMA_NONE = 0,
    CVAL_SCHEMA_STRING = 1,
    CVAL_SCHEMA_INT = 2,
    CVAL_SCHEMA_UINT = 3,
    CVAL_SCHEMA_FLOAT = 4,
    CVAL_SCHEMA_BOOLEAN = 5,
    CVAL_SCHEMA_NULL = 6,
    CVAL_SCHEMA_ARRAY = 7,
    CVAL_SCHEMA_OBJECT = 8,
    CVAL_SCHEMA_ENUM = 9,
    CVAL_SCHEMA_CUSTOM = 10,
    CVAL_SCHEMA_ALL_OF = 11,
    CVAL_SCHEMA_ANY_OF = 12,
    CVAL_SCHEMA_NOT = 13,
    CVAL_SCHEMA_CONDITIONAL = 14
} cval_schema_type_t;

/* Policy for input object fields that are not declared in the schema. */
typedef enum cval_unknown_field_policy {
    CVAL_UNKNOWN_FIELD_REJECT = 0, /* default: report CVAL_ERROR_UNKNOWN_FIELD */
    CVAL_UNKNOWN_FIELD_ALLOW = 1   /* ignore undeclared fields */
} cval_unknown_field_policy_t;

/* Policy for repeated field names in an input object. */
typedef enum cval_duplicate_field_policy {
    CVAL_DUPLICATE_FIELD_REJECT = 0, /* default: report CVAL_ERROR_DUPLICATE_FIELD */
    CVAL_DUPLICATE_FIELD_FIRST = 1,  /* use the first occurrence */
    CVAL_DUPLICATE_FIELD_LAST = 2    /* use the last occurrence */
} cval_duplicate_field_policy_t;

/*
 * Validation context passed to custom validator callbacks. All pointers are
 * borrowed and valid only for the duration of the callback invocation.
 *
 * user_data:  the pointer registered with cval_schema_add_custom_validator().
 * root:       the root value passed to cval_validate().
 * parent:     the immediate containing array/object value, or NULL at the root
 *             or when the value is a branch/logical child of the same value.
 * path:       current display path (empty at the root), NUL-terminated.
 * depth:      current nesting depth; the root is depth 0.
 * struct_size: sizeof(cval_validation_context_t).
 */
typedef struct cval_validation_context {
    size_t struct_size;
    void *user_data;
    const cval_value_t *root;
    const cval_value_t *parent;
    const char *path;
    size_t depth;
    uint32_t reserved[4];
} cval_validation_context_t;

/*
 * Custom validator callback.
 *
 * value and context are borrowed and valid only during the call. error points
 * to a zero-initialized cval_error_t pre-populated with expected_type,
 * actual_type, and code CVAL_ERROR_CUSTOM; the callback may modify it.
 *
 * Return values:
 * - CVAL_STATUS_OK: value is valid.
 * - CVAL_STATUS_VALIDATION_FAILED: value is invalid. CVAL records error. If the
 *   callback leaves error->code as CVAL_ERROR_NONE, CVAL_ERROR_CUSTOM is used;
 *   an empty message is replaced with a generic message.
 * - Any other status: abort validation with that operational status. An
 *   out-of-memory status from a callback is propagated to the caller.
 *
 * Callbacks must not retain value, context, or error after returning. They
 * must not throw C++ exceptions or longjmp across the C ABI. They must not
 * call builder functions on a schema that is currently being validated.
 */
typedef cval_status_t (*cval_validator_fn)(const cval_value_t *value,
                                           const cval_validation_context_t *context,
                                           cval_error_t *error);

/* Releases callback user_data when its owning schema is destroyed. */
typedef void (*cval_user_data_destroy_fn)(void *user_data);

/* ------------------------------------------------------------------------- */
/* Lifecycle and metadata                                                    */
/* ------------------------------------------------------------------------- */

/*
 * Creates a new schema of the given kind. CVAL_SCHEMA_NONE and
 * CVAL_SCHEMA_ENUM are rejected (use cval_schema_create_enum() for enums).
 *
 * allocator may be NULL to select the default allocator; otherwise it must
 * have non-NULL alloc and free callbacks. The allocator structure is copied.
 *
 * On success stores one owned reference in *out_schema and returns
 * CVAL_STATUS_OK. Returns CVAL_STATUS_INVALID_ARGUMENT for NULL out_schema, an
 * unsupported schema type, or an invalid allocator; returns
 * CVAL_STATUS_OUT_OF_MEMORY on allocation failure (in which case *out_schema
 * is set to NULL).
 */
CVAL_API cval_status_t cval_schema_create(cval_schema_type_t type,
                                          const cval_allocator_t *allocator,
                                          cval_schema_t **out_schema);

/*
 * Creates an enumeration schema whose values have base_type CVAL_TYPE_STRING,
 * CVAL_TYPE_INT, or CVAL_TYPE_UINT. Allocator and ownership rules match
 * cval_schema_create(). Add at least one allowed value before finalization.
 */
CVAL_API cval_status_t cval_schema_create_enum(cval_type_t base_type,
                                               const cval_allocator_t *allocator,
                                               cval_schema_t **out_schema);

/*
 * Releases one owned reference. Passing NULL does nothing. When the last
 * reference is released, all owned child references, strings, copied default
 * values, custom user_data, and the schema itself are released using the
 * schema's allocator.
 */
CVAL_API void cval_schema_destroy(cval_schema_t *schema);

/*
 * Adds one owned reference and returns schema. Passing NULL returns NULL.
 * The caller must eventually call cval_schema_destroy() for the new reference.
 */
CVAL_API cval_schema_t *cval_schema_retain(cval_schema_t *schema);

/*
 * Validates and freezes the schema and all schemas reachable from it. Calling
 * it on an already finalized schema returns CVAL_STATUS_OK.
 *
 * Returns CVAL_STATUS_OK on success, CVAL_STATUS_INVALID_SCHEMA when the
 * definition is incomplete or contradictory, CVAL_STATUS_LIMIT_EXCEEDED when
 * nesting exceeds CVAL_MAX_DEPTH_LIMIT, or CVAL_STATUS_OUT_OF_MEMORY. On
 * failure the schema remains mutable. Child schemas that finalized
 * successfully before a later failure remain finalized.
 *
 * Not thread-safe with concurrent mutation or finalization of the same graph.
 */
CVAL_API cval_status_t cval_schema_finalize(cval_schema_t *schema);

/* Returns true when schema is non-NULL and finalized. Thread-safe for a finalized schema. */
CVAL_API CVAL_NODISCARD bool cval_schema_is_finalized(const cval_schema_t *schema);

/* Returns the schema kind, or CVAL_SCHEMA_NONE when schema is NULL. */
CVAL_API CVAL_NODISCARD cval_schema_type_t cval_schema_get_type(const cval_schema_t *schema);

/*
 * Returns the value type accepted by this schema, or CVAL_TYPE_NONE for
 * custom and logical schemas (and for NULL schema). For an enum this is its
 * base type. Thread-safe; never allocates.
 */
CVAL_API CVAL_NODISCARD cval_type_t cval_schema_expected_type(const cval_schema_t *schema);

/*
 * Sets a copied metadata name. NULL clears the name. The setter returns
 * CVAL_STATUS_OK, CVAL_STATUS_INVALID_STATE when the schema is finalized, or
 * CVAL_STATUS_OUT_OF_MEMORY. If schema is NULL, returns
 * CVAL_STATUS_INVALID_ARGUMENT.
 */
CVAL_API cval_status_t cval_schema_set_name(cval_schema_t *schema, const char *name);

/* Sets a copied metadata description. NULL clears it. Rules match set_name(). */
CVAL_API cval_status_t cval_schema_set_description(cval_schema_t *schema, const char *description);

/* Sets an opaque application tag. Returns CVAL_STATUS_INVALID_STATE when finalized. */
CVAL_API cval_status_t cval_schema_set_user_tag(cval_schema_t *schema, uint64_t tag);

/* Returns the metadata name (borrowed), or "" when absent or schema is NULL. */
CVAL_API CVAL_NODISCARD const char *cval_schema_name(const cval_schema_t *schema);

/* Returns the metadata description (borrowed), or "" when absent or schema is NULL. */
CVAL_API CVAL_NODISCARD const char *cval_schema_description(const cval_schema_t *schema);

/* Returns the opaque user tag, or zero when absent or schema is NULL. */
CVAL_API CVAL_NODISCARD uint64_t cval_schema_user_tag(const cval_schema_t *schema);

/* ------------------------------------------------------------------------- */
/* String constraints (bytes, not code points)                               */
/* ------------------------------------------------------------------------- */

/*
 * All setters below return CVAL_STATUS_OK on success, CVAL_STATUS_INVALID_ARGUMENT
 * when schema is NULL, has the wrong kind, or an argument is invalid (such as a
 * NULL data pointer with a non-zero length or a NULL C string), and
 * CVAL_STATUS_INVALID_STATE when the schema is finalized.
 *
 * Constraint setters replace the previous value of the same constraint; they
 * do not clear other constraints. Contradictory combinations are reported by
 * cval_schema_finalize(). Lengths and string data are BYTE-based.
 */

/* Requires byte length >= min_length. */
CVAL_API cval_status_t cval_schema_string_min_length(cval_schema_t *schema, size_t min_length);
/* Requires byte length <= max_length. */
CVAL_API cval_status_t cval_schema_string_max_length(cval_schema_t *schema, size_t max_length);
/* Requires byte length == exact_length. */
CVAL_API cval_status_t cval_schema_string_length(cval_schema_t *schema, size_t exact_length);
/* Requires byte-for-byte equality with data[0..length). */
CVAL_API cval_status_t cval_schema_string_equals(cval_schema_t *schema, const char *data,
                                                 size_t length);
/* Requires ASCII case-insensitive equality; non-ASCII bytes compare exactly. */
CVAL_API cval_status_t cval_schema_string_equals_ignore_case(cval_schema_t *schema,
                                                             const char *data, size_t length);
/* Requires the string to start with data[0..length). */
CVAL_API cval_status_t cval_schema_string_starts_with(cval_schema_t *schema, const char *data,
                                                      size_t length);
/* Requires the string to end with data[0..length). */
CVAL_API cval_status_t cval_schema_string_ends_with(cval_schema_t *schema, const char *data,
                                                    size_t length);
/* Requires data[0..length) to occur as a contiguous byte substring. */
CVAL_API cval_status_t cval_schema_string_contains(cval_schema_t *schema, const char *data,
                                                   size_t length);
/* Requires cval_format_is_valid(format, ...) to be true. CVAL_FORMAT_NONE is rejected. */
CVAL_API cval_status_t cval_schema_string_format(cval_schema_t *schema, cval_format_t format);

/* ------------------------------------------------------------------------- */
/* Signed integer constraints                                                */
/* ------------------------------------------------------------------------- */

/* Inclusive lower bound: value >= min_value. */
CVAL_API cval_status_t cval_schema_int_min(cval_schema_t *schema, int64_t min_value);
/* Inclusive upper bound: value <= max_value. */
CVAL_API cval_status_t cval_schema_int_max(cval_schema_t *schema, int64_t max_value);
/* Exclusive lower bound: value > min_value. */
CVAL_API cval_status_t cval_schema_int_exclusive_min(cval_schema_t *schema, int64_t min_value);
/* Exclusive upper bound: value < max_value. */
CVAL_API cval_status_t cval_schema_int_exclusive_max(cval_schema_t *schema, int64_t max_value);
/* Sets inclusive bounds min_value <= value <= max_value. */
CVAL_API cval_status_t cval_schema_int_range(cval_schema_t *schema, int64_t min_value,
                                             int64_t max_value);
/* Requires value == expected. */
CVAL_API cval_status_t cval_schema_int_equals(cval_schema_t *schema, int64_t expected);
/* Requires value != unexpected. */
CVAL_API cval_status_t cval_schema_int_not_equals(cval_schema_t *schema, int64_t unexpected);
/* Requires value > 0. */
CVAL_API cval_status_t cval_schema_int_positive(cval_schema_t *schema);
/* Requires value < 0. */
CVAL_API cval_status_t cval_schema_int_negative(cval_schema_t *schema);
/* Requires value != 0. */
CVAL_API cval_status_t cval_schema_int_non_zero(cval_schema_t *schema);
/* Requires value % divisor == 0. divisor must be greater than zero. */
CVAL_API cval_status_t cval_schema_int_multiple_of(cval_schema_t *schema, uint64_t divisor);

/* ------------------------------------------------------------------------- */
/* Unsigned integer constraints                                              */
/* ------------------------------------------------------------------------- */

/* Inclusive lower bound: value >= min_value. */
CVAL_API cval_status_t cval_schema_uint_min(cval_schema_t *schema, uint64_t min_value);
/* Inclusive upper bound: value <= max_value. */
CVAL_API cval_status_t cval_schema_uint_max(cval_schema_t *schema, uint64_t max_value);
/* Exclusive lower bound: value > min_value. */
CVAL_API cval_status_t cval_schema_uint_exclusive_min(cval_schema_t *schema, uint64_t min_value);
/* Exclusive upper bound: value < max_value. */
CVAL_API cval_status_t cval_schema_uint_exclusive_max(cval_schema_t *schema, uint64_t max_value);
/* Sets inclusive bounds min_value <= value <= max_value. */
CVAL_API cval_status_t cval_schema_uint_range(cval_schema_t *schema, uint64_t min_value,
                                              uint64_t max_value);
/* Requires value == expected. */
CVAL_API cval_status_t cval_schema_uint_equals(cval_schema_t *schema, uint64_t expected);
/* Requires value != unexpected. */
CVAL_API cval_status_t cval_schema_uint_not_equals(cval_schema_t *schema, uint64_t unexpected);
/* Requires value > 0. */
CVAL_API cval_status_t cval_schema_uint_positive(cval_schema_t *schema);
/* Requires value != 0. */
CVAL_API cval_status_t cval_schema_uint_non_zero(cval_schema_t *schema);
/* Requires value % divisor == 0. divisor must be greater than zero. */
CVAL_API cval_status_t cval_schema_uint_multiple_of(cval_schema_t *schema, uint64_t divisor);

/* ------------------------------------------------------------------------- */
/* Floating-point constraints                                                */
/* ------------------------------------------------------------------------- */

/*
 * Floating-point semantics:
 * - By default every IEEE-754 double, including NaN and infinities, satisfies
 *   the type check. Range, equality, sign, finite, and allow_nan constraints
 *   are opt-in.
 * - Range comparisons use the IEEE comparisons; NaN fails any range or sign
 *   constraint because ordered comparisons with NaN are false.
 * - Equals uses |value - expected| <= tolerance. tolerance must be finite and
 *   >= 0. NaN never equals anything. An infinite expected value only matches
 *   itself when tolerance is zero and value is the same infinity (inf - inf is
 *   NaN, so a non-zero tolerance never matches an infinity).
 * - -0.0 and +0.0 compare equal for equality, sign, and non-zero constraints.
 */

/* Inclusive lower bound: value >= min_value. min_value must not be NaN. */
CVAL_API cval_status_t cval_schema_float_min(cval_schema_t *schema, double min_value);
/* Inclusive upper bound: value <= max_value. max_value must not be NaN. */
CVAL_API cval_status_t cval_schema_float_max(cval_schema_t *schema, double max_value);
/* Exclusive lower bound: value > min_value. min_value must not be NaN. */
CVAL_API cval_status_t cval_schema_float_exclusive_min(cval_schema_t *schema, double min_value);
/* Exclusive upper bound: value < max_value. max_value must not be NaN. */
CVAL_API cval_status_t cval_schema_float_exclusive_max(cval_schema_t *schema, double max_value);
/* Sets inclusive bounds min_value <= value <= max_value. Neither may be NaN. */
CVAL_API cval_status_t cval_schema_float_range(cval_schema_t *schema, double min_value,
                                               double max_value);
/* Requires |value - expected| <= tolerance. expected and tolerance must not be NaN; tolerance >= 0. */
CVAL_API cval_status_t cval_schema_float_equals(cval_schema_t *schema, double expected,
                                                double tolerance);
/* Requires value > 0. */
CVAL_API cval_status_t cval_schema_float_positive(cval_schema_t *schema);
/* Requires value < 0. */
CVAL_API cval_status_t cval_schema_float_negative(cval_schema_t *schema);
/* Requires value != 0. */
CVAL_API cval_status_t cval_schema_float_non_zero(cval_schema_t *schema);
/* When enabled is true, requires isfinite(value). Disabled by default. */
CVAL_API cval_status_t cval_schema_float_finite(cval_schema_t *schema, bool enabled);
/* When allow is false, rejects NaN. NaN is allowed by default. */
CVAL_API cval_status_t cval_schema_float_allow_nan(cval_schema_t *schema, bool allow);

/* ------------------------------------------------------------------------- */
/* Boolean and null schemas                                                  */
/* ------------------------------------------------------------------------- */

/* Requires the boolean value to equal expected. */
CVAL_API cval_status_t cval_schema_boolean_equals(cval_schema_t *schema, bool expected);

/* ------------------------------------------------------------------------- */
/* Enumeration constraints                                                   */
/* ------------------------------------------------------------------------- */

/*
 * Adds an allowed value to an enum schema. The value type must match the
 * enum's base type. Duplicate allowed values are rejected with
 * CVAL_STATUS_INVALID_ARGUMENT. String values are copied.
 */
CVAL_API cval_status_t cval_schema_enum_add_string(cval_schema_t *schema, const char *data,
                                                   size_t length);
CVAL_API cval_status_t cval_schema_enum_add_int(cval_schema_t *schema, int64_t value);
CVAL_API cval_status_t cval_schema_enum_add_uint(cval_schema_t *schema, uint64_t value);

/* ------------------------------------------------------------------------- */
/* Array constraints                                                         */
/* ------------------------------------------------------------------------- */

/* Requires element count >= min_items. */
CVAL_API cval_status_t cval_schema_array_min_items(cval_schema_t *schema, size_t min_items);
/* Requires element count <= max_items. */
CVAL_API cval_status_t cval_schema_array_max_items(cval_schema_t *schema, size_t max_items);
/* Requires element count == exact_items. */
CVAL_API cval_status_t cval_schema_array_length(cval_schema_t *schema, size_t exact_items);
/*
 * Sets and retains the schema used to validate every element. An array schema
 * must have an item schema before finalization. Passing child == NULL clears
 * the item schema. Returns CVAL_STATUS_INVALID_ARGUMENT if child contains
 * schema (cycle prevention).
 */
CVAL_API cval_status_t cval_schema_array_set_items(cval_schema_t *schema,
                                                   const cval_schema_t *child);
/* When enabled is true, all elements must be distinct under cval_value_equals(). */
CVAL_API cval_status_t cval_schema_array_unique(cval_schema_t *schema, bool enabled);

/* ------------------------------------------------------------------------- */
/* Object constraints                                                        */
/* ------------------------------------------------------------------------- */

/*
 * Adds a field definition. name must be a non-empty NUL-terminated C string
 * (field names cannot contain embedded NUL bytes). field_schema is retained.
 * Duplicate field names and cycles are rejected with CVAL_STATUS_INVALID_ARGUMENT.
 *
 * If default_value is non-NULL, CVAL deep-copies it. The field must be optional
 * (required == false); a required field with a default is rejected by
 * finalization. When an optional field with a default is absent from the input
 * object, CVAL validates the copied default against the field schema instead
 * of reporting a missing field. Validation never mutates the input object.
 *
 * Passing field_schema == NULL or default_value == NULL has the meaning above;
 * field_schema == NULL is rejected.
 */
CVAL_API cval_status_t cval_schema_object_add_field(cval_schema_t *schema, const char *name,
                                                    const cval_schema_t *field_schema,
                                                    bool required, const cval_value_t *default_value);
/* Requires at least min_fields input fields (counting duplicates as present). */
CVAL_API cval_status_t cval_schema_object_min_fields(cval_schema_t *schema, size_t min_fields);
/* Requires at most max_fields input fields (counting duplicates as present). */
CVAL_API cval_status_t cval_schema_object_max_fields(cval_schema_t *schema, size_t max_fields);
/* Requires exactly exact_fields input fields (counting duplicates as present). */
CVAL_API cval_status_t cval_schema_object_field_count(cval_schema_t *schema, size_t exact_fields);
/* Sets the policy for undeclared input fields. Default is REJECT. */
CVAL_API cval_status_t cval_schema_object_unknown_fields(cval_schema_t *schema,
                                                         cval_unknown_field_policy_t policy);
/* Sets the policy for duplicate input field names. Default is REJECT. */
CVAL_API cval_status_t cval_schema_object_duplicate_fields(cval_schema_t *schema,
                                                           cval_duplicate_field_policy_t policy);

/* ------------------------------------------------------------------------- */
/* Custom validators and logical composition                                 */
/* ------------------------------------------------------------------------- */

/*
 * Appends a custom validator to any schema. Validators run in registration
 * order after the schema's built-in checks succeed; for CVAL_SCHEMA_CUSTOM
 * schemas only custom validators run. A CVAL_SCHEMA_CUSTOM schema requires at
 * least one custom validator before finalization.
 *
 * user_data is passed to validator through cval_validation_context_t::user_data.
 * If destroy_fn is non-NULL, the schema owns user_data and calls destroy_fn
 * once when the schema is destroyed (including when the last reference is
 * released). If destroy_fn is NULL, user_data is borrowed. Each registration
 * owns its user_data independently; do not register the same owning pointer
 * twice unless destroy_fn can safely be called twice.
 */
CVAL_API cval_status_t cval_schema_add_custom_validator(cval_schema_t *schema,
                                                        cval_validator_fn validator,
                                                        void *user_data,
                                                        cval_user_data_destroy_fn destroy_fn);

/* Appends a retained branch to an ALL_OF schema. At least one branch is required. */
CVAL_API cval_status_t cval_schema_all_of_add(cval_schema_t *schema, const cval_schema_t *branch);
/* Appends a retained branch to an ANY_OF schema. At least one branch is required. */
CVAL_API cval_status_t cval_schema_any_of_add(cval_schema_t *schema, const cval_schema_t *branch);
/* Sets and retains the inner schema of a NOT schema. Passing inner == NULL clears it. */
CVAL_API cval_status_t cval_schema_not_set(cval_schema_t *schema, const cval_schema_t *inner);
/* Sets and retains the condition of a CONDITIONAL schema. NULL clears it. */
CVAL_API cval_status_t cval_schema_conditional_set_if(cval_schema_t *schema,
                                                      const cval_schema_t *condition);
/* Sets and retains the schema validated when the condition succeeds. NULL clears it. */
CVAL_API cval_status_t cval_schema_conditional_set_then(cval_schema_t *schema,
                                                        const cval_schema_t *branch);
/* Sets and retains the schema validated when the condition fails. NULL clears it. */
CVAL_API cval_status_t cval_schema_conditional_set_else(cval_schema_t *schema,
                                                        const cval_schema_t *branch);

#ifdef __cplusplus
}
#endif

#endif /* CVAL_SCHEMA_H */
