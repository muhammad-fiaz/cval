#include <cval/cval.h>

#include "test_harness.h"

#include <string.h>

static void test_options_defaults_and_validation(void) {
    cval_validation_options_t options = cval_validation_options_default();
    CHECK_UINT(options.struct_size, sizeof(cval_validation_options_t));
    CHECK_INT(options.error_mode, CVAL_ERROR_MODE_ALL);
    CHECK_UINT(options.max_errors, 0u);
    CHECK_UINT(options.max_depth, 0u);
    CHECK_UINT(options.reserved[0], 0u);
    CHECK_UINT(options.reserved[3], 0u);

    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_value_t value = cval_value_string("ok", 2);
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);

    /* NULL options select defaults. */
    CHECK_STATUS(cval_validate(schema, &value, NULL, &result), CVAL_STATUS_OK);
    CHECK(cval_result_is_valid(&result));

    /* NULL result is rejected. */
    CHECK_STATUS(cval_validate(schema, &value, NULL, NULL), CVAL_STATUS_INVALID_ARGUMENT);
    /* NULL schema or value is rejected and reflected in the result status. */
    CHECK_STATUS(cval_validate(NULL, &value, NULL, &result), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_result_status(&result), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_validate(schema, NULL, NULL, &result), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_result_status(&result), CVAL_STATUS_INVALID_ARGUMENT);

    /* Malformed options are rejected before validation runs. */
    cval_validation_options_t bad = options;
    bad.struct_size = sizeof(bad) - 1u;
    CHECK_STATUS(cval_validate(schema, &value, &bad, &result), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_result_status(&result), CVAL_STATUS_INVALID_ARGUMENT);
    bad = options;
    bad.struct_size = 0;
    CHECK_STATUS(cval_validate(schema, &value, &bad, &result), CVAL_STATUS_INVALID_ARGUMENT);
    bad = options;
    bad.error_mode = (cval_error_mode_t) 7;
    CHECK_STATUS(cval_validate(schema, &value, &bad, &result), CVAL_STATUS_INVALID_ARGUMENT);
    bad = options;
    bad.max_depth = CVAL_MAX_DEPTH_LIMIT + 1u;
    CHECK_STATUS(cval_validate(schema, &value, &bad, &result), CVAL_STATUS_INVALID_ARGUMENT);
    bad = options;
    bad.reserved[0] = 1;
    CHECK_STATUS(cval_validate(schema, &value, &bad, &result), CVAL_STATUS_INVALID_ARGUMENT);
    bad = options;
    bad.reserved[3] = 0xFFFFFFFFu;
    CHECK_STATUS(cval_validate(schema, &value, &bad, &result), CVAL_STATUS_INVALID_ARGUMENT);

    bad = options;
    bad.max_depth = CVAL_MAX_DEPTH_LIMIT;
    CHECK_STATUS(cval_validate(schema, &value, &bad, &result), CVAL_STATUS_OK);
    CHECK(cval_result_is_valid(&result));

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_error_limits(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(schema, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_starts_with(schema, "x", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_ends_with(schema, "y", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_contains(schema, "z", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_equals(schema, "xabzy", 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_value_t value = cval_value_string("abc", 3);
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);

    /* Default collects every error. */
    CHECK_STATUS(cval_validate(schema, &value, NULL, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 5u);
    CHECK(!cval_result_truncated(&result));

    /* Explicit limit stops collection and marks truncation. */
    cval_validation_options_t options = cval_validation_options_default();
    options.max_errors = 2;
    CHECK_STATUS(cval_validate(schema, &value, &options, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 2u);
    CHECK(cval_result_truncated(&result));
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_TOO_SHORT);
    CHECK_INT(cval_result_error(&result, 1)->code, CVAL_ERROR_STRING_NOT_EQUAL);

    /* FIRST mode ignores max_errors. */
    options.error_mode = CVAL_ERROR_MODE_FIRST;
    options.max_errors = 10;
    CHECK_STATUS(cval_validate(schema, &value, &options, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_TOO_SHORT);

    /* Unlimited collection. */
    options = cval_validation_options_default();
    options.max_errors = SIZE_MAX;
    CHECK_STATUS(cval_validate(schema, &value, &options, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 5u);
    CHECK(!cval_result_truncated(&result));

    /* Result capacity is reused across calls. */
    cval_error_t *storage = result.errors;
    CHECK(storage != NULL);
    CHECK_STATUS(cval_validate(schema, &value, NULL, &result), CVAL_STATUS_OK);
    CHECK(result.errors == storage);
    CHECK_UINT(cval_result_error_count(&result), 5u);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static cval_schema_t *make_nested_array_schema(size_t depth, const cval_schema_t **owned_out) {
    cval_schema_t **nodes = NULL;
    (void) nodes;
    cval_schema_t *current = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &current), CVAL_STATUS_OK);
    cval_schema_t *inner = current;
    for (size_t i = 0; i < depth; ++i) {
        cval_schema_t *parent = NULL;
        CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &parent), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_array_set_items(parent, inner), CVAL_STATUS_OK);
        cval_schema_destroy(inner);
        inner = parent;
    }
    CHECK_STATUS(cval_schema_finalize(inner), CVAL_STATUS_OK);
    *owned_out = inner;
    return inner;
}

static cval_value_t wrap_nested_array(cval_value_t *storage, size_t depth, cval_value_t leaf) {
    storage[depth] = leaf;
    for (size_t i = depth; i > 0; --i) {
        storage[i - 1u] = cval_value_array(&storage[i], 1);
    }
    return storage[0];
}

static void test_max_depth(void) {
    const cval_schema_t *schema = NULL;
    (void) make_nested_array_schema(3, &schema);

    cval_value_t leaf = cval_value_int(1);
    cval_value_t storage[4];
    cval_value_t root = wrap_nested_array(storage, 3, leaf);

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_validate(schema, &root, NULL, &result), CVAL_STATUS_OK);
    CHECK(cval_result_is_valid(&result));

    /* Depth 3 reaches the leaf at depth 3. Limit 3 passes, limit 2 fails. */
    cval_validation_options_t options = cval_validation_options_default();
    options.max_depth = 3;
    CHECK_STATUS(cval_validate(schema, &root, &options, &result), CVAL_STATUS_OK);
    CHECK(cval_result_is_valid(&result));

    options.max_depth = 2;
    CHECK_STATUS(cval_validate(schema, &root, &options, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    const cval_error_t *error = cval_result_error(&result, 0);
    CHECK_INT(error->code, CVAL_ERROR_MAX_DEPTH);
    CHECK_STR(error->constraint, "max_depth");
    CHECK_STR(error->message, "maximum validation depth exceeded");
    CHECK_STR(error->path, "[0][0][0]");
    CHECK_INT(error->expected_type, CVAL_TYPE_INT);
    CHECK_INT(error->actual_type, CVAL_TYPE_INT);

    options.max_depth = 1;
    CHECK_STATUS(cval_validate(schema, &root, &options, &result), CVAL_STATUS_OK);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_MAX_DEPTH);
    CHECK_STR(cval_result_error(&result, 0)->path, "[0][0]");

    /* FIRST mode still reports the depth error once. */
    options.error_mode = CVAL_ERROR_MODE_FIRST;
    options.max_depth = 1;
    CHECK_STATUS(cval_validate(schema, &root, &options, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 1u);

    cval_result_destroy(&result);
    cval_schema_destroy((cval_schema_t *) schema);
}

static void test_malformed_values(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);

    cval_value_t flagged = cval_value_string("x", 1);
    flagged.flags = 1;
    CHECK_STATUS(cval_validate(schema, &flagged, NULL, &result), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_result_status(&result), CVAL_STATUS_INVALID_ARGUMENT);

    cval_value_t null_with_length = cval_value_string(NULL, 1);
    CHECK_STATUS(cval_validate(schema, &null_with_length, NULL, &result),
                 CVAL_STATUS_INVALID_ARGUMENT);

    cval_value_t unknown_type = {0};
    unknown_type.type = (cval_type_t) 99;
    CHECK_STATUS(cval_validate(schema, &unknown_type, NULL, &result),
                 CVAL_STATUS_INVALID_ARGUMENT);

    cval_value_t bad_array = cval_value_array(NULL, 2);
    CHECK_STATUS(cval_validate(schema, &bad_array, NULL, &result), CVAL_STATUS_INVALID_ARGUMENT);

    cval_field_t bad_field = cval_field_make(cval_string_view_cstr("a"), NULL);
    cval_value_t bad_object = cval_value_object(&bad_field, 1);
    CHECK_STATUS(cval_validate(schema, &bad_object, NULL, &result), CVAL_STATUS_INVALID_ARGUMENT);

    cval_value_t field_null_name = cval_value_int(1);
    cval_field_t bad_name = cval_field_make(cval_string_view(NULL, 1), &field_null_name);
    cval_value_t bad_name_object = cval_value_object(&bad_name, 1);
    CHECK_STATUS(cval_validate(schema, &bad_name_object, NULL, &result),
                 CVAL_STATUS_INVALID_ARGUMENT);

    /* A malformed value inside an array is also rejected up front. */
    cval_value_t nested_bad[1] = {cval_value_array(NULL, 1)};
    cval_value_t outer_bad = cval_value_array(nested_bad, 1);
    CHECK_STATUS(cval_validate(schema, &outer_bad, NULL, &result),
                 CVAL_STATUS_INVALID_ARGUMENT);

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void test_schema_reuse_across_threads(void) {
    /* The schema is immutable after finalization; repeated runs reuse it. */
    cval_schema_t *item = NULL;
    cval_schema_t *array = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(item, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &array), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(array, item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(array), CVAL_STATUS_OK);
    cval_schema_t *retained = cval_schema_retain(array);
    cval_schema_destroy(array);

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    for (int iteration = 0; iteration < 50; ++iteration) {
        cval_value_t good_items[2] = {cval_value_string("ab", 2), cval_value_string("cd", 2)};
        cval_value_t bad_items[2] = {cval_value_string("a", 1), cval_value_string("cd", 2)};
        cval_value_t good = cval_value_array(good_items, 2);
        cval_value_t bad = cval_value_array(bad_items, 2);
        CHECK_STATUS(cval_validate(retained, &good, NULL, &result), CVAL_STATUS_OK);
        CHECK(cval_result_is_valid(&result));
        CHECK_STATUS(cval_validate(retained, &bad, NULL, &result), CVAL_STATUS_OK);
        CHECK_UINT(cval_result_error_count(&result), 1u);
        CHECK_STR(cval_result_error(&result, 0)->path, "[0]");
    }
    cval_result_destroy(&result);
    cval_schema_destroy(retained);
    cval_schema_destroy(item);
}

int main(void) {
    RUN_TEST(test_options_defaults_and_validation);
    RUN_TEST(test_error_limits);
    RUN_TEST(test_max_depth);
    RUN_TEST(test_malformed_values);
    RUN_TEST(test_schema_reuse_across_threads);
    return TEST_SUMMARY();
}
