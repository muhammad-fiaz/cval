#include <cval/validator.h>

#include "internal/memory.h"
#include "internal/schema_internal.h"
#include "internal/util.h"
#include "internal/value_internal.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/* Path tracking                                                             */
/* ------------------------------------------------------------------------- */

static void path_append(cval_validation_state_t *state, const char *text, size_t length) {
    const size_t capacity = sizeof(state->path) - 1u;
    if (state->path_length >= capacity || length == 0) {
        return;
    }
    size_t available = capacity - state->path_length;
    size_t copy = length < available ? length : available;
    memcpy(state->path + state->path_length, text, copy);
    state->path_length += copy;
    state->path[state->path_length] = '\0';
}

void cval__state_mark(const cval_validation_state_t *state, cval_path_mark_t *mark) {
    mark->path_length = state->path_length;
    mark->field_length = state->field_length;
    mark->has_index = state->has_index;
    mark->index = state->index;
    memcpy(mark->field, state->field, CVAL_ERROR_FIELD_CAPACITY);
}

void cval__state_restore(cval_validation_state_t *state, const cval_path_mark_t *mark) {
    state->path_length = mark->path_length;
    state->path[state->path_length] = '\0';
    state->field_length = mark->field_length;
    memcpy(state->field, mark->field, CVAL_ERROR_FIELD_CAPACITY);
    state->has_index = mark->has_index;
    state->index = mark->index;
}

void cval__state_push_field(cval_validation_state_t *state, const char *name, size_t length) {
    if (state->path_length > 0) {
        path_append(state, ".", 1u);
    }
    path_append(state, name, length);

    size_t copy = length < sizeof(state->field) - 1u ? length : sizeof(state->field) - 1u;
    if (copy > 0 && name != NULL) {
        memcpy(state->field, name, copy);
    }
    state->field[copy] = '\0';
    state->field_length = copy;
}

void cval__state_push_index(cval_validation_state_t *state, size_t index) {
    char digits[3u * sizeof(size_t) + 4u];
    size_t position = sizeof(digits);
    size_t value = index;
    do {
        digits[--position] = (char) ('0' + (value % 10u));
        value /= 10u;
    } while (value != 0);
    digits[--position] = '[';
    path_append(state, digits + position, sizeof(digits) - position);
    path_append(state, "]", 1u);
    state->has_index = true;
    state->index = index;
}

cval_status_t cval__state_emit(cval_validation_state_t *state, cval_error_t *error) {
    size_t path_length = state->path_length < sizeof(error->path) - 1u
                             ? state->path_length
                             : sizeof(error->path) - 1u;
    memcpy(error->path, state->path, path_length);
    error->path[path_length] = '\0';

    size_t field_length = state->field_length < sizeof(error->field) - 1u
                              ? state->field_length
                              : sizeof(error->field) - 1u;
    memcpy(error->field, state->field, field_length);
    error->field[field_length] = '\0';

    error->has_index = state->has_index ? 1u : 0u;
    error->index = state->has_index ? state->index : 0u;

    cval_status_t status = cval_result_add_error(state->result, error);
    if (status == CVAL_STATUS_LIMIT_EXCEEDED) {
        /* Collection stopped at max_errors; validation is still complete. */
        state->stop = true;
        return CVAL_STATUS_OK;
    }
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (state->options->error_mode == CVAL_ERROR_MODE_FIRST) {
        state->stop = true;
    }
    return CVAL_STATUS_OK;
}

/* ------------------------------------------------------------------------- */
/* Scalar validators without a separate module                               */
/* ------------------------------------------------------------------------- */

static cval_status_t emit_simple_error(cval_validation_state_t *state, cval_error_code_t code,
                                       cval_type_t expected_type, cval_type_t actual_type,
                                       const char *message, const char *constraint) {
    cval_error_t error;
    cval_error_init(&error);
    error.code = code;
    error.expected_type = expected_type;
    error.actual_type = actual_type;
    cval_error_set_message(&error, message);
    cval_error_set_constraint(&error, constraint);
    return cval__state_emit(state, &error);
}

static cval_status_t validate_boolean(cval_validation_state_t *state, const cval_schema_t *schema,
                                      const cval_value_t *value) {
    if (schema->as.boolean.has_expected &&
        value->as.boolean != schema->as.boolean.expected) {
        return emit_simple_error(state, CVAL_ERROR_BOOL_NOT_EQUAL, CVAL_TYPE_BOOLEAN,
                                 CVAL_TYPE_BOOLEAN, "boolean does not equal the required value",
                                 schema->as.boolean.expected ? "equals=true" : "equals=false");
    }
    return CVAL_STATUS_OK;
}

