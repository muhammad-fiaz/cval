#include <cval/schema.h>

#include "internal/schema_internal.h"
#include "internal/value_internal.h"

#include <stdio.h>

static cval_status_t emit_array_error(cval_validation_state_t *state, cval_error_code_t code,
                                      const char *message, const char *constraint) {
    cval_error_t error;
    cval_error_init(&error);
    error.code = code;
    error.expected_type = CVAL_TYPE_ARRAY;
    error.actual_type = CVAL_TYPE_ARRAY;
    cval_error_set_message(&error, message);
    cval_error_set_constraint(&error, constraint);
    return cval__state_emit(state, &error);
}

cval_status_t cval__validate_array(cval_validation_state_t *state, const cval_schema_t *schema,
                                   const cval_value_t *value) {
    const size_t count = value->as.array.count;
    const cval_value_t *items = value->as.array.items;
    char constraint[CVAL_ERROR_CONSTRAINT_CAPACITY];
    cval_status_t status = CVAL_STATUS_OK;

    if (schema->as.array.has_min && count < schema->as.array.min_items) {
        (void) snprintf(constraint, sizeof(constraint), "min_items=%zu",
                        schema->as.array.min_items);
        status = emit_array_error(state, CVAL_ERROR_ARRAY_TOO_SHORT, "array has too few items",
                                  constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.array.has_max && count > schema->as.array.max_items) {
        (void) snprintf(constraint, sizeof(constraint), "max_items=%zu",
                        schema->as.array.max_items);
        status = emit_array_error(state, CVAL_ERROR_ARRAY_TOO_LONG, "array has too many items",
                                  constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.array.has_exact && count != schema->as.array.exact_items) {
        (void) snprintf(constraint, sizeof(constraint), "length=%zu",
                        schema->as.array.exact_items);
        status = emit_array_error(state, CVAL_ERROR_ARRAY_LENGTH,
                                  "array length does not match the required length", constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }

    if (schema->as.array.unique && count > 1u) {
        for (size_t i = 0; i < count; ++i) {
            bool duplicate = false;
            for (size_t j = 0; j < i; ++j) {
                if (cval__value_equals(&items[i], &items[j], 0)) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) {
                cval_path_mark_t mark;
                cval__state_mark(state, &mark);
                cval__state_push_index(state, i);
                status = emit_array_error(state, CVAL_ERROR_ARRAY_NOT_UNIQUE,
                                          "array items must be unique", "unique");
                cval__state_restore(state, &mark);
                if (status != CVAL_STATUS_OK || state->stop) {
                    return status;
                }
            }
        }
    }

    const cval_schema_t *item_schema = schema->as.array.items;
    for (size_t i = 0; i < count; ++i) {
        cval_path_mark_t mark;
        cval__state_mark(state, &mark);
        cval__state_push_index(state, i);
        status = cval__validate_node(state, item_schema, &items[i], value, state->depth + 1u);
        cval__state_restore(state, &mark);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    return CVAL_STATUS_OK;
}
