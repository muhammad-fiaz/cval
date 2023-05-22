#ifndef CVAL_TYPES_H
#define CVAL_TYPES_H

#include <cval/export.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Value type identifiers. CVAL_TYPE_NONE is used where no value is present
 * (for example, an absent object field) or where a schema accepts any type.
 * Enum values are ABI-stable and append-only.
 */
typedef enum cval_type {
    CVAL_TYPE_NONE = 0,
    CVAL_TYPE_NULL = 1,
    CVAL_TYPE_BOOLEAN = 2,
    CVAL_TYPE_INT = 3,
    CVAL_TYPE_UINT = 4,
    CVAL_TYPE_FLOAT = 5,
    CVAL_TYPE_STRING = 6,
    CVAL_TYPE_ARRAY = 7,
    CVAL_TYPE_OBJECT = 8
} cval_type_t;

/*
 * Returns a static English type name ("string", "int", "none", ...).
 * The returned string is owned by the library and never allocated.
 * Thread-safe. A NULL type is not accepted; invalid enum values return "unknown".
 */
CVAL_API CVAL_NODISCARD const char *cval_type_name(cval_type_t type);

/*
 * A borrowed byte string. data is not required to be NUL-terminated and may
 * contain embedded NUL bytes. length is always a BYTE count, never a Unicode
 * code point count. When length is zero, data may be NULL.
 *
 * CVAL owns neither data nor its lifetime. The caller must keep data alive for
 * as long as a value or schema constraint that references it is in use.
 */
typedef struct cval_string_view {
    const char *data;
    size_t length;
} cval_string_view_t;

/* Constructs a borrowed string view from a pointer and a byte length. */
static inline cval_string_view_t cval_string_view(const char *data, size_t length) {
    cval_string_view_t view;
    view.data = data;
    view.length = length;
    return view;
}

/*
 * Constructs a borrowed string view from a NUL-terminated C string.
 * A NULL pointer produces an empty view. The length is computed with strlen().
 */
static inline cval_string_view_t cval_string_view_cstr(const char *cstr) {
    cval_string_view_t view;
    view.data = cstr;
    view.length = cstr != NULL ? strlen(cstr) : 0u;
    return view;
}

/* Convenience initializer for a string literal: CVAL_STRING_VIEW("abc"). */
#define CVAL_STRING_VIEW(literal) { (literal), (sizeof(literal) - 1u) }

typedef struct cval_value cval_value_t;
typedef struct cval_field cval_field_t;

/* A borrowed view of an array of values. */
typedef struct cval_array_view {
    const cval_value_t *items;
    size_t count;
} cval_array_view_t;

/* A borrowed view of an array of object fields. */
typedef struct cval_object_view {
    const cval_field_t *fields;
    size_t count;
} cval_object_view_t;

/*
 * A tagged, non-owning value. All strings, arrays, objects, and fields are
 * borrowed; the caller must keep the referenced storage alive while the value
 * is passed to CVAL. flags is reserved and must be zero.
 *
 * The union member that is active is determined by type:
 *   CVAL_TYPE_BOOLEAN -> boolean
 *   CVAL_TYPE_INT     -> integer
 *   CVAL_TYPE_UINT    -> uinteger
 *   CVAL_TYPE_FLOAT   -> floating
 *   CVAL_TYPE_STRING  -> string
 *   CVAL_TYPE_ARRAY   -> array
 *   CVAL_TYPE_OBJECT  -> object
 *   CVAL_TYPE_NONE / CVAL_TYPE_NULL -> no active member
 *
 * Integers are intentionally split into signed (int64_t) and unsigned
 * (uint64_t) types; CVAL never silently converts between them.
 */
struct cval_value {
    cval_type_t type;
    uint32_t flags;
    union {
        bool boolean;
        int64_t integer;
        uint64_t uinteger;
        double floating;
        cval_string_view_t string;
        cval_array_view_t array;
        cval_object_view_t object;
    } as;
};

