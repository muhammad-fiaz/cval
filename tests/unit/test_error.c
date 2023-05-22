#include <cval/cval.h>

#include "test_harness.h"

#include <stdio.h>
#include <string.h>

static void test_error_initialization_and_setters(void) {
    cval_error_t error;
    memset(&error, 0xAB, sizeof(error));
    cval_error_init(&error);
    CHECK_UINT(error.struct_size, sizeof(cval_error_t));
    CHECK_INT(error.code, CVAL_ERROR_NONE);
    CHECK_STR(error.message, "");
    CHECK_STR(error.path, "");
    CHECK_STR(error.field, "");
    CHECK_STR(error.constraint, "");
    CHECK_INT(error.has_index, 0u);
    CHECK_INT(error.index, 0u);
    CHECK_INT(error.expected_type, CVAL_TYPE_NONE);
    CHECK_INT(error.actual_type, CVAL_TYPE_NONE);

    cval_error_set_code(&error, CVAL_ERROR_REQUIRED);
    CHECK_INT(error.code, CVAL_ERROR_REQUIRED);
    cval_error_set_message(&error, "hello");
    CHECK_STR(error.message, "hello");
    cval_error_set_constraint(&error, "required");
    CHECK_STR(error.constraint, "required");
    cval_error_set_message(&error, NULL);
    CHECK_STR(error.message, "");
    cval_error_set_constraint(&error, NULL);
    CHECK_STR(error.constraint, "");

    /* NULL error pointers are accepted and ignored. */
    cval_error_init(NULL);
    cval_error_set_code(NULL, CVAL_ERROR_CUSTOM);
    cval_error_set_message(NULL, "x");
    cval_error_set_messagef(NULL, "%d", 1);
    cval_error_set_constraint(NULL, "x");
    CHECK_STR(cval_error_message(NULL), "");
    CHECK_STR(cval_error_path(NULL), "");
    CHECK_STR(cval_error_field(NULL), "");
}

static void test_error_truncation(void) {
    cval_error_t error;
    cval_error_init(&error);
    char long_text[CVAL_ERROR_MESSAGE_CAPACITY + 32];
    memset(long_text, 'x', sizeof(long_text) - 1u);
    long_text[sizeof(long_text) - 1u] = '\0';
    cval_error_set_message(&error, long_text);
    CHECK_UINT(strlen(error.message), CVAL_ERROR_MESSAGE_CAPACITY - 1u);
    CHECK_INT(error.message[CVAL_ERROR_MESSAGE_CAPACITY - 1u], '\0');

    cval_error_set_messagef(&error, "%s", long_text);
    CHECK_UINT(strlen(error.message), CVAL_ERROR_MESSAGE_CAPACITY - 1u);

    cval_error_set_messagef(&error, "%d:%s", 42, "answer");
    CHECK_STR(error.message, "42:answer");
    cval_error_set_messagef(&error, NULL);
    CHECK_STR(error.message, "");

    cval_error_set_constraint(&error, long_text);
    CHECK_UINT(strlen(error.constraint), CVAL_ERROR_CONSTRAINT_CAPACITY - 1u);
}

static void test_error_code_strings(void) {
    CHECK_STR(cval_error_code_string(CVAL_ERROR_NONE), "none");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_INVALID_TYPE), "invalid_type");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_REQUIRED), "required");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_UNKNOWN_FIELD), "unknown_field");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_DUPLICATE_FIELD), "duplicate_field");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_STRING_TOO_SHORT), "string_too_short");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_STRING_FORMAT), "string_format");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_INT_MULTIPLE), "int_multiple");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_FLOAT_NAN), "float_nan");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_BOOL_NOT_EQUAL), "bool_not_equal");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_NULL_EXPECTED), "null_expected");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_ARRAY_NOT_UNIQUE), "array_not_unique");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_OBJECT_TOO_MANY_FIELDS),
              "object_too_many_fields");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_ENUM_MISMATCH), "enum_mismatch");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_ANY_OF), "any_of");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_NOT_MATCHED), "not_matched");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_CUSTOM), "custom");
    CHECK_STR(cval_error_code_string(CVAL_ERROR_MAX_DEPTH), "max_depth");
    CHECK_STR(cval_error_code_string((cval_error_code_t) 999), "unknown error");
}

static void test_error_formatting(void) {
    cval_error_t error;
    cval_error_init(&error);
    error.code = CVAL_ERROR_STRING_TOO_SHORT;
    cval_error_set_message(&error, "string is too short");
    (void) snprintf(error.path, sizeof(error.path), "%s", "user.name");

    char buffer[128];
    size_t required = cval_error_format(&error, buffer, sizeof(buffer));
    CHECK_STR(buffer, "[string_too_short] user.name: string is too short");
    CHECK_UINT(required, strlen(buffer));

    required = cval_error_format(&error, NULL, 0);
    CHECK_UINT(required, strlen(buffer));

    char tiny[8];
    size_t full_length = required;
    required = cval_error_format(&error, tiny, sizeof(tiny));
    CHECK_UINT(required, full_length);
    CHECK_UINT(strlen(tiny), sizeof(tiny) - 1u);
    CHECK_INT(tiny[sizeof(tiny) - 1u], '\0');
    CHECK(memcmp(tiny, "[string", 7) == 0);

    error.path[0] = '\0';
    required = cval_error_format(&error, buffer, sizeof(buffer));
    CHECK_STR(buffer, "[string_too_short] string is too short");
    CHECK_UINT(required, strlen(buffer));

    cval_error_set_message(&error, "");
    required = cval_error_format(&error, buffer, sizeof(buffer));
    CHECK_STR(buffer, "[string_too_short]");
    CHECK_UINT(required, strlen(buffer));

    CHECK_UINT(cval_error_format(NULL, buffer, sizeof(buffer)), 0u);
    CHECK_STR(buffer, "");
    CHECK_UINT(cval_error_format(&error, NULL, 10), strlen("[string_too_short]"));
}

int main(void) {
    RUN_TEST(test_error_initialization_and_setters);
    RUN_TEST(test_error_truncation);
    RUN_TEST(test_error_code_strings);
    RUN_TEST(test_error_formatting);
    return TEST_SUMMARY();
}
