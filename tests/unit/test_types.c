#include <cval/cval.h>

#include "test_harness.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

static void test_type_names(void) {
    CHECK_STR(cval_type_name(CVAL_TYPE_NONE), "none");
    CHECK_STR(cval_type_name(CVAL_TYPE_NULL), "null");
    CHECK_STR(cval_type_name(CVAL_TYPE_BOOLEAN), "boolean");
    CHECK_STR(cval_type_name(CVAL_TYPE_INT), "int");
    CHECK_STR(cval_type_name(CVAL_TYPE_UINT), "uint");
    CHECK_STR(cval_type_name(CVAL_TYPE_FLOAT), "float");
    CHECK_STR(cval_type_name(CVAL_TYPE_STRING), "string");
    CHECK_STR(cval_type_name(CVAL_TYPE_ARRAY), "array");
    CHECK_STR(cval_type_name(CVAL_TYPE_OBJECT), "object");
    CHECK_STR(cval_type_name((cval_type_t) 99), "unknown");
    CHECK_STR(cval_type_name((cval_type_t) -1), "unknown");
}

static void test_constructors_and_views(void) {
    cval_value_t null_value = cval_value_null();
    CHECK_INT(null_value.type, CVAL_TYPE_NULL);
    CHECK_INT(null_value.flags, 0u);

    cval_value_t boolean = cval_value_bool(true);
    CHECK_INT(boolean.type, CVAL_TYPE_BOOLEAN);
    CHECK(boolean.as.boolean);

    cval_value_t integer = cval_value_int(INT64_MIN);
    CHECK_INT(integer.as.integer, INT64_MIN);

    cval_value_t uinteger = cval_value_uint(UINT64_MAX);
    CHECK_UINT(uinteger.as.uinteger, UINT64_MAX);

    cval_value_t floating = cval_value_float(1.25);
    CHECK(floating.as.floating == 1.25);

    cval_string_view_t from_pointer = cval_string_view("abc", 2);
    CHECK_INT(from_pointer.length, 2u);
    CHECK(memcmp(from_pointer.data, "ab", 2) == 0);
    cval_string_view_t from_cstr = cval_string_view_cstr("hello");
    CHECK_INT(from_cstr.length, 5u);
    cval_string_view_t from_null = cval_string_view_cstr(NULL);
    CHECK_INT(from_null.length, 0u);
    CHECK(from_null.data == NULL);
    cval_string_view_t literal = CVAL_STRING_VIEW("xyz");
    CHECK_INT(literal.length, 3u);
    CHECK(memcmp(literal.data, "xyz", 3) == 0);

    cval_value_t empty_string = cval_value_string(NULL, 0);
    CHECK(empty_string.as.string.data == NULL);
    CHECK_INT(empty_string.as.string.length, 0u);

    cval_value_t array = cval_value_array(NULL, 0);
    CHECK(array.as.array.items == NULL);
    CHECK_INT(array.as.array.count, 0u);

    cval_value_t object = cval_value_object(NULL, 0);
    CHECK(object.as.object.fields == NULL);
    CHECK_INT(object.as.object.count, 0u);
}

static void test_scalar_equality(void) {
    CHECK(cval_value_equals(NULL, NULL));
    CHECK(!cval_value_equals(NULL, &(cval_value_t){0}));

    cval_value_t null_value = cval_value_null();
    cval_value_t none_value = {0};
    CHECK(cval_value_equals(&null_value, &null_value));
    CHECK(cval_value_equals(&none_value, &none_value));
    CHECK(!cval_value_equals(&null_value, &none_value));

    CHECK(cval_value_equals(&(cval_value_t){.type = CVAL_TYPE_BOOLEAN, .as.boolean = true},
                            &(cval_value_t){.type = CVAL_TYPE_BOOLEAN, .as.boolean = true}));
    CHECK(!cval_value_equals(&(cval_value_t){.type = CVAL_TYPE_BOOLEAN, .as.boolean = true},
                             &(cval_value_t){.type = CVAL_TYPE_BOOLEAN, .as.boolean = false}));

    cval_value_t one = cval_value_int(1);
    cval_value_t one_unsigned = cval_value_uint(1);
    CHECK(cval_value_equals(&one, &one));
    CHECK(!cval_value_equals(&one, &one_unsigned));

    CHECK(!cval_value_equals(&(cval_value_t){.type = CVAL_TYPE_INT, .as.integer = 1},
                             &(cval_value_t){.type = CVAL_TYPE_INT, .as.integer = 2}));

    cval_value_t nan = cval_value_float(NAN);
    CHECK(!cval_value_equals(&nan, &nan));
    CHECK(cval_value_equals(&(cval_value_t){.type = CVAL_TYPE_FLOAT, .as.floating = -0.0},
                            &(cval_value_t){.type = CVAL_TYPE_FLOAT, .as.floating = 0.0}));
    CHECK(cval_value_equals(&(cval_value_t){.type = CVAL_TYPE_FLOAT, .as.floating = INFINITY},
                            &(cval_value_t){.type = CVAL_TYPE_FLOAT, .as.floating = INFINITY}));

    cval_value_t with_nul = cval_value_string("a\0b", 3);
    cval_value_t with_nul_same = cval_value_string("a\0c", 3);
    cval_value_t plain = cval_value_string("a", 1);
    CHECK(cval_value_equals(&with_nul, &with_nul));
    CHECK(!cval_value_equals(&with_nul, &with_nul_same));
    CHECK(!cval_value_equals(&with_nul, &plain));
    CHECK(cval_value_equals(&(cval_value_t){.type = CVAL_TYPE_STRING,
                                            .as.string = {NULL, 0}},
                            &(cval_value_t){.type = CVAL_TYPE_STRING,
                                            .as.string = {"", 0}}));
}

