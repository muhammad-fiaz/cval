#include <cval/cval.hpp>

#include "test_harness.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

static_assert(!std::is_copy_constructible_v<cval::schema>);
static_assert(!std::is_copy_assignable_v<cval::schema>);
static_assert(std::is_move_constructible_v<cval::schema>);
static_assert(std::is_move_assignable_v<cval::schema>);
static_assert(!std::is_copy_constructible_v<cval::result>);
static_assert(!std::is_copy_assignable_v<cval::result>);
static_assert(std::is_move_constructible_v<cval::result>);
static_assert(std::is_move_assignable_v<cval::result>);
static_assert(noexcept(std::declval<const cval::schema &>().validate(
    std::declval<const cval_value_t &>())));

static void test_schema_builders_and_validation(void) {
    cval::schema name(CVAL_SCHEMA_STRING);
    name.set_name("name").string_min_length(2).string_max_length(20);
    cval::schema age(CVAL_SCHEMA_INT);
    age.int_range(0, 150);

    cval::schema person(CVAL_SCHEMA_OBJECT);
    person.set_description("person").object_add_field("name", name, true)
        .object_add_field("age", age, false)
        .object_unknown_fields(CVAL_UNKNOWN_FIELD_ALLOW)
        .object_duplicate_fields(CVAL_DUPLICATE_FIELD_LAST);
    person.finalize();
    CHECK(person.finalized());
    CHECK_INT(person.type(), CVAL_SCHEMA_OBJECT);
    CHECK_INT(person.expected_type(), CVAL_TYPE_OBJECT);
    CHECK_STR(person.name().data(), "");
    CHECK_STR(person.description().data(), "person");

    cval_value_t name_value = cval::make_string("Ada");
    cval_value_t age_value = cval::make_int(36);
    cval_field_t fields[2] = {
        cval_field_make(cval_string_view_cstr("name"), &name_value),
        cval_field_make(cval_string_view_cstr("age"), &age_value),
    };
    cval_value_t valid = cval::make_object(fields, 2);
    cval::result ok = person.validate(valid);
    CHECK(ok.valid());
    CHECK(static_cast<bool>(ok));
    CHECK_STATUS(ok.status(), CVAL_STATUS_OK);
    CHECK_UINT(ok.error_count(), 0u);
    CHECK(!ok.truncated());
    CHECK_STR(ok.format().c_str(), "");

    cval_value_t bad_name = cval::make_string("A");
    cval_value_t bad_age = cval::make_int(200);
    cval_field_t bad_fields[2] = {
        cval_field_make(cval_string_view_cstr("name"), &bad_name),
        cval_field_make(cval_string_view_cstr("age"), &bad_age),
    };
    cval_value_t invalid = cval::make_object(bad_fields, 2);
    cval::result bad = person.validate(invalid);
    CHECK(!bad.valid());
    CHECK_STATUS(bad.status(), CVAL_STATUS_OK);
    CHECK_UINT(bad.error_count(), 2u);
    CHECK(bad.error(0) != nullptr);
    CHECK_STR(bad.error(0)->path, "name");
    CHECK_INT(bad.error(0)->code, CVAL_ERROR_STRING_TOO_SHORT);
    CHECK_STR(bad.error(1)->path, "age");
    CHECK_INT(bad.error(1)->code, CVAL_ERROR_INT_TOO_LARGE);
    CHECK(bad.error(2) == nullptr);
    std::string formatted = bad.format();
    CHECK(formatted.find("[string_too_short] name") != std::string::npos);
    CHECK(formatted.find("[int_too_large] age") != std::string::npos);

    bool threw = false;
    try {
        (void) person.validate_or_throw(invalid);
    } catch (const cval::validation_error &error) {
        threw = true;
        CHECK_UINT(error.errors().error_count(), 2u);
        CHECK_STATUS(error.status(), CVAL_STATUS_OK);
        CHECK(std::string(error.what()).find("validation failed") != std::string::npos);
    }
    CHECK(threw);

    cval::result accepted = person.validate_or_throw(valid);
    CHECK(accepted.valid());

    /* Options are forwarded. */
    cval_validation_options_t options = cval_validation_options_default();
    options.error_mode = CVAL_ERROR_MODE_FIRST;
    cval::result first = person.validate(invalid, &options);
    CHECK_UINT(first.error_count(), 1u);
}

