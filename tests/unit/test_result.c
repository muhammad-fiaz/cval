#include <cval/cval.h>

#include "test_harness.h"

#include <stdlib.h>
#include <string.h>

static cval_error_t make_error(cval_error_code_t code, const char *message) {
    cval_error_t error;
    cval_error_init(&error);
    error.code = code;
    cval_error_set_message(&error, message);
    return error;
}

static void test_result_initialization(void) {
    CHECK_STATUS(cval_result_init(NULL, NULL), CVAL_STATUS_INVALID_ARGUMENT);

    cval_allocator_t invalid = {0};
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, &invalid), CVAL_STATUS_INVALID_ARGUMENT);

    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    CHECK(cval_result_is_valid(&result));
    CHECK_STATUS(cval_result_status(&result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 0u);
    CHECK(cval_result_error(&result, 0) == NULL);
    CHECK(!cval_result_truncated(&result));
    CHECK(result.errors == NULL);
    cval_result_destroy(&result);

    CHECK(!cval_result_is_valid(NULL));
    CHECK_STATUS(cval_result_status(NULL), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_UINT(cval_result_error_count(NULL), 0u);
    CHECK(cval_result_error(NULL, 0) == NULL);
    CHECK(!cval_result_truncated(NULL));
    cval_result_reset(NULL);
    cval_result_destroy(NULL);
    cval_result_set_status(NULL, CVAL_STATUS_INTERNAL);

    memset(&result, 0, sizeof(result));
    cval_result_destroy(&result);
    cval_result_destroy(&result);
}

static void test_result_error_storage(void) {
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    result.max_errors = SIZE_MAX;
    CHECK_STATUS(cval_result_add_error(NULL, NULL), CVAL_STATUS_INVALID_ARGUMENT);
    cval_error_t error = make_error(CVAL_ERROR_REQUIRED, "missing");
    CHECK_STATUS(cval_result_add_error(&result, NULL), CVAL_STATUS_INVALID_ARGUMENT);

    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    CHECK(!cval_result_is_valid(&result));
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK(result.errors == NULL);
    CHECK_STR(cval_result_error(&result, 0)->message, "missing");
    CHECK(cval_result_error(&result, 1) == NULL);

    error = make_error(CVAL_ERROR_INVALID_TYPE, "wrong");
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    CHECK(result.errors != NULL);
    CHECK_UINT(cval_result_error_count(&result), 2u);
    CHECK_STR(cval_result_error(&result, 0)->message, "missing");
    CHECK_STR(cval_result_error(&result, 1)->message, "wrong");
    CHECK_INT(cval_result_error(&result, 1)->code, CVAL_ERROR_INVALID_TYPE);

    for (int i = 0; i < 20; ++i) {
        error = make_error(CVAL_ERROR_CUSTOM, "custom");
        CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    }
    CHECK_UINT(cval_result_error_count(&result), 22u);
    CHECK_STR(cval_result_error(&result, 21)->message, "custom");

    /* Reset keeps the allocated array capacity. */
    cval_error_t *storage = result.errors;
    size_t capacity = result.error_capacity;
    cval_result_reset(&result);
    CHECK(result.errors == storage);
    CHECK_UINT(result.error_capacity, capacity);
    CHECK_UINT(cval_result_error_count(&result), 0u);
    CHECK(cval_result_is_valid(&result));
    CHECK_STR(result.first_error.message, "");

    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    CHECK(result.errors != NULL);
    CHECK_STR(cval_result_error(&result, 0)->message, "custom");
    cval_result_destroy(&result);
    CHECK(result.errors == NULL);
    CHECK_UINT(result.error_count, 0u);
}

static void test_result_limits_and_truncation(void) {
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    result.max_errors = 2;
    cval_error_t error = make_error(CVAL_ERROR_CUSTOM, "one");
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    error = make_error(CVAL_ERROR_CUSTOM, "two");
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    error = make_error(CVAL_ERROR_CUSTOM, "three");
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_LIMIT_EXCEEDED);
    CHECK(cval_result_truncated(&result));
    CHECK_UINT(cval_result_error_count(&result), 2u);
    CHECK_STR(cval_result_error(&result, 1)->message, "two");
    cval_result_destroy(&result);

    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    result.max_errors = 1;
    error = make_error(CVAL_ERROR_CUSTOM, "first");
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_LIMIT_EXCEEDED);
    CHECK(cval_result_truncated(&result));
    CHECK_STR(cval_result_error(&result, 0)->message, "first");
    cval_result_destroy(&result);

    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    result.max_errors = SIZE_MAX;
    for (int i = 0; i < 100; ++i) {
        error = make_error(CVAL_ERROR_CUSTOM, "unlimited");
        CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    }
    CHECK_UINT(cval_result_error_count(&result), 100u);
    CHECK(!cval_result_truncated(&result));
    cval_result_destroy(&result);
}

