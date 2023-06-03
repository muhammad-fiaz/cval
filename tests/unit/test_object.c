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

static cval_value_t make_object(cval_field_t *fields, size_t count) {
    return cval_value_object(fields, count);
}

static void test_object_required_and_unknown(void) {
    cval_schema_t *name_schema = NULL;
    cval_schema_t *age_schema = NULL;
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &name_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(name_schema, 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &age_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_min(age_schema, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "name", name_schema, true, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "age", age_schema, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_value_t name = cval_value_string("Ada", 3);
    cval_field_t only_name[1] = {cval_field_make(cval_string_view_cstr("name"), &name)};
    cval_value_t object = make_object(only_name, 1);
    cval_result_t result = validate_value(schema, object, NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_value_t age = cval_value_int(36);
    cval_field_t both[2] = {cval_field_make(cval_string_view_cstr("age"), &age),
                            cval_field_make(cval_string_view_cstr("name"), &name)};
    object = make_object(both, 2);
    result = validate_value(schema, object, NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    /* Missing required field. */
    cval_field_t only_age[1] = {cval_field_make(cval_string_view_cstr("age"), &age)};
    object = make_object(only_age, 1);
    result = validate_value(schema, object, NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    const cval_error_t *error = cval_result_error(&result, 0);
    CHECK_INT(error->code, CVAL_ERROR_REQUIRED);
    CHECK_STR(error->path, "name");
    CHECK_STR(error->field, "name");
    CHECK_STR(error->constraint, "required");
    CHECK_INT(error->expected_type, CVAL_TYPE_STRING);
    CHECK_INT(error->actual_type, CVAL_TYPE_NONE);
    cval_result_destroy(&result);

    /* Empty object reports only the required field. */
    object = cval_value_object(NULL, 0);
    result = validate_value(schema, object, NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_REQUIRED);
    cval_result_destroy(&result);

    /* Unknown field is rejected by default and reported with its path. */
    cval_value_t extra_value = cval_value_bool(true);
    cval_field_t with_extra[3] = {
        cval_field_make(cval_string_view_cstr("name"), &name),
        cval_field_make(cval_string_view_cstr("extra"), &extra_value),
        cval_field_make(cval_string_view_cstr("age"), &age),
    };
    object = make_object(with_extra, 3);
    result = validate_value(schema, object, NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    error = cval_result_error(&result, 0);
    CHECK_INT(error->code, CVAL_ERROR_UNKNOWN_FIELD);
    CHECK_STR(error->path, "extra");
    CHECK_STR(error->field, "extra");
    CHECK_STR(error->constraint, "unknown_field");
    CHECK_INT(error->expected_type, CVAL_TYPE_NONE);
    CHECK_INT(error->actual_type, CVAL_TYPE_BOOLEAN);
    cval_result_destroy(&result);

    /* Wrong type for a declared field. */
    cval_value_t bad_age = cval_value_string("old", 3);
    cval_field_t wrong_type[2] = {cval_field_make(cval_string_view_cstr("name"), &name),
                                  cval_field_make(cval_string_view_cstr("age"), &bad_age)};
    object = make_object(wrong_type, 2);
    result = validate_value(schema, object, NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    error = cval_result_error(&result, 0);
    CHECK_INT(error->code, CVAL_ERROR_INVALID_TYPE);
    CHECK_STR(error->path, "age");
    CHECK_STR(error->field, "age");
    CHECK_INT(error->expected_type, CVAL_TYPE_INT);
    CHECK_INT(error->actual_type, CVAL_TYPE_STRING);
    cval_result_destroy(&result);

    /* Object schema rejects non-object values. */
    cval_value_t scalar = cval_value_int(1);
    result = validate_value(schema, scalar, NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_OBJECT);
    CHECK_INT(cval_result_error(&result, 0)->actual_type, CVAL_TYPE_INT);
    cval_result_destroy(&result);

    cval_schema_destroy(schema);
    cval_schema_destroy(age_schema);
    cval_schema_destroy(name_schema);
}

static void test_object_policies(void) {
    cval_schema_t *int_schema = NULL;
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &int_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(int_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "value", int_schema, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_unknown_fields(schema, CVAL_UNKNOWN_FIELD_ALLOW),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_value_t first = cval_value_int(1);
    cval_value_t second = cval_value_int(2);
    cval_value_t extra = cval_value_string("ignored", 7);
    cval_field_t fields[3] = {cval_field_make(cval_string_view_cstr("value"), &first),
                              cval_field_make(cval_string_view_cstr("other"), &extra),
                              cval_field_make(cval_string_view_cstr("value"), &second)};
    cval_value_t object = make_object(fields, 3);

    /* Duplicate fields are rejected by default. */
    cval_result_t result = validate_value(schema, object, NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    const cval_error_t *error = cval_result_error(&result, 0);
    CHECK_INT(error->code, CVAL_ERROR_DUPLICATE_FIELD);
    CHECK_STR(error->path, "value");
    CHECK_STR(error->field, "value");
    CHECK_STR(error->constraint, "duplicate_field");
    CHECK_INT(error->expected_type, CVAL_TYPE_INT);
    CHECK_INT(error->actual_type, CVAL_TYPE_INT);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    /* FIRST uses the first occurrence. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "value", int_schema, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_unknown_fields(schema, CVAL_UNKNOWN_FIELD_ALLOW),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_duplicate_fields(schema, CVAL_DUPLICATE_FIELD_FIRST),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, object, NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_value_t bad_first = cval_value_string("x", 1);
    cval_value_t good_second = cval_value_int(2);
    cval_field_t first_bad[2] = {cval_field_make(cval_string_view_cstr("value"), &bad_first),
                                 cval_field_make(cval_string_view_cstr("value"), &good_second)};
    object = make_object(first_bad, 2);
    result = validate_value(schema, object, NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    /* LAST uses the last occurrence. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "value", int_schema, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_duplicate_fields(schema, CVAL_DUPLICATE_FIELD_LAST),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, object, NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_field_t last_bad[2] = {cval_field_make(cval_string_view_cstr("value"), &good_second),
                                cval_field_make(cval_string_view_cstr("value"), &bad_first)};
    object = make_object(last_bad, 2);
    result = validate_value(schema, object, NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    cval_schema_destroy(int_schema);
}

static void test_object_counts_and_defaults(void) {
    cval_schema_t *int_schema = NULL;
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &int_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_min(int_schema, 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(int_schema), CVAL_STATUS_OK);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "a", int_schema, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "b", int_schema, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_min_fields(schema, 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_max_fields(schema, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_value_t a = cval_value_int(1);
    cval_value_t b = cval_value_int(2);
    cval_value_t c = cval_value_int(3);
    cval_field_t none[1] = {cval_field_make(cval_string_view_cstr("a"), &a)};
    cval_value_t empty_object = cval_value_object(NULL, 0);
    cval_result_t result = validate_value(schema, empty_object, NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_OBJECT_TOO_FEW_FIELDS);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "min_fields=1");
    cval_result_destroy(&result);

    cval_field_t three[3] = {cval_field_make(cval_string_view_cstr("a"), &a),
                             cval_field_make(cval_string_view_cstr("b"), &b),
                             cval_field_make(cval_string_view_cstr("c"), &c)};
    cval_value_t too_many = make_object(three, 3);
    result = validate_value(schema, too_many, NULL);
    CHECK(cval_result_error_count(&result) >= 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_OBJECT_TOO_MANY_FIELDS);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "max_fields=2");
    cval_result_destroy(&result);
    (void) none;
    cval_schema_destroy(schema);
    cval_schema_destroy(int_schema);

    /* Exact field count reports too few or too many depending on the input. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &int_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "a", int_schema, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_field_count(schema, 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_field_t one[1] = {cval_field_make(cval_string_view_cstr("a"), &a)};
    cval_value_t one_object = make_object(one, 1);
    result = validate_value(schema, one_object, NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_object(NULL, 0), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_OBJECT_TOO_FEW_FIELDS);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "field_count=1");
    cval_result_destroy(&result);
    cval_field_t two[2] = {cval_field_make(cval_string_view_cstr("a"), &a),
                           cval_field_make(cval_string_view_cstr("b"), &b)};
    result = validate_value(schema, make_object(two, 2), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_OBJECT_TOO_MANY_FIELDS);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "field_count=1");
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    cval_schema_destroy(int_schema);

    /* Optional field defaults are validated when the field is absent. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &int_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_min(int_schema, 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(int_schema), CVAL_STATUS_OK);
    cval_value_t good_default = cval_value_int(5);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "count", int_schema, false, &good_default),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_object(NULL, 0), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    cval_schema_destroy(schema);

    cval_value_t bad_default = cval_value_int(0);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "count", int_schema, false, &bad_default),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_object(NULL, 0), NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INT_TOO_SMALL);
    CHECK_STR(cval_result_error(&result, 0)->path, "count");
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    cval_schema_destroy(int_schema);
}

static void test_object_field_names(void) {
    cval_schema_t *int_schema = NULL;
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &int_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    char mutable_name[16] = "alpha";
    CHECK_STATUS(cval_schema_object_add_field(schema, mutable_name, int_schema, false, NULL),
                 CVAL_STATUS_OK);
    mutable_name[0] = 'X';
    CHECK_STATUS(cval_schema_object_add_field(schema, "beta", int_schema, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_value_t value = cval_value_int(1);
    cval_field_t fields[2] = {cval_field_make(cval_string_view_cstr("alpha"), &value),
                              cval_field_make(cval_string_view_cstr("beta"), &value)};
    cval_result_t result = validate_value(schema, make_object(fields, 2), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    cval_schema_destroy(int_schema);
}

int main(void) {
    RUN_TEST(test_object_required_and_unknown);
    RUN_TEST(test_object_policies);
    RUN_TEST(test_object_counts_and_defaults);
    RUN_TEST(test_object_field_names);
    return TEST_SUMMARY();
}
