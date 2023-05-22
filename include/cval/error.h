#ifndef CVAL_ERROR_H
#define CVAL_ERROR_H

#include <cval/config.h>
#include <cval/export.h>
#include <cval/types.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Machine-readable validation error codes. Values are stable and append-only
 * within the 1.x ABI; applications may switch on them and may rely on the
 * numeric values.
 */
typedef enum cval_error_code {
    CVAL_ERROR_NONE = 0,

    /* Structural errors. */
    CVAL_ERROR_INVALID_TYPE = 1,
    CVAL_ERROR_REQUIRED = 2,
    CVAL_ERROR_UNKNOWN_FIELD = 3,
    CVAL_ERROR_DUPLICATE_FIELD = 4,

    /* String constraints. */
    CVAL_ERROR_STRING_TOO_SHORT = 10,
    CVAL_ERROR_STRING_TOO_LONG = 11,
    CVAL_ERROR_STRING_LENGTH = 12,
    CVAL_ERROR_STRING_NOT_EQUAL = 13,
    CVAL_ERROR_STRING_PREFIX = 14,
    CVAL_ERROR_STRING_SUFFIX = 15,
    CVAL_ERROR_STRING_SUBSTRING = 16,
    CVAL_ERROR_STRING_FORMAT = 17,

    /* Signed and unsigned integer constraints. */
    CVAL_ERROR_INT_TOO_SMALL = 20,
    CVAL_ERROR_INT_TOO_LARGE = 21,
    CVAL_ERROR_INT_NOT_EQUAL = 22,
    CVAL_ERROR_INT_MULTIPLE = 23,
    CVAL_ERROR_INT_NOT_POSITIVE = 24,
    CVAL_ERROR_INT_NOT_NEGATIVE = 25,
    CVAL_ERROR_INT_ZERO = 26,

    /* Floating-point constraints. */
    CVAL_ERROR_FLOAT_TOO_SMALL = 30,
    CVAL_ERROR_FLOAT_TOO_LARGE = 31,
    CVAL_ERROR_FLOAT_NOT_EQUAL = 32,
    CVAL_ERROR_FLOAT_NOT_FINITE = 33,
    CVAL_ERROR_FLOAT_NAN = 34,
    CVAL_ERROR_FLOAT_NOT_POSITIVE = 35,
    CVAL_ERROR_FLOAT_NOT_NEGATIVE = 36,
    CVAL_ERROR_FLOAT_ZERO = 37,

    /* Boolean and null constraints. */
    CVAL_ERROR_BOOL_NOT_EQUAL = 40,
    CVAL_ERROR_NULL_EXPECTED = 41,

    /* Array constraints. */
    CVAL_ERROR_ARRAY_TOO_SHORT = 50,
    CVAL_ERROR_ARRAY_TOO_LONG = 51,
    CVAL_ERROR_ARRAY_LENGTH = 52,
    CVAL_ERROR_ARRAY_NOT_UNIQUE = 53,

    /* Object constraints. */
    CVAL_ERROR_OBJECT_TOO_FEW_FIELDS = 60,
    CVAL_ERROR_OBJECT_TOO_MANY_FIELDS = 61,

    /* Enumeration and logical composition. */
    CVAL_ERROR_ENUM_MISMATCH = 70,
    CVAL_ERROR_ANY_OF = 80,
    CVAL_ERROR_NOT_MATCHED = 81,

    /* Extension and runtime errors. */
    CVAL_ERROR_CUSTOM = 90,
    CVAL_ERROR_MAX_DEPTH = 91
} cval_error_code_t;

