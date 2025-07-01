#include <cval/cval.hpp>

#include "test_harness.h"

#include <string>

static_assert(CVAL_CPP_HAS_EXCEPTIONS == 0,
              "this test must be compiled with C++ exceptions disabled");

static void test_validation_without_exceptions(void) {
    cval::schema name(CVAL_SCHEMA_STRING);
    name.set_name("name").string_min_length(2).string_max_length(10).finalize();

    cval_value_t ok = cval::make_string("Ada");
    cval::result accepted = name.validate(ok);
    CHECK(accepted.valid());
    CHECK_STATUS(accepted.status(), CVAL_STATUS_OK);

    cval_value_t bad = cval::make_string("A");
    cval::result rejected = name.validate(bad);
    CHECK(!rejected.valid());
    CHECK_STATUS(rejected.status(), CVAL_STATUS_OK);
    CHECK_UINT(rejected.error_count(), 1u);
    CHECK_STR(rejected.error(0)->path, "");
    CHECK_INT(rejected.error(0)->code, CVAL_ERROR_STRING_TOO_SHORT);

    /* Non-throwing helpers remain available. */
    CHECK(name.finalized());
    CHECK_INT(name.type(), CVAL_SCHEMA_STRING);
    CHECK_STR(name.name().data(), "name");
    CHECK_UINT(rejected.format().size() > 0 ? 1u : 0u, 1u);
}

static void test_validate_or_throw_succeeds_when_valid(void) {
    cval::schema value(CVAL_SCHEMA_INT);
    value.int_range(0, 10).finalize();
    cval_value_t sample = cval::make_int(5);
    cval::result outcome = value.validate_or_throw(sample);
    CHECK(outcome.valid());
}

static cval_status_t even_callable(const cval_value_t &value,
                                   const cval_validation_context_t &,
                                   cval_error_t &error) {
    if (value.type != CVAL_TYPE_INT || value.as.integer % 2 != 0) {
        cval_error_set_message(&error, "even integer required");
        return CVAL_STATUS_VALIDATION_FAILED;
    }
    return CVAL_STATUS_OK;
}

static void test_custom_callable_without_exceptions(void) {
    cval::schema even = cval::schema::custom(even_callable);
    even.finalize();
    cval_value_t good = cval::make_int(4);
    cval_value_t bad = cval::make_int(5);
    CHECK(even.validate(good).valid());
    cval::result failed = even.validate(bad);
    CHECK_UINT(failed.error_count(), 1u);
    CHECK_STR(failed.error(0)->message, "even integer required");
}

int main() {
    RUN_TEST(test_validation_without_exceptions);
    RUN_TEST(test_validate_or_throw_succeeds_when_valid);
    RUN_TEST(test_custom_callable_without_exceptions);
    return TEST_SUMMARY();
}
