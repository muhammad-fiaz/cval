#include <cval/cval.h>

#include "test_harness.h"

#include <string.h>

static cval_result_t validate_value(const cval_schema_t *schema, cval_value_t value,
                                    cval_validation_options_t *options) {
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    cval_status_t status = cval_validate(schema, &value, options, &result);
    CHECK_STATUS(status, CVAL_STATUS_OK);
    return result;
}

typedef struct parity_state {
    int calls;
    bool saw_root;
    bool saw_parent;
    size_t last_depth;
    char last_path[64];
} parity_state_t;

static cval_status_t require_even(const cval_value_t *value,
                                  const cval_validation_context_t *context, cval_error_t *error) {
    parity_state_t *state = (parity_state_t *) context->user_data;
    state->calls++;
    state->saw_root = context->root != NULL;
    state->saw_parent = context->parent != NULL;
    state->last_depth = context->depth;
    (void) snprintf(state->last_path, sizeof(state->last_path), "%s", context->path);
    if (context->struct_size != sizeof(cval_validation_context_t)) {
        return CVAL_STATUS_INTERNAL;
    }
    if (value->type != CVAL_TYPE_INT) {
        error->code = CVAL_ERROR_INVALID_TYPE;
        cval_error_set_message(error, "expected an integer");
        return CVAL_STATUS_VALIDATION_FAILED;
    }
    if (value->as.integer % 2 != 0) {
        cval_error_set_message(error, "value must be even");
        cval_error_set_constraint(error, "even");
        return CVAL_STATUS_VALIDATION_FAILED;
    }
    return CVAL_STATUS_OK;
}

static cval_status_t abort_with_status(const cval_value_t *value,
                                       const cval_validation_context_t *context,
                                       cval_error_t *error) {
    (void) value;
    (void) context;
    (void) error;
    return CVAL_STATUS_LIMIT_EXCEEDED;
}

static void test_boolean_and_null(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_BOOLEAN, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_result_t result = validate_value(schema, cval_value_bool(true), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_bool(false), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(1), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_BOOLEAN);
    CHECK_INT(cval_result_error(&result, 0)->actual_type, CVAL_TYPE_INT);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_BOOLEAN, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_boolean_equals(schema, true), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_bool(true), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_bool(false), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_BOOL_NOT_EQUAL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "equals=true");
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_BOOLEAN, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_boolean_equals(schema, false), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_bool(true), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_BOOL_NOT_EQUAL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "equals=false");
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_NULL, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_null(), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_bool(false), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_NULL);
    CHECK_INT(cval_result_error(&result, 0)->actual_type, CVAL_TYPE_BOOLEAN);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_enum_values(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_string(schema, "red", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_string(schema, "a\0b", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_result_t result = validate_value(schema, cval_value_string("red", 3), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("a\0b", 3), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("blue", 4), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_ENUM_MISMATCH);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "enum");
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_STRING);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("a", 1), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_ENUM_MISMATCH);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(1), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_STRING);
    CHECK_INT(cval_result_error(&result, 0)->actual_type, CVAL_TYPE_INT);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_int(schema, -7), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_int(schema, 42), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_int(-7), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(7), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_ENUM_MISMATCH);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_uint(42), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_UINT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_uint(schema, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_uint(schema, UINT64_MAX), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_uint(UINT64_MAX), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_uint(1), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_ENUM_MISMATCH);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(0), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_custom_validator(void) {
    parity_state_t state;
    memset(&state, 0, sizeof(state));
    cval_schema_t *custom = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_CUSTOM, NULL, &custom), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_add_custom_validator(custom, require_even, &state, NULL),
                 CVAL_STATUS_OK);
    cval_schema_t *array = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &array), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(array, custom), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(array), CVAL_STATUS_OK);

    cval_value_t items[3] = {cval_value_int(2), cval_value_int(4), cval_value_int(6)};
    cval_value_t value = cval_value_array(items, 3);
    cval_result_t result = validate_value(array, value, NULL);
    CHECK(cval_result_is_valid(&result));
    CHECK_INT(state.calls, 3);
    CHECK(state.saw_root);
    CHECK(state.saw_parent);
    CHECK_UINT(state.last_depth, 1u);
    CHECK_STR(state.last_path, "[2]");
    cval_result_destroy(&result);

    cval_value_t invalid_items[3] = {cval_value_int(2), cval_value_int(3), cval_value_int(5)};
    cval_value_t invalid = cval_value_array(invalid_items, 3);
    result = validate_value(array, invalid, NULL);
    CHECK(!cval_result_is_valid(&result));
    CHECK_UINT(cval_result_error_count(&result), 2u);
    const cval_error_t *error = cval_result_error(&result, 0);
    CHECK_INT(error->code, CVAL_ERROR_CUSTOM);
    CHECK_STR(error->message, "value must be even");
    CHECK_STR(error->constraint, "even");
    CHECK_STR(error->path, "[1]");
    CHECK_STR(error->field, "");
    CHECK_INT(error->has_index, 1u);
    CHECK_UINT(error->index, 1u);
    CHECK_INT(error->expected_type, CVAL_TYPE_NONE);
    CHECK_INT(error->actual_type, CVAL_TYPE_INT);
    CHECK_STR(cval_result_error(&result, 1)->path, "[2]");
    cval_result_destroy(&result);

    /* A callback may replace the error code and message. */
    cval_value_t wrong_type = cval_value_string("x", 1);
    result = validate_value(custom, wrong_type, NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    CHECK_STR(cval_result_error(&result, 0)->message, "expected an integer");
    CHECK_STR(cval_result_error(&result, 0)->path, "");
    cval_result_destroy(&result);

    /* A non-validation status aborts the whole run. */
    cval_schema_t *abort_schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_CUSTOM, NULL, &abort_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_add_custom_validator(abort_schema, abort_with_status, NULL, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(abort_schema), CVAL_STATUS_OK);
    cval_value_t good = cval_value_int(1);
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_validate(abort_schema, &good, NULL, &result), CVAL_STATUS_LIMIT_EXCEEDED);
    CHECK_STATUS(cval_result_status(&result), CVAL_STATUS_LIMIT_EXCEEDED);
    CHECK(!cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_schema_destroy(abort_schema);
    cval_schema_destroy(array);
    cval_schema_destroy(custom);
}

int main(void) {
    RUN_TEST(test_boolean_and_null);
    RUN_TEST(test_enum_values);
    RUN_TEST(test_custom_validator);
    return TEST_SUMMARY();
}
