#include <cval/format.h>
#include <cval/schema.h>

#include "internal/schema_internal.h"
#include "internal/util.h"

#include <stdio.h>
#include <string.h>

static cval_status_t emit_string_error(cval_validation_state_t *state, cval_error_code_t code,
                                       const char *message, const char *constraint) {
    cval_error_t error;
    cval_error_init(&error);
    error.code = code;
    error.expected_type = CVAL_TYPE_STRING;
    error.actual_type = CVAL_TYPE_STRING;
    cval_error_set_message(&error, message);
    cval_error_set_constraint(&error, constraint);
    return cval__state_emit(state, &error);
}

static bool contains_bytes(const char *haystack, size_t haystack_length, const char *needle,
                           size_t needle_length) {
    if (needle_length == 0) {
        return true;
    }
    if (needle_length > haystack_length) {
        return false;
    }
    for (size_t i = 0; i + needle_length <= haystack_length; ++i) {
        if (cval__bytes_equal(haystack + i, needle_length, needle, needle_length)) {
            return true;
        }
    }
    return false;
}

cval_status_t cval__validate_string(cval_validation_state_t *state, const cval_schema_t *schema,
                                    const cval_value_t *value) {
    const cval_string_view_t actual = value->as.string;
    const char *data = actual.data;
    const size_t length = actual.length;
    char constraint[CVAL_ERROR_CONSTRAINT_CAPACITY];
    cval_status_t status = CVAL_STATUS_OK;

    if (schema->as.string.has_min && length < schema->as.string.min_length) {
        (void) snprintf(constraint, sizeof(constraint), "min_length=%zu",
                        schema->as.string.min_length);
        status = emit_string_error(state, CVAL_ERROR_STRING_TOO_SHORT, "string is too short",
                                   constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.string.has_max && length > schema->as.string.max_length) {
        (void) snprintf(constraint, sizeof(constraint), "max_length=%zu",
                        schema->as.string.max_length);
        status = emit_string_error(state, CVAL_ERROR_STRING_TOO_LONG, "string is too long",
                                   constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.string.has_exact && length != schema->as.string.exact_length) {
        (void) snprintf(constraint, sizeof(constraint), "length=%zu",
                        schema->as.string.exact_length);
        status = emit_string_error(state, CVAL_ERROR_STRING_LENGTH,
                                   "string length does not match the required length", constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.string.has_equals &&
        !cval__bytes_equal(data, length, schema->as.string.equals,
                           schema->as.string.equals_length)) {
        status = emit_string_error(state, CVAL_ERROR_STRING_NOT_EQUAL,
                                   "string does not equal the required value", "equals");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.string.has_equals_ci &&
        (length != schema->as.string.equals_ci_length ||
         !cval__ascii_equal_ci(data, schema->as.string.equals_ci, length))) {
        status = emit_string_error(state, CVAL_ERROR_STRING_NOT_EQUAL,
                                   "string does not equal the required value ignoring ASCII case",
                                   "equals_ignore_case");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.string.has_prefix &&
        (length < schema->as.string.prefix_length ||
         !cval__bytes_equal(data, schema->as.string.prefix_length, schema->as.string.prefix,
                            schema->as.string.prefix_length))) {
        status = emit_string_error(state, CVAL_ERROR_STRING_PREFIX,
                                   "string does not start with the required prefix", "starts_with");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.string.has_suffix && schema->as.string.suffix_length > 0 &&
        (length < schema->as.string.suffix_length ||
         !cval__bytes_equal(data + (length - schema->as.string.suffix_length),
                            schema->as.string.suffix_length, schema->as.string.suffix,
                            schema->as.string.suffix_length))) {
        status = emit_string_error(state, CVAL_ERROR_STRING_SUFFIX,
                                   "string does not end with the required suffix", "ends_with");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.string.has_contains &&
        !contains_bytes(data, length, schema->as.string.contains,
                        schema->as.string.contains_length)) {
        status = emit_string_error(state, CVAL_ERROR_STRING_SUBSTRING,
                                   "string does not contain the required substring", "contains");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.string.has_format &&
        !cval_format_is_valid(schema->as.string.format, data, length)) {
        status = emit_string_error(state, CVAL_ERROR_STRING_FORMAT,
                                   "string does not match the required format",
                                   cval_format_name(schema->as.string.format));
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    return CVAL_STATUS_OK;
}
