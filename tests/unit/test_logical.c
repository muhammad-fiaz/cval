#include <cval/cval.h>

#include "test_harness.h"

static cval_result_t validate_value(const cval_schema_t *schema, cval_value_t value,
                                    cval_validation_options_t *options) {
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    cval_status_t status = cval_validate(schema, &value, options, &result);
    CHECK_STATUS(status, CVAL_STATUS_OK);
    return result;
}

static cval_schema_t *make_int_min_max(int64_t minimum, int64_t maximum) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_min(schema, minimum), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_max(schema, maximum), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    return schema;
}

static void test_all_of(void) {
    cval_schema_t *positive = NULL;
    cval_schema_t *even = NULL;
    cval_schema_t *all = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &positive), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_min(positive, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(positive), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &even), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_multiple_of(even, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(even), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ALL_OF, NULL, &all), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_all_of_add(all, positive), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_all_of_add(all, even), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(all), CVAL_STATUS_OK);

    cval_result_t result = validate_value(all, cval_value_int(4), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(all, cval_value_int(3), NULL);
    CHECK_INT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INT_MULTIPLE);
    cval_result_destroy(&result);
    result = validate_value(all, cval_value_int(-3), NULL);
    CHECK_UINT(cval_result_error_count(&result), 2u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INT_TOO_SMALL);
    CHECK_INT(cval_result_error(&result, 1)->code, CVAL_ERROR_INT_MULTIPLE);
    cval_result_destroy(&result);
    result = validate_value(all, cval_value_string("x", 1), NULL);
    CHECK_UINT(cval_result_error_count(&result), 2u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    CHECK_INT(cval_result_error(&result, 1)->code, CVAL_ERROR_INVALID_TYPE);
    cval_result_destroy(&result);

    cval_schema_destroy(all);
    cval_schema_destroy(positive);
    cval_schema_destroy(even);
}

static void test_any_of(void) {
    cval_schema_t *small = make_int_min_max(0, 10);
    cval_schema_t *large = make_int_min_max(100, 200);
    cval_schema_t *any = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ANY_OF, NULL, &any), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_any_of_add(any, small), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_any_of_add(any, large), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(any), CVAL_STATUS_OK);

    cval_result_t result = validate_value(any, cval_value_int(5), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(any, cval_value_int(150), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(any, cval_value_int(50), NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    const cval_error_t *error = cval_result_error(&result, 0);
    CHECK_INT(error->code, CVAL_ERROR_ANY_OF);
    CHECK_STR(error->constraint, "any_of=2");
    CHECK_STR(error->message, "value does not match any allowed schema");
    CHECK_INT(error->expected_type, CVAL_TYPE_NONE);
    CHECK_INT(error->actual_type, CVAL_TYPE_INT);
    cval_result_destroy(&result);

    /* Errors from failed branches must not leak into the result. */
    result = validate_value(any, cval_value_string("x", 1), NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_ANY_OF);
    cval_result_destroy(&result);

    cval_schema_destroy(any);
    cval_schema_destroy(small);
    cval_schema_destroy(large);
}

static void test_not(void) {
    cval_schema_t *forbidden = NULL;
    cval_schema_t *not_schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &forbidden), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_starts_with(forbidden, "admin", 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(forbidden), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_NOT, NULL, &not_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_not_set(not_schema, forbidden), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(not_schema), CVAL_STATUS_OK);

    cval_result_t result = validate_value(not_schema, cval_value_string("user", 4), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(not_schema, cval_value_string("admin", 5), NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_NOT_MATCHED);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "not");
    cval_result_destroy(&result);
    /* Type mismatches make the inner schema fail, so NOT accepts them. */
    result = validate_value(not_schema, cval_value_int(7), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_schema_destroy(not_schema);
    cval_schema_destroy(forbidden);
}

static void test_conditional(void) {
    cval_schema_t *is_positive = NULL;
    cval_schema_t *require_even = NULL;
    cval_schema_t *require_negative = NULL;
    cval_schema_t *conditional = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &is_positive), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_min(is_positive, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(is_positive), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &require_even), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_multiple_of(require_even, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(require_even), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &require_negative), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_max(require_negative, -1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(require_negative), CVAL_STATUS_OK);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_CONDITIONAL, NULL, &conditional), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_if(conditional, is_positive), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_then(conditional, require_even), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_else(conditional, require_negative), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(conditional), CVAL_STATUS_OK);

    cval_result_t result = validate_value(conditional, cval_value_int(4), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(conditional, cval_value_int(3), NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INT_MULTIPLE);
    cval_result_destroy(&result);
    result = validate_value(conditional, cval_value_int(-4), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(conditional, cval_value_int(0), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_schema_destroy(conditional);
    cval_schema_destroy(is_positive);
    cval_schema_destroy(require_even);
    cval_schema_destroy(require_negative);

    /* Without an else branch, a failed condition accepts the value. */
    cval_schema_t *then_only = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &is_positive), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_starts_with(is_positive, "a", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(is_positive), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &require_even), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(require_even, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(require_even), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_CONDITIONAL, NULL, &then_only), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_if(then_only, is_positive), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_then(then_only, require_even), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(then_only), CVAL_STATUS_OK);
    result = validate_value(then_only, cval_value_string("abc", 3), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_TOO_SHORT);
    cval_result_destroy(&result);
    result = validate_value(then_only, cval_value_string("bcdef", 5), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    cval_schema_destroy(then_only);
    cval_schema_destroy(is_positive);
    cval_schema_destroy(require_even);
}

static void test_nested_logical_short_circuit(void) {
    cval_schema_t *a = NULL;
    cval_schema_t *b = NULL;
    cval_schema_t *nested = NULL;
    cval_schema_t *outer = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_equals(a, 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &b), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_equals(b, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(b), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ANY_OF, NULL, &nested), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_any_of_add(nested, a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_any_of_add(nested, b), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(nested), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ALL_OF, NULL, &outer), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_all_of_add(outer, nested), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(outer), CVAL_STATUS_OK);

    cval_result_t result = validate_value(outer, cval_value_int(2), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(outer, cval_value_int(3), NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_ANY_OF);
    cval_result_destroy(&result);

    cval_schema_destroy(outer);
    cval_schema_destroy(nested);
    cval_schema_destroy(a);
    cval_schema_destroy(b);
}

int main(void) {
    RUN_TEST(test_all_of);
    RUN_TEST(test_any_of);
    RUN_TEST(test_not);
    RUN_TEST(test_conditional);
    RUN_TEST(test_nested_logical_short_circuit);
    return TEST_SUMMARY();
}
