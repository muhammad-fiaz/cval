/*
 * CVAL C++ example: fluent builders, RAII ownership, and error handling.
 */

#include <cval/cval.hpp>

#include <iostream>
#include <string>

int main() {
    cval::schema name(CVAL_SCHEMA_STRING);
    name.string_min_length(1).string_max_length(60);

    cval::schema age(CVAL_SCHEMA_INT);
    age.int_range(0, 150);

    cval::schema tags(CVAL_SCHEMA_ARRAY);
    cval::schema tag(CVAL_SCHEMA_STRING);
    tag.string_min_length(1).string_max_length(20);
    tags.array_set_items(tag).array_max_items(4).array_unique();

    cval::schema person(CVAL_SCHEMA_OBJECT);
    person.set_name("person")
        .set_description("C++ wrapper example schema")
        .object_add_field("name", name, true)
        .object_add_field("age", age, false)
        .object_add_field("tags", tags, false)
        .object_unknown_fields(CVAL_UNKNOWN_FIELD_ALLOW)
        .finalize();

    cval_value_t name_value = cval::make_string("Lin");
    cval_value_t age_value = cval::make_int(29);
    cval_value_t tag_values[2] = {cval::make_string("c"), cval::make_string("c++")};
    cval_value_t tags_value = cval::make_array(tag_values, 2);
    cval_field_t fields[3] = {
        cval_field_make(cval_string_view_cstr("name"), &name_value),
        cval_field_make(cval_string_view_cstr("age"), &age_value),
        cval_field_make(cval_string_view_cstr("tags"), &tags_value),
    };
    cval_value_t valid_person = cval::make_object(fields, 3);

    cval::result ok = person.validate(valid_person);
    std::cout << "valid person: " << (ok.valid() ? "valid" : "invalid") << '\n';

    cval_value_t empty_name = cval::make_string("");
    cval_value_t too_old = cval::make_int(200);
    cval_field_t bad_fields[2] = {
        cval_field_make(cval_string_view_cstr("name"), &empty_name),
        cval_field_make(cval_string_view_cstr("age"), &too_old),
    };
    cval_value_t invalid_person = cval::make_object(bad_fields, 2);

    try {
        (void) person.validate_or_throw(invalid_person);
        std::cout << "unexpected success\n";
        return 1;
    } catch (const cval::validation_error &error) {
        std::cout << error.what() << '\n';
    }

    /* Custom callables can capture ordinary C++ state. */
    int threshold = 10;
    cval::schema even_over_threshold = cval::schema::custom(
        [threshold](const cval_value_t &value, const cval_validation_context_t &,
                    cval_error_t &error) -> cval_status_t {
            if (value.type != CVAL_TYPE_INT || value.as.integer <= threshold) {
                cval_error_set_message(&error, "value must be an integer above the threshold");
                cval_error_set_constraint(&error, "threshold");
                return CVAL_STATUS_VALIDATION_FAILED;
            }
            if (value.as.integer % 2 != 0) {
                cval_error_set_message(&error, "value must be even");
                return CVAL_STATUS_VALIDATION_FAILED;
            }
            return CVAL_STATUS_OK;
        });
    even_over_threshold.finalize();
    cval_value_t sample = cval::make_int(12);
    std::cout << "custom check: "
              << (even_over_threshold.validate(sample).valid() ? "valid" : "invalid") << '\n';
    return 0;
}
