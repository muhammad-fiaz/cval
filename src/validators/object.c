#include <cval/schema.h>

#include "internal/schema_internal.h"
#include "internal/util.h"

#include <stdio.h>
#include <string.h>

static cval_status_t emit_object_error(cval_validation_state_t *state, cval_error_code_t code,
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

static const cval_object_field_t *find_schema_field(const cval_schema_t *schema, const char *name,
                                                    size_t name_length) {
    for (size_t i = 0; i < schema->as.object.count; ++i) {
        const cval_object_field_t *field = &schema->as.object.fields[i];
        if (field->name_length == name_length && memcmp(field->name, name, name_length) == 0) {
            return field;
        }
    }
    return NULL;
}

static const cval_value_t *find_input_value(const cval_schema_t *schema,
                                            const cval_value_t *object, const char *name,
                                            size_t name_length) {
    const cval_value_t *found = NULL;
    const cval_field_t *fields = object->as.object.fields;
    for (size_t i = 0; i < object->as.object.count; ++i) {
        if (cval__bytes_equal(fields[i].name.data, fields[i].name.length, name, name_length)) {
            found = fields[i].value;
            if (schema->as.object.duplicate_policy != CVAL_DUPLICATE_FIELD_LAST) {
                break;
            }
        }
    }
    return found;
}

cval_status_t cval__validate_object(cval_validation_state_t *state, const cval_schema_t *schema,
                                    const cval_value_t *value) {
    const size_t count = value->as.object.count;
    const cval_field_t *fields = value->as.object.fields;
    char constraint[CVAL_ERROR_CONSTRAINT_CAPACITY];
    cval_status_t status = CVAL_STATUS_OK;

    if (schema->as.object.has_min && count < schema->as.object.min_fields) {
        (void) snprintf(constraint, sizeof(constraint), "min_fields=%zu",
                        schema->as.object.min_fields);
        status = emit_object_error(state, CVAL_ERROR_OBJECT_TOO_FEW_FIELDS, CVAL_TYPE_OBJECT,
                                   CVAL_TYPE_OBJECT, "object has too few fields", constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.object.has_max && count > schema->as.object.max_fields) {
        (void) snprintf(constraint, sizeof(constraint), "max_fields=%zu",
                        schema->as.object.max_fields);
        status = emit_object_error(state, CVAL_ERROR_OBJECT_TOO_MANY_FIELDS, CVAL_TYPE_OBJECT,
                                   CVAL_TYPE_OBJECT, "object has too many fields", constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.object.has_exact && count != schema->as.object.exact_fields) {
        (void) snprintf(constraint, sizeof(constraint), "field_count=%zu",
                        schema->as.object.exact_fields);
        bool too_few = count < schema->as.object.exact_fields;
        status = emit_object_error(state,
                                   too_few ? CVAL_ERROR_OBJECT_TOO_FEW_FIELDS
                                           : CVAL_ERROR_OBJECT_TOO_MANY_FIELDS,
                                   CVAL_TYPE_OBJECT, CVAL_TYPE_OBJECT,
                                   "object field count does not match the required count",
                                   constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }

    /* Duplicate names are checked before field validation. */
    if (schema->as.object.duplicate_policy == CVAL_DUPLICATE_FIELD_REJECT) {
        for (size_t i = 0; i < count; ++i) {
            bool duplicate = false;
            for (size_t j = 0; j < i; ++j) {
                if (cval__bytes_equal(fields[i].name.data, fields[i].name.length,
                                      fields[j].name.data, fields[j].name.length)) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) {
                continue;
            }
            const cval_object_field_t *declared = find_schema_field(
                schema, fields[i].name.data, fields[i].name.length);
            cval_type_t expected = declared != NULL ? cval_schema_expected_type(declared->schema)
                                                    : CVAL_TYPE_NONE;
            cval_path_mark_t mark;
            cval__state_mark(state, &mark);
            cval__state_push_field(state, fields[i].name.data, fields[i].name.length);
            status = emit_object_error(state, CVAL_ERROR_DUPLICATE_FIELD, expected,
                                       fields[i].value->type, "field appears more than once",
                                       "duplicate_field");
            cval__state_restore(state, &mark);
            if (status != CVAL_STATUS_OK || state->stop) {
                return status;
            }
        }
    }

    if (schema->as.object.unknown_policy == CVAL_UNKNOWN_FIELD_REJECT) {
        for (size_t i = 0; i < count; ++i) {
            const cval_field_t *input = &fields[i];
            if (find_schema_field(schema, input->name.data, input->name.length) != NULL) {
                continue;
            }
            cval_path_mark_t mark;
            cval__state_mark(state, &mark);
            cval__state_push_field(state, input->name.data, input->name.length);
            status = emit_object_error(state, CVAL_ERROR_UNKNOWN_FIELD, CVAL_TYPE_NONE,
                                       input->value->type, "field is not declared in the schema",
                                       "unknown_field");
            cval__state_restore(state, &mark);
            if (status != CVAL_STATUS_OK || state->stop) {
                return status;
            }
        }
    }

    /* Declared fields are processed in schema order for deterministic errors. */
    for (size_t i = 0; i < schema->as.object.count; ++i) {
        const cval_object_field_t *declared = &schema->as.object.fields[i];
        const cval_value_t *field_value =
            find_input_value(schema, value, declared->name, declared->name_length);
        cval_path_mark_t mark;
        cval__state_mark(state, &mark);
        cval__state_push_field(state, declared->name, declared->name_length);

        if (field_value != NULL) {
            status = cval__validate_node(state, declared->schema, field_value, value,
                                         state->depth + 1u);
        } else if (declared->required) {
            status = emit_object_error(state, CVAL_ERROR_REQUIRED,
                                       cval_schema_expected_type(declared->schema),
                                       CVAL_TYPE_NONE, "required field is missing", "required");
        } else if (declared->has_default) {
            status = cval__validate_node(state, declared->schema,
                                         &declared->default_value.value, value,
                                         state->depth + 1u);
        }
        cval__state_restore(state, &mark);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    return CVAL_STATUS_OK;
}
