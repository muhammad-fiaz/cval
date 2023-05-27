#include <cval/cval.h>

#include "test_harness.h"

#include <float.h>
#include <limits.h>
#include <math.h>

static cval_result_t validate_value(const cval_schema_t *schema, cval_value_t value) {
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    cval_status_t status = cval_validate(schema, &value, NULL, &result);
    CHECK_STATUS(status, CVAL_STATUS_OK);
    return result;
}

static cval_error_code_t first_error_code(cval_result_t *result) {
    const cval_error_t *error = cval_result_error(result, 0);
    CHECK(error != NULL);
    return error != NULL ? error->code : CVAL_ERROR_NONE;
}

static void test_int_bounds(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_min(schema, -5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_max(schema, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_result_t result = validate_value(schema, cval_value_int(-5));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(5));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(-6));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_TOO_SMALL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "min=-5");
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_INT);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(6));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_TOO_LARGE);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "max=5");
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_exclusive_min(schema, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_exclusive_max(schema, 10), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_int(0));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_TOO_SMALL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "exclusive_min=0");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(10));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_TOO_LARGE);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "exclusive_max=10");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(1));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(9));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_range(schema, INT64_MIN, INT64_MAX), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_int(INT64_MIN));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(INT64_MAX));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_int_predicates(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_equals(schema, 4), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_not_equals(schema, 8), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_multiple_of(schema, 4), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_positive(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_result_t result = validate_value(schema, cval_value_int(4));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(3));
    CHECK(first_error_code(&result) == CVAL_ERROR_INT_NOT_EQUAL ||
          first_error_code(&result) == CVAL_ERROR_INT_MULTIPLE);
    CHECK_UINT(cval_result_error_count(&result), 2u);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(-4));
    CHECK(cval_result_error_count(&result) >= 1u);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_negative(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_non_zero(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_int(-1));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(0));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_NOT_NEGATIVE);
    CHECK_UINT(cval_result_error_count(&result), 2u);
    CHECK_INT(cval_result_error(&result, 1)->code, CVAL_ERROR_INT_ZERO);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(1));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_NOT_NEGATIVE);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_multiple_of(schema, (uint64_t) INT64_MAX + 1u),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_int(INT64_MIN));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(0));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_int(1));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_MULTIPLE);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_uint_bounds_and_predicates(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_UINT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_range(schema, 1, 10), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_not_equals(schema, 4), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_multiple_of(schema, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_result_t result = validate_value(schema, cval_value_uint(2));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_uint(0));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_TOO_SMALL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "min=1");
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_UINT);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_uint(11));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_TOO_LARGE);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "max=10");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_uint(3));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_MULTIPLE);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_uint(4));
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_NOT_EQUAL);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_UINT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_exclusive_min(schema, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_exclusive_max(schema, UINT64_MAX), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_positive(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_non_zero(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_uint(1));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_uint(0));
    CHECK_UINT(cval_result_error_count(&result), 3u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INT_TOO_SMALL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "exclusive_min=0");
    CHECK_INT(cval_result_error(&result, 1)->code, CVAL_ERROR_INT_NOT_POSITIVE);
    CHECK_INT(cval_result_error(&result, 2)->code, CVAL_ERROR_INT_ZERO);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_uint(UINT64_MAX));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INT_TOO_LARGE);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "exclusive_max=18446744073709551615");
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_UINT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_equals(schema, UINT64_MAX), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_max(schema, UINT64_MAX), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_uint(UINT64_MAX));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_float_constraints(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_min(schema, -1.5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_max(schema, 1.5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_result_t result = validate_value(schema, cval_value_float(-1.5));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(1.5));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(-1.6));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_TOO_SMALL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "min=-1.5");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(1.6));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_TOO_LARGE);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "max=1.5");
    cval_result_destroy(&result);
    /* NaN is allowed by default but fails ordered constraints. */
    result = validate_value(schema, cval_value_float(NAN));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_NAN);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "allow_nan");
    cval_result_destroy(&result);
    /* Infinities fail range constraints. */
    result = validate_value(schema, cval_value_float(INFINITY));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_TOO_LARGE);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(-INFINITY));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_TOO_SMALL);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_exclusive_min(schema, 0.0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_exclusive_max(schema, 1.0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_float(0.0));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_TOO_SMALL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "exclusive_min=0");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(1.0));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_TOO_LARGE);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "exclusive_max=1");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(0.5));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_equals(schema, 1.0, 0.1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_float(1.05));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(1.2));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_NOT_EQUAL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "equals=1,tolerance=0.1");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(NAN));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_NAN);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_positive(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_non_zero(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_finite(schema, true), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_allow_nan(schema, false), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_float(0.0));
    CHECK_UINT(cval_result_error_count(&result), 2u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_FLOAT_NOT_POSITIVE);
    CHECK_INT(cval_result_error(&result, 1)->code, CVAL_ERROR_FLOAT_ZERO);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(-0.0));
    CHECK_UINT(cval_result_error_count(&result), 2u);
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(NAN));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_NAN);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "allow_nan=false");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(INFINITY));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_NOT_FINITE);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "finite");
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_negative(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_float(-0.5));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(0.5));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_NOT_NEGATIVE);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    /* Infinite expected values match only themselves with zero tolerance. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_equals(schema, INFINITY, 0.0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_float(INFINITY));
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_float(1.0e300));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_NOT_EQUAL);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_equals(schema, INFINITY, 1.0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_float(INFINITY));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_FLOAT_NOT_EQUAL);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_numeric_type_mismatch(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_result_t result = validate_value(schema, cval_value_uint(1));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INVALID_TYPE);
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_INT);
    CHECK_INT(cval_result_error(&result, 0)->actual_type, CVAL_TYPE_UINT);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_UINT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_int(1));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INVALID_TYPE);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_int(1));
    CHECK_INT(first_error_code(&result), CVAL_ERROR_INVALID_TYPE);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

int main(void) {
    RUN_TEST(test_int_bounds);
    RUN_TEST(test_int_predicates);
    RUN_TEST(test_uint_bounds_and_predicates);
    RUN_TEST(test_float_constraints);
    RUN_TEST(test_numeric_type_mismatch);
    return TEST_SUMMARY();
}
