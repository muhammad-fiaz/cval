#include <cval/cval.h>

#include "test_harness.h"

#include <math.h>
#include <string.h>

static int custom_destroy_count = 0;

static void custom_destroy(void *user_data) {
    int *counter = (int *) user_data;
    if (counter != NULL) {
        (*counter)++;
    }
    custom_destroy_count++;
}

static cval_status_t always_valid(const cval_value_t *value, const cval_validation_context_t *context,
                                  cval_error_t *error) {
    (void) value;
    (void) context;
    (void) error;
    return CVAL_STATUS_OK;
}

static void test_schema_creation_and_metadata(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_NONE, NULL, &schema),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK(schema == NULL);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ENUM, NULL, &schema),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, NULL),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_create((cval_schema_type_t) 99, NULL, &schema),
                 CVAL_STATUS_INVALID_ARGUMENT);

    cval_allocator_t invalid = {0};
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, &invalid, &schema),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_FLOAT, NULL, &schema),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_STRING, NULL, NULL),
                 CVAL_STATUS_INVALID_ARGUMENT);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK(schema != NULL);
    CHECK(!cval_schema_is_finalized(schema));
    CHECK_INT(cval_schema_get_type(schema), CVAL_SCHEMA_STRING);
    CHECK_INT(cval_schema_expected_type(schema), CVAL_TYPE_STRING);
    CHECK_STR(cval_schema_name(schema), "");
    CHECK_STR(cval_schema_description(schema), "");
    CHECK_UINT(cval_schema_user_tag(schema), 0u);

    CHECK_STATUS(cval_schema_set_name(schema, "title"), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_set_description(schema, "description"), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_set_user_tag(schema, 0x123456789ABCDEF0ull), CVAL_STATUS_OK);
    CHECK_STR(cval_schema_name(schema), "title");
    CHECK_STR(cval_schema_description(schema), "description");
    CHECK_UINT(cval_schema_user_tag(schema), 0x123456789ABCDEF0ull);

    CHECK_STATUS(cval_schema_set_name(schema, "renamed"), CVAL_STATUS_OK);
    CHECK_STR(cval_schema_name(schema), "renamed");
    CHECK_STATUS(cval_schema_set_name(schema, NULL), CVAL_STATUS_OK);
    CHECK_STR(cval_schema_name(schema), "");
    CHECK_STATUS(cval_schema_set_description(schema, NULL), CVAL_STATUS_OK);
    CHECK_STR(cval_schema_description(schema), "");

    CHECK_STATUS(cval_schema_set_name(NULL, "x"), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_set_description(NULL, "x"), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_set_user_tag(NULL, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK(cval_schema_name(NULL) != NULL);
    CHECK_STR(cval_schema_name(NULL), "");
    CHECK_STR(cval_schema_description(NULL), "");
    CHECK_UINT(cval_schema_user_tag(NULL), 0u);
    CHECK(!cval_schema_is_finalized(NULL));
    CHECK_INT(cval_schema_get_type(NULL), CVAL_SCHEMA_NONE);
    CHECK_INT(cval_schema_expected_type(NULL), CVAL_TYPE_NONE);

    cval_schema_t *retained = cval_schema_retain(schema);
    CHECK(retained == schema);
    CHECK(cval_schema_retain(NULL) == NULL);
    cval_schema_destroy(schema);
    CHECK(!cval_schema_is_finalized(retained));
    CHECK_STATUS(cval_schema_finalize(retained), CVAL_STATUS_OK);
    CHECK(cval_schema_is_finalized(retained));
    CHECK_STATUS(cval_schema_set_name(retained, "frozen"), CVAL_STATUS_INVALID_STATE);
    CHECK_STATUS(cval_schema_set_description(retained, "frozen"), CVAL_STATUS_INVALID_STATE);
    CHECK_STATUS(cval_schema_set_user_tag(retained, 1), CVAL_STATUS_INVALID_STATE);
    CHECK_STATUS(cval_schema_finalize(retained), CVAL_STATUS_OK);
    cval_schema_destroy(retained);
    cval_schema_destroy(NULL);
}

static void test_schema_types_and_wrong_kind(void) {
    const cval_schema_type_t types[] = {
        CVAL_SCHEMA_STRING, CVAL_SCHEMA_INT,     CVAL_SCHEMA_UINT,  CVAL_SCHEMA_FLOAT,
        CVAL_SCHEMA_BOOLEAN, CVAL_SCHEMA_NULL,   CVAL_SCHEMA_ARRAY, CVAL_SCHEMA_OBJECT,
        CVAL_SCHEMA_CUSTOM, CVAL_SCHEMA_ALL_OF,  CVAL_SCHEMA_ANY_OF, CVAL_SCHEMA_NOT,
        CVAL_SCHEMA_CONDITIONAL,
    };
    const cval_type_t expected[] = {
        CVAL_TYPE_STRING, CVAL_TYPE_INT,    CVAL_TYPE_UINT,  CVAL_TYPE_FLOAT,
        CVAL_TYPE_BOOLEAN, CVAL_TYPE_NULL,  CVAL_TYPE_ARRAY, CVAL_TYPE_OBJECT,
        CVAL_TYPE_NONE,   CVAL_TYPE_NONE,   CVAL_TYPE_NONE,  CVAL_TYPE_NONE,
        CVAL_TYPE_NONE,
    };
    for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
        cval_schema_t *schema = NULL;
        CHECK_STATUS(cval_schema_create(types[i], NULL, &schema), CVAL_STATUS_OK);
        CHECK_INT(cval_schema_get_type(schema), types[i]);
        CHECK_INT(cval_schema_expected_type(schema), expected[i]);
        cval_schema_destroy(schema);
    }

    cval_schema_t *enum_schema = NULL;
    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_INT, NULL, &enum_schema), CVAL_STATUS_OK);
    CHECK_INT(cval_schema_get_type(enum_schema), CVAL_SCHEMA_ENUM);
    CHECK_INT(cval_schema_expected_type(enum_schema), CVAL_TYPE_INT);
    cval_schema_destroy(enum_schema);
    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_UINT, NULL, &enum_schema), CVAL_STATUS_OK);
    CHECK_INT(cval_schema_expected_type(enum_schema), CVAL_TYPE_UINT);
    cval_schema_destroy(enum_schema);

    cval_schema_t *string_schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &string_schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_min(string_schema, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_uint_min(string_schema, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_float_min(string_schema, 1.0), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_boolean_equals(string_schema, true), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_array_min_items(string_schema, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_object_min_fields(string_schema, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_enum_add_int(string_schema, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_enum_add_uint(string_schema, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_enum_add_string(string_schema, "x", 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_all_of_add(string_schema, string_schema),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_any_of_add(string_schema, string_schema),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_not_set(string_schema, NULL), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_conditional_set_if(string_schema, NULL),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_int_min(NULL, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_string_min_length(NULL, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_array_set_items(NULL, NULL), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_object_add_field(NULL, "x", string_schema, false, NULL),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_add_custom_validator(NULL, always_valid, NULL, NULL),
                 CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(string_schema);
}

static void test_invalid_definitions(void) {
    cval_schema_t *schema = NULL;
    cval_schema_t *child = NULL;
    cval_status_t status = CVAL_STATUS_OK;

    /* Incomplete array. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    CHECK(!cval_schema_is_finalized(schema));
    cval_schema_destroy(schema);

    /* Empty enum. */
    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    CHECK_STATUS(cval_schema_enum_add_string(schema, "a", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_string(schema, "a", 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_enum_add_string(schema, NULL, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    /* Empty custom. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_CUSTOM, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    CHECK_STATUS(cval_schema_add_custom_validator(schema, NULL, NULL, NULL),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_add_custom_validator(schema, always_valid, NULL, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    /* Empty logical nodes. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ALL_OF, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ANY_OF, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_NOT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_CONDITIONAL, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    /* Contradictory string constraints. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(schema, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_max_length(schema, 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_length(schema, 4), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(schema, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_equals(schema, "abc", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_equals_ignore_case(schema, "xyz", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_equals(schema, "abc", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_starts_with(schema, "z", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_max_length(schema, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_contains(schema, "abc", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_format(schema, CVAL_FORMAT_NONE),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_string_format(schema, (cval_format_t) 999),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_string_format(schema, CVAL_FORMAT_EMAIL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    /* Contradictory signed integer constraints. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_range(schema, 10, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_min(schema, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_exclusive_max(schema, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_positive(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_negative(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_max(schema, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_positive(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_equals(schema, 4), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_multiple_of(schema, 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_multiple_of(schema, 0), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_int_multiple_of(schema, (uint64_t) INT64_MAX + 2u),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_int_multiple_of(schema, (uint64_t) INT64_MAX + 1u),
                 CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    /* Contradictory unsigned integer constraints. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_UINT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_range(schema, 10, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_UINT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_max(schema, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_positive(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_UINT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_equals(schema, 7), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_not_equals(schema, 7), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_UINT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_uint_multiple_of(schema, 0), CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(schema);

    /* Contradictory floating-point constraints. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_range(schema, 10.0, 5.0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_positive(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_negative(schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_equals(schema, 1.0, 0.5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_max(schema, 0.4), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_FLOAT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_float_equals(schema, 0.0, -1.0), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_float_min(schema, (double) NAN), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_float_equals(schema, (double) NAN, 0.0),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_float_equals(schema, (double) INFINITY, 1.0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    /* Contradictory collection constraints. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_min_items(schema, 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_max_items(schema, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    CHECK(!cval_schema_is_finalized(child));
    cval_schema_destroy(schema);
    cval_schema_destroy(child);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_min_fields(schema, 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_max_fields(schema, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_unknown_fields(schema, (cval_unknown_field_policy_t) 9),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_object_duplicate_fields(schema, (cval_duplicate_field_policy_t) 9),
                 CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(schema);

    /* Required fields cannot have defaults; defaults must match the field type. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    cval_value_t default_string = cval_value_string("x", 1);
    CHECK_STATUS(cval_schema_object_add_field(schema, "x", child, true, &default_string),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    cval_value_t wrong_default = cval_value_int(1);
    CHECK_STATUS(cval_schema_object_add_field(schema, "x", child, false, &wrong_default),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_INVALID_SCHEMA);
    cval_schema_destroy(schema);
    cval_schema_destroy(child);

    /* Builder validation and duplicate field names. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "", child, false, NULL),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_object_add_field(schema, "x", NULL, false, NULL),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_object_add_field(schema, "x", child, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(schema, "x", child, false, NULL),
                 CVAL_STATUS_INVALID_ARGUMENT);
    cval_value_t bad_default = cval_value_string(NULL, 3);
    CHECK_STATUS(cval_schema_object_add_field(schema, "y", child, false, &bad_default),
                 CVAL_STATUS_INVALID_ARGUMENT);
    cval_value_t flagged_default = cval_value_string("x", 1);
    flagged_default.flags = 1;
    CHECK_STATUS(cval_schema_object_add_field(schema, "y", child, false, &flagged_default),
                 CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(schema);
    cval_schema_destroy(child);

    /* Child finalization and finalized-builder rejection. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    CHECK(cval_schema_is_finalized(schema));
    CHECK(cval_schema_is_finalized(child));
    CHECK_STATUS(cval_schema_array_min_items(schema, 1), CVAL_STATUS_INVALID_STATE);
    CHECK_STATUS(cval_schema_array_set_items(schema, NULL), CVAL_STATUS_INVALID_STATE);
    CHECK_STATUS(cval_schema_string_min_length(child, 1), CVAL_STATUS_INVALID_STATE);
    CHECK_STATUS(cval_schema_finalize(child), CVAL_STATUS_OK);
    cval_schema_destroy(schema);
    cval_schema_destroy(child);
    (void) status;
}

static void test_cycle_prevention(void) {
    cval_schema_t *a = NULL;
    cval_schema_t *b = NULL;

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(a, a), CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(a);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &b), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(a, "self", a, false, NULL),
                 CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(b);
    cval_schema_destroy(a);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ALL_OF, NULL, &a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_all_of_add(a, a), CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(a);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ANY_OF, NULL, &a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_any_of_add(a, a), CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(a);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_NOT, NULL, &a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_not_set(a, a), CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(a);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_CONDITIONAL, NULL, &a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_if(a, a), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_conditional_set_then(a, a), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_conditional_set_else(a, a), CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(a);

    /* Indirect cycle: A references B, then B must reject A. */
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &a), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &b), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(a, b), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(b, a), CVAL_STATUS_INVALID_ARGUMENT);
    cval_schema_destroy(a);
    cval_schema_destroy(b);

    /* Shared DAG nodes are allowed. */
    cval_schema_t *shared = NULL;
    cval_schema_t *parent = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &shared), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &parent), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(parent, "first", shared, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(parent, "second", shared, false, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(parent), CVAL_STATUS_OK);
    cval_schema_destroy(parent);
    cval_schema_destroy(shared);
}

static void test_custom_validator_ownership(void) {
    custom_destroy_count = 0;
    int counter = 0;
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_CUSTOM, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_add_custom_validator(schema, always_valid, &counter, custom_destroy),
                 CVAL_STATUS_OK);
    cval_schema_t *retained = cval_schema_retain(schema);
    cval_schema_destroy(schema);
    CHECK_INT(counter, 0);
    CHECK_INT(custom_destroy_count, 0);
    cval_schema_destroy(retained);
    CHECK_INT(counter, 1);
    CHECK_INT(custom_destroy_count, 1);
}

static void test_enum_builders(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_int(schema, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_enum_add_uint(schema, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_enum_add_string(schema, "a\0b", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_string(schema, "a\0c", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_string(schema, NULL, 0), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_string(schema, "", 0), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_INT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_string(schema, "x", 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_enum_add_int(schema, -1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_int(schema, 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_int(schema, -1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create_enum(CVAL_TYPE_UINT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_int(schema, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_enum_add_uint(schema, 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_enum_add_uint(schema, 1), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);
}

static void test_logical_builders(void) {
    cval_schema_t *schema = NULL;
    cval_schema_t *child = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &child), CVAL_STATUS_OK);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ALL_OF, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_all_of_add(schema, NULL), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_all_of_add(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ANY_OF, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_any_of_add(schema, NULL), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_schema_any_of_add(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_NOT, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_not_set(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_not_set(schema, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_not_set(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_CONDITIONAL, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_if(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_then(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_else(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_then(schema, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_else(schema, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_else(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_CONDITIONAL, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_if(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_conditional_set_then(schema, child), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);
    cval_schema_destroy(schema);

    cval_schema_destroy(child);
}

int main(void) {
    RUN_TEST(test_schema_creation_and_metadata);
    RUN_TEST(test_schema_types_and_wrong_kind);
    RUN_TEST(test_invalid_definitions);
    RUN_TEST(test_cycle_prevention);
    RUN_TEST(test_custom_validator_ownership);
    RUN_TEST(test_enum_builders);
    RUN_TEST(test_logical_builders);
    return TEST_SUMMARY();
}