static void test_array_equality(void) {
    cval_value_t left_items[3] = {cval_value_int(1), cval_value_string("x", 1),
                                  cval_value_bool(false)};
    cval_value_t right_items[3] = {cval_value_int(1), cval_value_string("x", 1),
                                   cval_value_bool(false)};
    cval_value_t different_items[3] = {cval_value_int(1), cval_value_string("x", 1),
                                       cval_value_bool(true)};
    cval_value_t left = cval_value_array(left_items, 3);
    cval_value_t right = cval_value_array(right_items, 3);
    cval_value_t different = cval_value_array(different_items, 3);
    cval_value_t shorter = cval_value_array(right_items, 2);
    cval_value_t empty = cval_value_array(NULL, 0);
    cval_value_t empty_other = cval_value_array(left_items, 0);

    CHECK(cval_value_equals(&left, &right));
    CHECK(!cval_value_equals(&left, &different));
    CHECK(!cval_value_equals(&left, &shorter));
    CHECK(cval_value_equals(&empty, &empty_other));
    CHECK(!cval_value_equals(&(cval_value_t){.type = CVAL_TYPE_ARRAY,
                                             .as.array = {NULL, 2}},
                             &(cval_value_t){.type = CVAL_TYPE_ARRAY,
                                             .as.array = {NULL, 2}}));
}

static void test_object_equality(void) {
    cval_value_t v1 = cval_value_int(1);
    cval_value_t v2 = cval_value_int(2);
    cval_field_t fields_a[2] = {
        cval_field_make(cval_string_view_cstr("a"), &v1),
        cval_field_make(cval_string_view_cstr("b"), &v2),
    };
    cval_field_t fields_b[2] = {
        cval_field_make(cval_string_view_cstr("b"), &v2),
        cval_field_make(cval_string_view_cstr("a"), &v1),
    };
    cval_value_t object_a = cval_value_object(fields_a, 2);
    cval_value_t object_b = cval_value_object(fields_b, 2);
    CHECK(cval_value_equals(&object_a, &object_b));

    cval_field_t fields_different[2] = {
        cval_field_make(cval_string_view_cstr("a"), &v2),
        cval_field_make(cval_string_view_cstr("b"), &v1),
    };
    cval_value_t object_different = cval_value_object(fields_different, 2);
    CHECK(!cval_value_equals(&object_a, &object_different));

    cval_field_t fields_duplicate_a[2] = {
        cval_field_make(cval_string_view_cstr("a"), &v1),
        cval_field_make(cval_string_view_cstr("a"), &v1),
    };
    cval_field_t fields_duplicate_b[2] = {
        cval_field_make(cval_string_view_cstr("a"), &v1),
        cval_field_make(cval_string_view_cstr("a"), &v1),
    };
    cval_value_t duplicate_a = cval_value_object(fields_duplicate_a, 2);
    cval_value_t duplicate_b = cval_value_object(fields_duplicate_b, 2);
    CHECK(!cval_value_equals(&duplicate_a, &duplicate_b));

    cval_field_t fields_null_value[1] = {
        cval_field_make(cval_string_view_cstr("a"), NULL),
    };
    cval_field_t fields_null_value_other[1] = {
        cval_field_make(cval_string_view_cstr("a"), NULL),
    };
    cval_value_t malformed = cval_value_object(fields_null_value, 1);
    cval_value_t malformed_other = cval_value_object(fields_null_value_other, 1);
    CHECK(!cval_value_equals(&malformed, &malformed_other));
    CHECK(!cval_value_equals(&malformed, &object_a));

    cval_value_t empty_object = cval_value_object(NULL, 0);
    cval_value_t empty_object_other = cval_value_object(fields_a, 0);
    CHECK(cval_value_equals(&empty_object, &empty_object_other));
    CHECK(!cval_value_equals(&empty_object, &object_a));

    /* Embedded NUL bytes in names are significant. */
    cval_field_t nul_name_fields[2] = {
        cval_field_make(cval_string_view("a\0b", 3), &v1),
        cval_field_make(cval_string_view_cstr("a"), &v2),
    };
    cval_field_t nul_name_fields_other[2] = {
        cval_field_make(cval_string_view_cstr("a"), &v2),
        cval_field_make(cval_string_view("a\0b", 3), &v1),
    };
    cval_value_t nul_object = cval_value_object(nul_name_fields, 2);
    cval_value_t nul_object_other = cval_value_object(nul_name_fields_other, 2);
    CHECK(cval_value_equals(&nul_object, &nul_object_other));
}

int main(void) {
    RUN_TEST(test_type_names);
    RUN_TEST(test_constructors_and_views);
    RUN_TEST(test_scalar_equality);
    RUN_TEST(test_array_equality);
    RUN_TEST(test_object_equality);
    return TEST_SUMMARY();
}
