#include <cval/cval.hpp>

#include "test_harness.h"

#include <array>
#include <span>
#include <string_view>

#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202302L, "this test must be compiled as C++23");
#else
static_assert(__cplusplus >= 202302L, "this test must be compiled as C++23");
#endif

static cval::result validate_name(std::string_view text) {
    cval::schema schema(CVAL_SCHEMA_STRING);
    schema.string_min_length(2).string_max_length(16).string_format(CVAL_FORMAT_SLUG).finalize();
    cval_value_t value = cval::make_string(text);
    return schema.validate(value);
}

static void test_cpp23_wrapper_and_standard_library(void) {
    std::array<std::string_view, 4> samples = {"valid-name", "a", "bad name", "another-one"};
    std::span<const std::string_view> view(samples);
    std::size_t valid_count = 0;
    for (std::string_view sample : view) {
        cval::result outcome = validate_name(sample);
        CHECK_STATUS(outcome.status(), CVAL_STATUS_OK);
        valid_count += outcome.valid() ? 1u : 0u;
    }
    CHECK_UINT(valid_count, 2u);

    /* C++23 range-based construction and if/else init statements. */
    cval::schema count(CVAL_SCHEMA_UINT);
    count.uint_range(1, 3).finalize();
    if (cval_value_t value = cval::make_uint(2); count.validate(value).valid()) {
        CHECK(true);
    } else {
        CHECK(false);
    }

    cval::schema text(CVAL_SCHEMA_STRING);
    text.string_equals("abc").finalize();
    cval_value_t bad = cval::make_string("abd");
    if (cval::result outcome = text.validate(bad); !outcome.valid()) {
        CHECK_UINT(outcome.error_count(), 1u);
        CHECK_INT(outcome.error(0)->code, CVAL_ERROR_STRING_NOT_EQUAL);
    } else {
        CHECK(false);
    }
}

int main() {
    RUN_TEST(test_cpp23_wrapper_and_standard_library);
    return TEST_SUMMARY();
}