static void test_schema_kinds_and_builders(void) {
    cval::schema string_schema(CVAL_SCHEMA_STRING);
    string_schema.string_equals("abc")
        .string_starts_with("a")
        .string_ends_with("c")
        .string_contains("b")
        .finalize();
    CHECK(string_schema.validate(cval::make_string("abc")).valid());

    cval::schema enumeration = cval::schema::enumeration(CVAL_TYPE_STRING);
    enumeration.enum_add_string("red").enum_add_string("blue").finalize();
    CHECK(enumeration.validate(cval::make_string("red")).valid());
    CHECK(!enumeration.validate(cval::make_string("green")).valid());

    cval::schema integer(CVAL_SCHEMA_INT);
    integer.int_min(-10)
        .int_max(10)
        .int_exclusive_min(-10)
        .int_exclusive_max(10)
        .int_not_equals(0)
        .int_multiple_of(2)
        .finalize();
    CHECK(integer.validate(cval::make_int(4)).valid());
    CHECK(!integer.validate(cval::make_int(0)).valid());

    cval::schema unsigned_schema(CVAL_SCHEMA_UINT);
    unsigned_schema.uint_range(1, 100).uint_non_zero().uint_multiple_of(5).finalize();
    CHECK(unsigned_schema.validate(cval::make_uint(25)).valid());
    CHECK(!unsigned_schema.validate(cval::make_uint(3)).valid());

    cval::schema floating(CVAL_SCHEMA_FLOAT);
    floating.float_range(-1.0, 1.0)
        .float_positive()
        .float_finite()
        .float_allow_nan(false)
        .float_equals(0.5, 0.25)
        .finalize();
    CHECK(floating.validate(cval::make_float(0.6)).valid());
    CHECK(!floating.validate(cval::make_float(-0.5)).valid());

    cval::schema boolean(CVAL_SCHEMA_BOOLEAN);
    boolean.boolean_equals(true).finalize();
    CHECK(boolean.validate(cval::make_bool(true)).valid());
    CHECK(!boolean.validate(cval::make_bool(false)).valid());

    cval::schema null_schema(CVAL_SCHEMA_NULL);
    null_schema.finalize();
    CHECK(null_schema.validate(cval::make_null()).valid());

    cval::schema item(CVAL_SCHEMA_STRING);
    item.string_min_length(1);
    cval::schema array(CVAL_SCHEMA_ARRAY);
    array.array_set_items(item).array_min_items(1).array_max_items(3).array_unique().finalize();
    cval_value_t items[2] = {cval::make_string("x"), cval::make_string("y")};
    cval_value_t array_value = cval::make_array(items, 2);
    CHECK(array.validate(array_value).valid());

    cval::schema all(CVAL_SCHEMA_ALL_OF);
    all.all_of_add(item).finalize();
    CHECK(all.validate(cval::make_string("ok")).valid());

    cval::schema any(CVAL_SCHEMA_ANY_OF);
    any.any_of_add(item).finalize();
    CHECK(any.validate(cval::make_string("ok")).valid());

    cval::schema none(CVAL_SCHEMA_NOT);
    cval::schema forbidden(CVAL_SCHEMA_STRING);
    forbidden.string_equals("bad").finalize();
    none.not_set(forbidden).finalize();
    CHECK(none.validate(cval::make_string("good")).valid());
    CHECK(!none.validate(cval::make_string("bad")).valid());

    cval::schema condition(CVAL_SCHEMA_INT);
    condition.int_min(0).finalize();
    cval::schema then_schema(CVAL_SCHEMA_INT);
    then_schema.int_multiple_of(2).finalize();
    cval::schema conditional(CVAL_SCHEMA_CONDITIONAL);
    conditional.conditional_set_if(condition)
        .conditional_set_then(then_schema)
        .finalize();
    CHECK(conditional.validate(cval::make_int(4)).valid());
    CHECK(!conditional.validate(cval::make_int(3)).valid());
    CHECK(conditional.validate(cval::make_int(-3)).valid());
}