static cval_status_t validate_enum(cval_validation_state_t *state, const cval_schema_t *schema,
                                   const cval_value_t *value) {
    const cval_type_t base = schema->as.enumeration.base_type;
    bool found = false;
    for (size_t i = 0; i < schema->as.enumeration.count; ++i) {
        const cval_enum_value_t *allowed = &schema->as.enumeration.values[i];
        if (base == CVAL_TYPE_STRING &&
            cval__bytes_equal(value->as.string.data, value->as.string.length,
                              allowed->as.string.data, allowed->as.string.length)) {
            found = true;
            break;
        }
        if (base == CVAL_TYPE_INT && value->as.integer == allowed->as.integer) {
            found = true;
            break;
        }
        if (base == CVAL_TYPE_UINT && value->as.uinteger == allowed->as.uinteger) {
            found = true;
            break;
        }
    }
    if (!found) {
        return emit_simple_error(state, CVAL_ERROR_ENUM_MISMATCH, base, base,
                                 "value is not one of the allowed enum values", "enum");
    }
    return CVAL_STATUS_OK;
}

/* ------------------------------------------------------------------------- */
/* Custom validators                                                         */
/* ------------------------------------------------------------------------- */

static cval_status_t run_custom_validators(cval_validation_state_t *state,
                                           const cval_schema_t *schema, const cval_value_t *value,
                                           const cval_value_t *parent, size_t depth) {
    const cval_type_t expected = cval_schema_expected_type(schema);
    for (size_t i = 0; i < schema->custom_count; ++i) {
        const cval_custom_validator_t *validator = &schema->customs[i];
        cval_error_t error;
        cval_error_init(&error);
        error.code = CVAL_ERROR_CUSTOM;
        error.expected_type = expected;
        error.actual_type = value->type;
        cval_error_set_message(&error, "custom validation failed");

        cval_validation_context_t context;
        memset(&context, 0, sizeof(context));
        context.struct_size = sizeof(context);
        context.user_data = validator->user_data;
        context.root = state->root;
        context.parent = parent;
        context.path = state->path;
        context.depth = depth;

        cval_status_t status = validator->function(value, &context, &error);
        if (status == CVAL_STATUS_OK) {
            continue;
        }
        if (status != CVAL_STATUS_VALIDATION_FAILED) {
            return status;
        }
        if (error.code == CVAL_ERROR_NONE) {
            error.code = CVAL_ERROR_CUSTOM;
        }
        if (error.message[0] == '\0') {
            cval_error_set_message(&error, "custom validation failed");
        }
        if (error.expected_type == CVAL_TYPE_NONE) {
            error.expected_type = expected;
        }
        if (error.actual_type == CVAL_TYPE_NONE) {
            error.actual_type = value->type;
        }
        status = cval__state_emit(state, &error);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    return CVAL_STATUS_OK;
}

/* ------------------------------------------------------------------------- */
/* Logical composition                                                       */
/* ------------------------------------------------------------------------- */

static cval_status_t test_schema(cval_validation_state_t *state, const cval_schema_t *schema,
                                 const cval_value_t *value, const cval_value_t *parent,
                                 size_t depth, bool *matched) {
    *matched = false;
    cval_result_t temporary;
    cval_status_t status = cval_result_init(&temporary, &state->result->allocator);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    temporary.max_errors = 1;

    cval_validation_options_t options = *state->options;
    options.error_mode = CVAL_ERROR_MODE_FIRST;
    options.max_errors = 1;

    cval_validation_state_t temporary_state = *state;
    temporary_state.result = &temporary;
    temporary_state.options = &options;
    temporary_state.stop = false;

    status = cval__validate_node(&temporary_state, schema, value, parent, depth);
    if (status == CVAL_STATUS_OK) {
        *matched = cval_result_is_valid(&temporary);
    }
    cval_result_destroy(&temporary);
    return status;
}

static cval_status_t validate_all_of(cval_validation_state_t *state, const cval_schema_t *schema,
                                     const cval_value_t *value, const cval_value_t *parent,
                                     size_t depth) {
    for (size_t i = 0; i < schema->as.branches.count; ++i) {
        cval_status_t status = cval__validate_node(state, schema->as.branches.branches[i], value,
                                                   parent, depth + 1u);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    return CVAL_STATUS_OK;
}

static cval_status_t validate_any_of(cval_validation_state_t *state, const cval_schema_t *schema,
                                     const cval_value_t *value, const cval_value_t *parent,
                                     size_t depth) {
    for (size_t i = 0; i < schema->as.branches.count; ++i) {
        bool matched = false;
        cval_status_t status = test_schema(state, schema->as.branches.branches[i], value, parent,
                                           depth + 1u, &matched);
        if (status != CVAL_STATUS_OK) {
            return status;
        }
        if (matched) {
            return CVAL_STATUS_OK;
        }
    }
    char constraint[CVAL_ERROR_CONSTRAINT_CAPACITY];
    (void) snprintf(constraint, sizeof(constraint), "any_of=%zu", schema->as.branches.count);
    return emit_simple_error(state, CVAL_ERROR_ANY_OF, CVAL_TYPE_NONE, value->type,
                             "value does not match any allowed schema", constraint);
}

static cval_status_t validate_not(cval_validation_state_t *state, const cval_schema_t *schema,
                                  const cval_value_t *value, const cval_value_t *parent,
                                  size_t depth) {
    bool matched = false;
    cval_status_t status = test_schema(state, schema->as.inner, value, parent, depth + 1u, &matched);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (matched) {
        return emit_simple_error(state, CVAL_ERROR_NOT_MATCHED, CVAL_TYPE_NONE, value->type,
                                 "value matches the schema forbidden by NOT", "not");
    }
    return CVAL_STATUS_OK;
}

static cval_status_t validate_conditional(cval_validation_state_t *state,
                                          const cval_schema_t *schema, const cval_value_t *value,
                                          const cval_value_t *parent, size_t depth) {
    bool condition_matched = false;
    cval_status_t status = test_schema(state, schema->as.conditional.condition, value, parent,
                                       depth + 1u, &condition_matched);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    const cval_schema_t *selected = condition_matched ? schema->as.conditional.then_branch
                                                      : schema->as.conditional.else_branch;
    if (selected != NULL) {
        return cval__validate_node(state, selected, value, parent, depth + 1u);
    }
    return CVAL_STATUS_OK;
}

/* ------------------------------------------------------------------------- */
/* Dispatcher                                                                */
/* ------------------------------------------------------------------------- */

static cval_status_t validate_node_inner(cval_validation_state_t *state,
                                         const cval_schema_t *schema, const cval_value_t *value,
                                         const cval_value_t *parent, size_t depth) {
    if (state->stop) {
        return CVAL_STATUS_OK;
    }
    if (depth > state->max_depth) {
        return emit_simple_error(state, CVAL_ERROR_MAX_DEPTH, cval_schema_expected_type(schema),
                                 value->type, "maximum validation depth exceeded", "max_depth");
    }

    const size_t errors_before = state->result->error_count;

    if (schema->type == CVAL_SCHEMA_CUSTOM) {
        return run_custom_validators(state, schema, value, parent, depth);
    }
    if (schema->type == CVAL_SCHEMA_ALL_OF) {
        cval_status_t status = validate_all_of(state, schema, value, parent, depth);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
        if (state->result->error_count == errors_before) {
            return run_custom_validators(state, schema, value, parent, depth);
        }
        return CVAL_STATUS_OK;
    }
    if (schema->type == CVAL_SCHEMA_ANY_OF) {
        cval_status_t status = validate_any_of(state, schema, value, parent, depth);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
        if (state->result->error_count == errors_before) {
            return run_custom_validators(state, schema, value, parent, depth);
        }
        return CVAL_STATUS_OK;
    }
    if (schema->type == CVAL_SCHEMA_NOT) {
        cval_status_t status = validate_not(state, schema, value, parent, depth);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
        if (state->result->error_count == errors_before) {
            return run_custom_validators(state, schema, value, parent, depth);
        }
        return CVAL_STATUS_OK;
    }
    if (schema->type == CVAL_SCHEMA_CONDITIONAL) {
        cval_status_t status = validate_conditional(state, schema, value, parent, depth);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
        if (state->result->error_count == errors_before) {
            return run_custom_validators(state, schema, value, parent, depth);
        }
        return CVAL_STATUS_OK;
    }

    const cval_type_t expected = cval_schema_expected_type(schema);
    if (value->type != expected) {
        cval_status_t status = emit_simple_error(state, CVAL_ERROR_INVALID_TYPE, expected,
                                                 value->type, "value has an unexpected type",
                                                 "type");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
        return CVAL_STATUS_OK;
    }

    cval_status_t status = CVAL_STATUS_OK;
    switch (schema->type) {
        case CVAL_SCHEMA_STRING:
            status = cval__validate_string(state, schema, value);
            break;
        case CVAL_SCHEMA_INT:
            status = cval__validate_int(state, schema, value);
            break;
        case CVAL_SCHEMA_UINT:
            status = cval__validate_uint(state, schema, value);
            break;
        case CVAL_SCHEMA_FLOAT:
            status = cval__validate_float(state, schema, value);
            break;
        case CVAL_SCHEMA_BOOLEAN:
            status = validate_boolean(state, schema, value);
            break;
        case CVAL_SCHEMA_NULL:
            break;
        case CVAL_SCHEMA_ENUM:
            status = validate_enum(state, schema, value);
            break;
        case CVAL_SCHEMA_ARRAY:
            status = cval__validate_array(state, schema, value);
            break;
        case CVAL_SCHEMA_OBJECT:
            status = cval__validate_object(state, schema, value);
            break;
        default:
            return CVAL_STATUS_INTERNAL;
    }
    if (status != CVAL_STATUS_OK || state->stop) {
        return status;
    }
    if (state->result->error_count == errors_before) {
        return run_custom_validators(state, schema, value, parent, depth);
    }
    return CVAL_STATUS_OK;
}

cval_status_t cval__validate_node(cval_validation_state_t *state, const cval_schema_t *schema,
                                  const cval_value_t *value, const cval_value_t *parent,
                                  size_t depth) {
    if (state == NULL || schema == NULL || value == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    size_t previous_depth = state->depth;
    state->depth = depth;
    cval_status_t status = validate_node_inner(state, schema, value, parent, depth);
    state->depth = previous_depth;
    return status;
}

/* ------------------------------------------------------------------------- */
/* Public validation entry points                                            */
/* ------------------------------------------------------------------------- */

cval_validation_options_t cval_validation_options_default(void) {
    cval_validation_options_t options;
    memset(&options, 0, sizeof(options));
    options.struct_size = sizeof(options);
    options.error_mode = CVAL_ERROR_MODE_ALL;
    options.max_errors = 0;
    options.max_depth = 0;
    return options;
}

static cval_status_t fail_validation(cval_result_t *result, cval_status_t status) {
    if (result != NULL) {
        result->status = status;
    }
    return status;
}

cval_status_t cval_validate(const cval_schema_t *schema, const cval_value_t *value,
                            const cval_validation_options_t *options, cval_result_t *result) {
    if (result == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    cval_result_reset(result);
    if (!cval_allocator_is_valid(&result->allocator)) {
        return fail_validation(result, CVAL_STATUS_INVALID_ARGUMENT);
    }

    cval_validation_options_t normalized = cval_validation_options_default();
    if (options != NULL) {
        if (options->struct_size != sizeof(*options) ||
            (options->error_mode != CVAL_ERROR_MODE_FIRST &&
             options->error_mode != CVAL_ERROR_MODE_ALL) ||
            options->max_depth > CVAL_MAX_DEPTH_LIMIT || options->reserved[0] != 0 ||
            options->reserved[1] != 0 || options->reserved[2] != 0 || options->reserved[3] != 0) {
            return fail_validation(result, CVAL_STATUS_INVALID_ARGUMENT);
        }
        normalized = *options;
    }

    size_t max_errors = normalized.max_errors;
    if (normalized.error_mode == CVAL_ERROR_MODE_FIRST) {
        max_errors = 1;
    } else if (max_errors == 0) {
        max_errors = CVAL_DEFAULT_MAX_ERRORS;
    }
    size_t max_depth = normalized.max_depth == 0 ? CVAL_DEFAULT_MAX_DEPTH : normalized.max_depth;
    normalized.max_errors = max_errors;
    normalized.max_depth = max_depth;
    normalized.struct_size = sizeof(normalized);
    normalized.reserved[0] = 0;
    normalized.reserved[1] = 0;
    normalized.reserved[2] = 0;
    normalized.reserved[3] = 0;
    result->max_errors = max_errors;

    if (schema == NULL || value == NULL) {
        return fail_validation(result, CVAL_STATUS_INVALID_ARGUMENT);
    }
    if (!schema->finalized) {
        return fail_validation(result, CVAL_STATUS_UNFINALIZED);
    }
    cval_status_t structure_status = cval__value_check_structure(value, 0);
    if (structure_status != CVAL_STATUS_OK) {
        return fail_validation(result, CVAL_STATUS_INVALID_ARGUMENT);
    }

    cval_validation_state_t state;
    memset(&state, 0, sizeof(state));
    state.result = result;
    state.options = &normalized;
    state.root = value;
    state.max_depth = max_depth;
    state.depth = 0;

    cval_status_t status = cval__validate_node(&state, schema, value, NULL, 0);
    if (status != CVAL_STATUS_OK) {
        result->status = status;
    }
    return status;
}
