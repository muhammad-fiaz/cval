/*
 * CVAL C example: registering custom validator callbacks.
 */

#include <cval/cval.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct range_state {
    int64_t minimum;
    int64_t maximum;
} range_state_t;

static cval_status_t validate_range(const cval_value_t *value,
                                    const cval_validation_context_t *context, cval_error_t *error) {
    const range_state_t *state = (const range_state_t *) context->user_data;
    if (value->type != CVAL_TYPE_INT) {
        cval_error_set_message(error, "expected an integer");
        return CVAL_STATUS_VALIDATION_FAILED;
    }
    if (value->as.integer < state->minimum || value->as.integer > state->maximum) {
        char message[CVAL_ERROR_MESSAGE_CAPACITY];
        (void) snprintf(message, sizeof(message), "value %lld is outside [%lld, %lld]",
                        (long long) value->as.integer, (long long) state->minimum,
                        (long long) state->maximum);
        cval_error_set_message(error, message);
        cval_error_set_constraint(error, "even-range");
        return CVAL_STATUS_VALIDATION_FAILED;
    }
    if (value->as.integer % 2 != 0) {
        cval_error_set_message(error, "value must be even");
        cval_error_set_constraint(error, "even");
        return CVAL_STATUS_VALIDATION_FAILED;
    }
    return CVAL_STATUS_OK;
}

static void destroy_range_state(void *user_data) {
    free(user_data);
}

int main(void) {
    range_state_t *state = (range_state_t *) malloc(sizeof(*state));
    if (state == NULL) {
        return 1;
    }
    state->minimum = 0;
    state->maximum = 100;

    cval_schema_t *even_range = NULL;
    cval_schema_t *schema = NULL;
    if (cval_schema_create(CVAL_SCHEMA_CUSTOM, NULL, &even_range) != CVAL_STATUS_OK ||
        cval_schema_add_custom_validator(even_range, validate_range, state, destroy_range_state) !=
            CVAL_STATUS_OK ||
        cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &schema) != CVAL_STATUS_OK ||
        cval_schema_array_set_items(schema, even_range) != CVAL_STATUS_OK ||
        cval_schema_array_unique(schema, true) != CVAL_STATUS_OK ||
        cval_schema_finalize(schema) != CVAL_STATUS_OK) {
        cval_schema_destroy(schema);
        cval_schema_destroy(even_range);
        return 1;
    }

    cval_result_t result;
    if (cval_result_init(&result, NULL) != CVAL_STATUS_OK) {
        cval_schema_destroy(schema);
        cval_schema_destroy(even_range);
        return 1;
    }

    cval_value_t items[4] = {cval_value_int(2), cval_value_int(3), cval_value_int(102),
                             cval_value_int(2)};
    cval_value_t array = cval_value_array(items, 4);
    cval_status_t status = cval_validate(schema, &array, NULL, &result);
    if (status != CVAL_STATUS_OK) {
        fprintf(stderr, "validation failed operationally: %s\n", cval_status_string(status));
    } else {
        printf("array validation: %s\n",
               cval_result_is_valid(&result) ? "valid" : "invalid");
        size_t count = cval_result_error_count(&result);
        for (size_t i = 0; i < count; ++i) {
            const cval_error_t *error = cval_result_error(&result, i);
            char line[512];
            (void) cval_error_format(error, line, sizeof(line));
            printf("  %s\n", line);
        }
    }

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    cval_schema_destroy(even_range);
    return status == CVAL_STATUS_OK ? 0 : 1;
}
