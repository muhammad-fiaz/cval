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

static void test_string_length_constraints(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(schema, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_max_length(schema, 4), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_result_t result = validate_value(schema, cval_value_string("ab", 2), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    result = validate_value(schema, cval_value_string("abcd", 4), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    result = validate_value(schema, cval_value_string("a", 1), NULL);
    CHECK(!cval_result_is_valid(&result));
    CHECK_UINT(cval_result_error_count(&result), 1u);
    const cval_error_t *error = cval_result_error(&result, 0);
    CHECK_INT(error->code, CVAL_ERROR_STRING_TOO_SHORT);
    CHECK_INT(error->expected_type, CVAL_TYPE_STRING);
    CHECK_INT(error->actual_type, CVAL_TYPE_STRING);
    CHECK_STR(error->constraint, "min_length=2");
    CHECK_STR(error->message, "string is too short");
    CHECK_STR(error->path, "");
    CHECK_STR(error->field, "");
    cval_result_destroy(&result);

    result = validate_value(schema, cval_value_string("abcde", 5), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_TOO_LONG);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "max_length=4");
    cval_result_destroy(&result);

    /* Lengths are byte counts, not code points. */
    result = validate_value(schema, cval_value_string("\xC3\xA9\xC3\xA9", 4), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_result_destroy(&(cval_result_t){0});
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_length(schema, 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_string("abc", 3), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("ab", 2), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_LENGTH);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "length=3");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("abcd", 4), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_LENGTH);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_string_content_constraints(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_equals(schema, "a\0b", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_result_t result = validate_value(schema, cval_value_string("a\0b", 3), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("a", 1), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_NOT_EQUAL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "equals");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("a\0c", 3), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_NOT_EQUAL);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_equals_ignore_case(schema, "AbC", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_string("aBc", 3), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("abd", 3), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_NOT_EQUAL);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "equals_ignore_case");
    cval_result_destroy(&result);
    /* Non-ASCII bytes compare exactly. */
    result = validate_value(schema, cval_value_string("aB\xC3", 3), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_NOT_EQUAL);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_starts_with(schema, "pre", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_ends_with(schema, "suf", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_contains(schema, "mid", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_string("pre-mid-suf", 11), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("xre-mid-suf", 11), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_PREFIX);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "starts_with");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("pre-mid-xuf", 11), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_SUFFIX);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "ends_with");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("pre-xxx-suf", 11), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_SUBSTRING);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "contains");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("pr", 2), NULL);
    CHECK(cval_result_error_count(&result) >= 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_PREFIX);
    CHECK_UINT(cval_result_error_count(&result), 3u);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    /* Empty prefix, suffix, and substring are always satisfied. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_starts_with(schema, NULL, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_ends_with(schema, "", 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_contains(schema, NULL, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_string(NULL, 0), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_string_formats_and_types(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_format(schema, CVAL_FORMAT_EMAIL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_result_t result = validate_value(schema, cval_value_string("user@example.com", 16), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_string("not-an-email", 12), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_FORMAT);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "email");
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    /* Unfinalized schemas are rejected before validation starts. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    cval_value_t unfinalized_value = cval_value_string("x", 1);
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_validate(schema, &unfinalized_value, NULL, &result), CVAL_STATUS_UNFINALIZED);
    CHECK(!cval_result_is_valid(&result));
    CHECK_STATUS(cval_result_status(&result), CVAL_STATUS_UNFINALIZED);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    /* Type mismatches are reported as INVALID_TYPE. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(schema, 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_int(5), NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_STRING);
    CHECK_INT(cval_result_error(&result, 0)->actual_type, CVAL_TYPE_INT);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "type");
    CHECK_STATUS(cval_result_status(&result), CVAL_STATUS_OK);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_string_multiple_errors(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(schema, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_starts_with(schema, "pre", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_contains(schema, "xyz", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_result_t result = validate_value(schema, cval_value_string("ab", 2), NULL);
    CHECK_UINT(cval_result_error_count(&result), 3u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_TOO_SHORT);
    CHECK_INT(cval_result_error(&result, 1)->code, CVAL_ERROR_STRING_PREFIX);
    CHECK_INT(cval_result_error(&result, 2)->code, CVAL_ERROR_STRING_SUBSTRING);
    cval_result_destroy(&result);

    cval_validation_options_t options = cval_validation_options_default();
    options.error_mode = CVAL_ERROR_MODE_FIRST;
    result = validate_value(schema, cval_value_string("ab", 2), &options);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_TOO_SHORT);
    cval_result_destroy(&result);

    cval_schema_destroy(schema);
}

int main(void) {
    RUN_TEST(test_string_length_constraints);
    RUN_TEST(test_string_content_constraints);
    RUN_TEST(test_string_formats_and_types);
    RUN_TEST(test_string_multiple_errors);
    return TEST_SUMMARY();
}