static void test_result_move(void) {
    cval_result_t source;
    CHECK_STATUS(cval_result_init(&source, NULL), CVAL_STATUS_OK);
    cval_error_t error = make_error(CVAL_ERROR_CUSTOM, "a");
    CHECK_STATUS(cval_result_add_error(&source, &error), CVAL_STATUS_OK);
    error = make_error(CVAL_ERROR_CUSTOM, "b");
    CHECK_STATUS(cval_result_add_error(&source, &error), CVAL_STATUS_OK);
    cval_error_t *storage = source.errors;
    CHECK(storage != NULL);

    cval_result_t destination;
    memset(&destination, 0xCD, sizeof(destination));
    CHECK_STATUS(cval_result_move(NULL, &source), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_result_move(&destination, NULL), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_result_move(&source, &source), CVAL_STATUS_INVALID_ARGUMENT);
    CHECK_STATUS(cval_result_move(&destination, &source), CVAL_STATUS_OK);
    CHECK(destination.errors == storage);
    CHECK_UINT(destination.error_count, 2u);
    CHECK_STR(cval_result_error(&destination, 1)->message, "b");
    CHECK(source.errors == NULL);
    CHECK_UINT(source.error_count, 0u);
    CHECK(cval_result_is_valid(&source));
    CHECK_UINT(source.max_errors, CVAL_DEFAULT_MAX_ERRORS);
    CHECK(source.allocator.alloc != NULL);
    cval_result_destroy(&source);
    cval_result_destroy(&destination);
}

static void test_result_formatting(void) {
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    char buffer[256];
    CHECK_UINT(cval_result_format(&result, buffer, sizeof(buffer)), 0u);
    CHECK_STR(buffer, "");

    cval_error_t error = make_error(CVAL_ERROR_REQUIRED, "missing field");
    (void) snprintf(error.path, sizeof(error.path), "%s", "user.name");
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    error = make_error(CVAL_ERROR_INVALID_TYPE, "wrong type");
    (void) snprintf(error.path, sizeof(error.path), "%s", "items[2]");
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);

    size_t required = cval_result_format(&result, buffer, sizeof(buffer));
    const char *expected =
        "[required] user.name: missing field\n[invalid_type] items[2]: wrong type";
    CHECK_STR(buffer, expected);
    CHECK_UINT(required, strlen(expected));
    CHECK_UINT(cval_result_format(&result, NULL, 0), strlen(expected));

    char small[20];
    required = cval_result_format(&result, small, sizeof(small));
    CHECK_UINT(required, strlen(expected));
    CHECK_UINT(strlen(small), sizeof(small) - 1u);
    CHECK_INT(small[sizeof(small) - 1u], '\0');
    CHECK(memcmp(small, "[required] user.na", 18) == 0);

    char exact[24];
    required = cval_result_format(&result, exact, 24);
    CHECK_UINT(required, strlen(expected));
    CHECK_UINT(strlen(exact), 23u);
    CHECK(exact[23] == '\0');

    CHECK_UINT(cval_result_format(NULL, buffer, sizeof(buffer)), 0u);
    CHECK_STR(buffer, "");
    cval_result_destroy(&result);
}

int main(void) {
    RUN_TEST(test_result_initialization);
    RUN_TEST(test_result_error_storage);
    RUN_TEST(test_result_limits_and_truncation);
    RUN_TEST(test_result_move);
    RUN_TEST(test_result_formatting);
    return TEST_SUMMARY();
}