/*
 * A structured validation error. All text is stored inline in fixed-size,
 * NUL-terminated byte buffers, so a cval_error_t never owns heap memory and
 * can be copied by value. Text that does not fit is truncated safely.
 *
 * field:      immediate object field name, truncated to capacity; empty when
 *             the error is not inside an object field.
 * path:       dotted/indexed path from the root value (for example
 *             "orders[2].items[1].quantity"), truncated to capacity; empty at
 *             the root. Field names are appended verbatim, so names containing
 *             '.' or brackets may produce an ambiguous display path.
 * message:    human-readable English description, truncated to capacity.
 * constraint: short description of the violated constraint, if any.
 * expected_type / actual_type: CVAL_TYPE_NONE when not applicable.
 * has_index / index: the innermost enclosing array index, when has_index != 0.
 *
 * Actual application values are never copied into errors automatically.
 * struct_size and reserved fields are managed by CVAL.
 */
typedef struct cval_error {
    uint32_t struct_size;
    cval_error_code_t code;
    cval_type_t expected_type;
    cval_type_t actual_type;
    uint32_t has_index;
    uint32_t reserved0;
    size_t index;
    char field[CVAL_ERROR_FIELD_CAPACITY];
    char path[CVAL_ERROR_PATH_CAPACITY];
    char message[CVAL_ERROR_MESSAGE_CAPACITY];
    char constraint[CVAL_ERROR_CONSTRAINT_CAPACITY];
    uint32_t reserved[4];
} cval_error_t;

/*
 * Initializes error to an empty error with code CVAL_ERROR_NONE and zeroed
 * text. If error is NULL this function does nothing. Never allocates.
 */
CVAL_API void cval_error_init(cval_error_t *error);

/*
 * Sets the error code. If error is NULL this function does nothing.
 * Reserved fields and text are unchanged.
 */
CVAL_API void cval_error_set_code(cval_error_t *error, cval_error_code_t code);

/*
 * Copies message into error->message, truncating safely. A NULL message is
 * treated as an empty string. If error is NULL this function does nothing.
 */
CVAL_API void cval_error_set_message(cval_error_t *error, const char *message);

/*
 * Formats a message into error->message using printf-style formatting and
 * truncates safely. A NULL format is treated as an empty string. If error is
 * NULL this function does nothing. Never allocates.
 */
CVAL_API void cval_error_set_messagef(cval_error_t *error, const char *format, ...);

/*
 * Copies constraint into error->constraint, truncating safely. A NULL
 * constraint is treated as an empty string. If error is NULL this function
 * does nothing.
 */
CVAL_API void cval_error_set_constraint(cval_error_t *error, const char *constraint);

/*
 * Returns a static, human-readable English name for an error code. Unknown
 * codes return "unknown error". The returned string is owned by the library
 * and valid for the process lifetime. Thread-safe. Never allocates.
 */
CVAL_API CVAL_NODISCARD const char *cval_error_code_string(cval_error_code_t code);

/* Returns error->message, or "" when error is NULL. The pointer is borrowed. */
CVAL_API CVAL_NODISCARD const char *cval_error_message(const cval_error_t *error);

/* Returns error->path, or "" when error is NULL. The pointer is borrowed. */
CVAL_API CVAL_NODISCARD const char *cval_error_path(const cval_error_t *error);

/* Returns error->field, or "" when error is NULL. The pointer is borrowed. */
CVAL_API CVAL_NODISCARD const char *cval_error_field(const cval_error_t *error);

/*
 * Formats one error as "[code] path: message" (omitting the path prefix and
 * colon when the path is empty) into a caller-provided buffer.
 *
 * Returns the number of characters (excluding the NUL terminator) that the
 * complete formatted text requires. If buffer is non-NULL and buffer_size is
 * greater than zero, the output is truncated to buffer_size - 1 characters and
 * NUL-terminated. If buffer is NULL or buffer_size is zero, nothing is written
 * and the required length is still returned. A NULL error is treated as an
 * empty error. Never allocates.
 */
CVAL_API CVAL_NODISCARD size_t cval_error_format(const cval_error_t *error, char *buffer,
                                                 size_t buffer_size);

#ifdef __cplusplus
}
#endif

#endif /* CVAL_ERROR_H */