static void test_custom_callable_and_exceptions(void) {
    int calls = 0;
    cval::schema custom = cval::schema::custom(
        [&calls](const cval_value_t &value, const cval_validation_context_t &context,
                 cval_error_t &error) -> cval_status_t {
            calls++;
            if (value.type != CVAL_TYPE_INT) {
                cval_error_set_message(&error, "int required");
                return CVAL_STATUS_VALIDATION_FAILED;
            }
            if (value.as.integer % 2 != 0) {
                cval_error_set_message(&error, "even required");
                return CVAL_STATUS_VALIDATION_FAILED;
            }
            if (context.struct_size != sizeof(cval_validation_context_t)) {
                return CVAL_STATUS_INTERNAL;
            }
            return CVAL_STATUS_OK;
        });
    custom.finalize();
    CHECK(custom.validate(cval::make_int(2)).valid());
    cval::result odd = custom.validate(cval::make_int(3));
    CHECK_UINT(odd.error_count(), 1u);
    CHECK_STR(odd.error(0)->message, "even required");
    CHECK_INT(odd.error(0)->code, CVAL_ERROR_CUSTOM);
    CHECK_INT(calls, 2);

    /* A C++ exception escaping a callback must not cross the C ABI. */
    cval::schema throwing = cval::schema::custom(
        [](const cval_value_t &, const cval_validation_context_t &, cval_error_t &)
            -> cval_status_t { throw std::runtime_error("boom"); });
    throwing.finalize();
    cval::result failed = throwing.validate(cval::make_int(1));
    CHECK_STATUS(failed.status(), CVAL_STATUS_INTERNAL);
    CHECK(!failed.valid());

    /* A callback returning an operational status propagates it. */
    cval::schema aborting = cval::schema::custom(
        [](const cval_value_t &, const cval_validation_context_t &, cval_error_t &)
            -> cval_status_t { return CVAL_STATUS_LIMIT_EXCEEDED; });
    aborting.finalize();
    cval::result aborted = aborting.validate(cval::make_int(1));
    CHECK_STATUS(aborted.status(), CVAL_STATUS_LIMIT_EXCEEDED);
    CHECK(!aborted.valid());

    /* validate_or_throw throws on operational statuses too. */
    bool threw = false;
    try {
        (void) aborting.validate_or_throw(cval::make_int(1));
    } catch (const cval::validation_error &error) {
        threw = true;
        CHECK_STATUS(error.status(), CVAL_STATUS_LIMIT_EXCEEDED);
    }
    CHECK(threw);
}

static void test_move_semantics_and_errors(void) {
    cval::schema original(CVAL_SCHEMA_STRING);
    original.string_min_length(3).finalize();
    cval::schema moved(std::move(original));
    CHECK(original.native() == nullptr);
    CHECK(moved.native() != nullptr);
    CHECK(moved.validate(cval::make_string("abc")).valid());

    cval::schema target(CVAL_SCHEMA_INT);
    target = std::move(moved);
    CHECK(moved.native() == nullptr);
    CHECK(target.validate(cval::make_string("abc")).valid());

    cval::result source;
    cval_value_t bad = cval::make_string("a");
    cval_status_t status = cval_validate(target.native(), &bad, nullptr, source.native());
    CHECK_STATUS(status, CVAL_STATUS_OK);
    CHECK(!source.valid());
    cval::result destination;
    destination = std::move(source);
    CHECK(destination.error_count() == 1u);
    CHECK_STR(destination.error(0)->constraint, "min_length=3");
    cval::result other(std::move(destination));
    CHECK(other.error_count() == 1u);

    /* Builder failures throw when exceptions are enabled. */
    bool threw = false;
    try {
        cval::schema wrong(CVAL_SCHEMA_STRING);
        wrong.int_min(1);
    } catch (const std::runtime_error &) {
        threw = true;
    }
    CHECK(threw);
}

int main() {
    RUN_TEST(test_schema_builders_and_validation);
    RUN_TEST(test_schema_kinds_and_builders);
    RUN_TEST(test_custom_callable_and_exceptions);
    RUN_TEST(test_move_semantics_and_errors);
    return TEST_SUMMARY();
}