/*
 * An object field. name is borrowed and may contain embedded NUL bytes.
 * value points to a borrowed cval_value_t and must not be NULL when the
 * containing object is validated.
 */
struct cval_field {
    cval_string_view_t name;
    const cval_value_t *value;
};

/* Returns a value of type CVAL_TYPE_NULL. */
static inline cval_value_t cval_value_null(void) {
    cval_value_t value;
    memset(&value, 0, sizeof(value));
    value.type = CVAL_TYPE_NULL;
    return value;
}

/* Returns a boolean value. */
static inline cval_value_t cval_value_bool(bool boolean) {
    cval_value_t value;
    memset(&value, 0, sizeof(value));
    value.type = CVAL_TYPE_BOOLEAN;
    value.as.boolean = boolean;
    return value;
}

/* Returns a signed 64-bit integer value. */
static inline cval_value_t cval_value_int(int64_t integer) {
    cval_value_t value;
    memset(&value, 0, sizeof(value));
    value.type = CVAL_TYPE_INT;
    value.as.integer = integer;
    return value;
}

/* Returns an unsigned 64-bit integer value. */
static inline cval_value_t cval_value_uint(uint64_t uinteger) {
    cval_value_t value;
    memset(&value, 0, sizeof(value));
    value.type = CVAL_TYPE_UINT;
    value.as.uinteger = uinteger;
    return value;
}

/* Returns an IEEE-754 double value. */
static inline cval_value_t cval_value_float(double floating) {
    cval_value_t value;
    memset(&value, 0, sizeof(value));
    value.type = CVAL_TYPE_FLOAT;
    value.as.floating = floating;
    return value;
}

/* Returns a borrowed string value. data may be NULL only when length is zero. */
static inline cval_value_t cval_value_string(const char *data, size_t length) {
    cval_value_t value;
    memset(&value, 0, sizeof(value));
    value.type = CVAL_TYPE_STRING;
    value.as.string = cval_string_view(data, length);
    return value;
}

/* Returns a borrowed array value. items may be NULL only when count is zero. */
static inline cval_value_t cval_value_array(const cval_value_t *items, size_t count) {
    cval_value_t value;
    memset(&value, 0, sizeof(value));
    value.type = CVAL_TYPE_ARRAY;
    value.as.array.items = items;
    value.as.array.count = count;
    return value;
}

/* Returns a borrowed object value. fields may be NULL only when count is zero. */
static inline cval_value_t cval_value_object(const cval_field_t *fields, size_t count) {
    cval_value_t value;
    memset(&value, 0, sizeof(value));
    value.type = CVAL_TYPE_OBJECT;
    value.as.object.fields = fields;
    value.as.object.count = count;
    return value;
}

/* Constructs a borrowed object field referencing value. value must not be NULL. */
static inline cval_field_t cval_field_make(cval_string_view_t name, const cval_value_t *value) {
    cval_field_t field;
    field.name = name;
    field.value = value;
    return field;
}

/*
 * Compares two values for deep equality.
 *
 * Semantics:
 * - NULL equals only NULL.
 * - Values of different types are never equal (CVAL_TYPE_NONE only equals NONE).
 * - Strings compare by byte content and length; embedded NUL bytes are compared.
 * - Floats compare with ==, so NaN is not equal to anything (including NaN) and
 *   -0.0 equals +0.0. No tolerance is applied.
 * - Arrays are equal when lengths match and elements at each index are equal.
 * - Objects are equal when they contain the same set of unique field names and
 *   each matching field value is equal. Field order is not significant.
 *   Duplicate names or NULL field values make an object unequal to any object,
 *   including another object with the same malformed layout.
 * - Integer and unsigned values are not cross-compared.
 *
 * Thread-safe; never allocates; may recurse to the depth of the values.
 */
CVAL_API CVAL_NODISCARD bool cval_value_equals(const cval_value_t *lhs, const cval_value_t *rhs);

#ifdef __cplusplus
}
#endif

#endif /* CVAL_TYPES_H */
