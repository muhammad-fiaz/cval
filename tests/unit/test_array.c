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

static void test_array_counts(void) {
    cval_schema_t *items = NULL;
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &items), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(schema, items), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_min_items(schema, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_max_items(schema, 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_value_t one[1] = {cval_value_int(1)};
    cval_result_t result = validate_value(schema, cval_value_array(one, 1), NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_ARRAY_TOO_SHORT);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "min_items=2");
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_ARRAY);
    CHECK_INT(cval_result_error(&result, 0)->actual_type, CVAL_TYPE_ARRAY);
    cval_result_destroy(&result);

    cval_value_t two[2] = {cval_value_int(1), cval_value_int(2)};
    result = validate_value(schema, cval_value_array(two, 2), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_value_t three[3] = {cval_value_int(1), cval_value_int(2), cval_value_int(3)};
    result = validate_value(schema, cval_value_array(three, 3), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_value_t four[4] = {cval_value_int(1), cval_value_int(2), cval_value_int(3),
                            cval_value_int(4)};
    result = validate_value(schema, cval_value_array(four, 4), NULL);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_ARRAY_TOO_LONG);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "max_items=3");
    cval_result_destroy(&result);

    result = validate_value(schema, cval_value_string("abc", 3), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_INVALID_TYPE);
    CHECK_INT(cval_result_error(&result, 0)->expected_type, CVAL_TYPE_ARRAY);
    CHECK_INT(cval_result_error(&result, 0)->actual_type, CVAL_TYPE_STRING);
    cval_result_destroy(&result);

    cval_schema_destroy(schema);
    cval_schema_destroy(items);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &items), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(schema, items), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_length(schema, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    result = validate_value(schema, cval_value_array(two, 2), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_array(one, 1), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_ARRAY_LENGTH);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "length=2");
    cval_result_destroy(&result);
    result = validate_value(schema, cval_value_array(three, 3), NULL);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_ARRAY_LENGTH);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    cval_schema_destroy(items);
}

static void test_array_items_and_paths(void) {
    cval_schema_t *item = NULL;
    cval_schema_t *array = NULL;
    cval_schema_t *object = NULL;
    cval_schema_t *root = NULL;

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(item, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &array), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(array, item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &object), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(object, "tags", array, true, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &root), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(root, "payload", object, true, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(root), CVAL_STATUS_OK);

    cval_value_t good_items[2] = {cval_value_string("ab", 2), cval_value_string("cd", 2)};
    cval_value_t good_array = cval_value_array(good_items, 2);
    cval_field_t good_fields[1] = {cval_field_make(cval_string_view_cstr("tags"), &good_array)};
    cval_value_t good_object = cval_value_object(good_fields, 1);
    cval_field_t root_fields[1] = {
        cval_field_make(cval_string_view_cstr("payload"), &good_object)};
    cval_value_t root_value = cval_value_object(root_fields, 1);
    cval_result_t result = validate_value(root, root_value, NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_value_t bad_items[3] = {cval_value_string("ab", 2), cval_value_string("x", 1),
                                 cval_value_string("y", 1)};
    cval_value_t bad_array = cval_value_array(bad_items, 3);
    cval_field_t bad_fields[1] = {cval_field_make(cval_string_view_cstr("tags"), &bad_array)};
    cval_value_t bad_object = cval_value_object(bad_fields, 1);
    cval_field_t bad_root_fields[1] = {
        cval_field_make(cval_string_view_cstr("payload"), &bad_object)};
    cval_value_t bad_root = cval_value_object(bad_root_fields, 1);
    result = validate_value(root, bad_root, NULL);
    CHECK_UINT(cval_result_error_count(&result), 2u);
    const cval_error_t *first = cval_result_error(&result, 0);
    CHECK_INT(first->code, CVAL_ERROR_STRING_TOO_SHORT);
    CHECK_STR(first->path, "payload.tags[1]");
    CHECK_STR(first->field, "tags");
    CHECK_INT(first->has_index, 1u);
    CHECK_UINT(first->index, 1u);
    const cval_error_t *second = cval_result_error(&result, 1);
    CHECK_STR(second->path, "payload.tags[2]");
    CHECK_STR(second->field, "tags");
    CHECK_UINT(second->index, 2u);
    cval_result_destroy(&result);

    cval_schema_destroy(root);
    cval_schema_destroy(object);
    cval_schema_destroy(array);
    cval_schema_destroy(item);
}

static void test_array_unique(void) {
    cval_schema_t *item = NULL;
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(schema, item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_unique(schema, true), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_value_t unique_items[3] = {cval_value_string("a", 1), cval_value_string("b", 1),
                                    cval_value_string("c", 1)};
    cval_result_t result = validate_value(schema, cval_value_array(unique_items, 3), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_value_t duplicate_items[4] = {cval_value_string("a", 1), cval_value_string("b", 1),
                                       cval_value_string("a", 1), cval_value_string("b", 1)};
    result = validate_value(schema, cval_value_array(duplicate_items, 4), NULL);
    CHECK_UINT(cval_result_error_count(&result), 2u);
    const cval_error_t *first = cval_result_error(&result, 0);
    CHECK_INT(first->code, CVAL_ERROR_ARRAY_NOT_UNIQUE);
    CHECK_STR(first->constraint, "unique");
    CHECK_STR(first->path, "[2]");
    CHECK_UINT(first->index, 2u);
    CHECK_STR(cval_result_error(&result, 1)->path, "[3]");
    cval_result_destroy(&result);

    /* Embedded NULs are significant for uniqueness. */
    cval_value_t nul_items[2] = {cval_value_string("a\0b", 3), cval_value_string("a\0c", 3)};
    result = validate_value(schema, cval_value_array(nul_items, 2), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);

    cval_schema_destroy(schema);
    cval_schema_destroy(item);

    /* An array with a single item can never violate uniqueness. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(schema, item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_unique(schema, true), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_value_t single[1] = {cval_value_int(1)};
    result = validate_value(schema, cval_value_array(single, 1), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    cval_value_t empty[1] = {cval_value_int(1)};
    result = validate_value(schema, cval_value_array(empty, 0), NULL);
    CHECK(cval_result_is_valid(&result));
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    cval_schema_destroy(item);
}

int main(void) {
    RUN_TEST(test_array_counts);
    RUN_TEST(test_array_items_and_paths);
    RUN_TEST(test_array_unique);
    return TEST_SUMMARY();
}
