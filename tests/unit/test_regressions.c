#include <cval/cval.h>

#include "test_harness.h"

#include <math.h>
#include <string.h>

static void test_object_exact_field_count_codes(void) {
    cval_schema_t *object = NULL;
    cval_schema_t *a = NULL;
    cval_schema_t *b = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &object), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &b), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(object, "a", a, false, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(object, "b", b, false, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_field_count(object, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_unknown_fields(object, CVAL_UNKNOWN_FIELD_ALLOW),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(object), CVAL_STATUS_OK);
    cval_schema_destroy(a);
    cval_schema_destroy(b);

    cval_value_t av = cval_value_int(1);
    cval_value_t bv = cval_value_int(2);
    cval_value_t cv = cval_value_int(3);
    cval_field_t both[2] = {
        cval_field_make(cval_string_view_cstr("a"), &av),
        cval_field_make(cval_string_view_cstr("b"), &bv),
    };
    cval_value_t exact = cval_value_object(both, 2);
    cval_field_t one_field[1] = {
        cval_field_make(cval_string_view_cstr("a"), &av),
    };
    cval_value_t too_few = cval_value_object(one_field, 1);
    cval_field_t three_fields[3] = {
        cval_field_make(cval_string_view_cstr("a"), &av),
        cval_field_make(cval_string_view_cstr("b"), &bv),
        cval_field_make(cval_string_view_cstr("c"), &cv),
    };
    cval_value_t too_many = cval_value_object(three_fields, 3);

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);

    CHECK_STATUS(cval_validate(object, &exact, NULL, &result), CVAL_STATUS_OK);
    CHECK(cval_result_is_valid(&result));

    CHECK_STATUS(cval_validate(object, &too_few, NULL, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_OBJECT_TOO_FEW_FIELDS);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "field_count=2");
    CHECK_STR(cval_result_error(&result, 0)->path, "");

    CHECK_STATUS(cval_validate(object, &too_many, NULL, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_OBJECT_TOO_MANY_FIELDS);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "field_count=2");

    cval_result_destroy(&result);
    cval_schema_destroy(object);
}

static void test_embedded_nul_string_constraints(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_equals(schema, "a\0b", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_equals_ignore_case(schema, "A\0B", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_starts_with(schema, "a\0", 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_ends_with(schema, "\0b", 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_contains(schema, "\0", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(schema, 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_max_length(schema, 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);

    cval_value_t good = cval_value_string("a\0b", 3);
    CHECK_STATUS(cval_validate(schema, &good, NULL, &result), CVAL_STATUS_OK);
    CHECK(cval_result_is_valid(&result));

    /* Wrong byte after the embedded NUL must be rejected by equals. */
    cval_value_t wrong_tail = cval_value_string("a\0c", 3);
    CHECK_STATUS(cval_validate(schema, &wrong_tail, NULL, &result), CVAL_STATUS_OK);
    /* equals, equals_ignore_case, and ends_with all reject the wrong tail. */
    CHECK_UINT(cval_result_error_count(&result), 3u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_NOT_EQUAL);

    /* Truncated at the embedded NUL: byte lengths still apply. */
    cval_value_t truncated = cval_value_string("a", 1);
    CHECK_STATUS(cval_validate(schema, &truncated, NULL, &result), CVAL_STATUS_OK);
    CHECK(!cval_result_is_valid(&result));

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_float_equals_builder_guards(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_equals(schema, NAN, 0.0), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_float_equals(schema, 1.0, NAN), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_float_equals(schema, 1.0, INFINITY), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_float_equals(schema, 1.0, -0.1), CVAL_STATUS_INVALID_ARGUMENT);
    /* Failed builder calls must not leave partial equals state behind. */
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_value_t one = cval_value_float(1.0);
    cval_value_t other = cval_value_float(100.0);
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_validate(schema, &other, NULL, &result), CVAL_STATUS_OK);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    (void) one;
    cval_schema_destroy(schema);

    /* Infinite expected value with positive tolerance is a valid schema that
       matches no finite value. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_equals(schema, INFINITY, 1.0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    cval_value_t finite = cval_value_float(1.0e300);
    CHECK_STATUS(cval_validate(schema, &finite, NULL, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_FLOAT_NOT_EQUAL);
    cval_value_t infinite = cval_value_float(INFINITY);
    CHECK_STATUS(cval_validate(schema, &infinite, NULL, &result), CVAL_STATUS_OK);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_FLOAT_NOT_EQUAL);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    /* A finite schema with a non-finite expected value fails finalization. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_finite(schema, true), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_equals(schema, INFINITY, 0.0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);
}

static void test_object_errors_follow_schema_order(void) {
    cval_schema_t *object = NULL;
    cval_schema_t *first = NULL;
    cval_schema_t *second = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &object), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &first), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &second), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(first, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(second, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(object, "first", first, true, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(object, "second", second, true, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(object), CVAL_STATUS_OK);
    cval_schema_destroy(first);
    cval_schema_destroy(second);

    cval_value_t short_one = cval_value_string("x", 1);
    /* Provide the input fields in reverse of schema declaration order. */
    cval_field_t fields[2] = {
        cval_field_make(cval_string_view_cstr("second"), &short_one),
        cval_field_make(cval_string_view_cstr("first"), &short_one),
    };
    cval_value_t value = cval_value_object(fields, 2);

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_validate(object, &value, NULL, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 2u);
    CHECK_STR(cval_result_error(&result, 0)->path, "first");
    CHECK_STR(cval_result_error(&result, 1)->path, "second");

    cval_result_destroy(&result);
    cval_schema_destroy(object);
}

int main(void) {
    RUN_TEST(test_object_exact_field_count_codes);
    RUN_TEST(test_embedded_nul_string_constraints);
    RUN_TEST(test_float_equals_builder_guards);
    RUN_TEST(test_object_errors_follow_schema_order);
    return TEST_SUMMARY();
}
