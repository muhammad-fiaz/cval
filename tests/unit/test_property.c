#include <cval/cval.h>

#include "test_harness.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#    include <malloc.h>
#endif

/*
 * Deterministic property tests. All inputs come from a fixed-seed PRNG so
 * failures reproduce exactly; no global rand() state is used.
 */

typedef struct property_rng {
    uint64_t state;
} property_rng_t;

static uint32_t property_next(property_rng_t *rng) {
    uint64_t x = rng->state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng->state = x;
    return (uint32_t) ((x * UINT64_C(2685821657736338717)) >> 32);
}

static int64_t property_int32(property_rng_t *rng) {
    return (int64_t) (int32_t) property_next(rng);
}

static bool bytes_contains(const char *haystack, size_t haystack_length, const char *needle,
                           size_t needle_length) {
    if (needle_length == 0) {
        return true;
    }
    if (needle_length > haystack_length) {
        return false;
    }
    for (size_t i = 0; i + needle_length <= haystack_length; ++i) {
        if (memcmp(haystack + i, needle, needle_length) == 0) {
            return true;
        }
    }
    return false;
}

static bool errors_equal(const cval_error_t *a, const cval_error_t *b) {
    return a != NULL && b != NULL && a->code == b->code &&
           a->expected_type == b->expected_type && a->actual_type == b->actual_type &&
           a->has_index == b->has_index && a->index == b->index &&
           strcmp(a->field, b->field) == 0 && strcmp(a->path, b->path) == 0 &&
           strcmp(a->message, b->message) == 0 && strcmp(a->constraint, b->constraint) == 0;
}

static void check_results_equal(const cval_result_t *expected, const cval_result_t *actual) {
    CHECK_INT(actual->status, expected->status);
    CHECK_UINT(actual->flags, expected->flags);
    CHECK_UINT(actual->error_count, expected->error_count);
    size_t count = expected->error_count < actual->error_count ? expected->error_count
                                                               : actual->error_count;
    for (size_t i = 0; i < count; ++i) {
        CHECK_MSG(errors_equal(cval_result_error(expected, i), cval_result_error(actual, i)),
                  "errors differ");
    }
}

static const char PROPERTY_ALPHABET[7] = {'a', 'b', 'A', 'B', '\0', '-', '9'};

static void test_random_string_constraints_match_reference(void) {
    property_rng_t rng = {UINT64_C(0x9e3779b97f4a7c15)};
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);

    for (int iteration = 0; iteration < 300; ++iteration) {
        char text[10];
        char prefix[3];
        char suffix[3];
        char needle[3];
        const size_t text_length = (size_t) property_next(&rng) % (sizeof(text) + 1u);
        for (size_t i = 0; i < text_length; ++i) {
            text[i] = PROPERTY_ALPHABET[property_next(&rng) % sizeof(PROPERTY_ALPHABET)];
        }
        const size_t prefix_length = 1u + (size_t) property_next(&rng) % sizeof(prefix);
        const size_t suffix_length = 1u + (size_t) property_next(&rng) % sizeof(suffix);
        const size_t needle_length = 1u + (size_t) property_next(&rng) % sizeof(needle);
        for (size_t i = 0; i < prefix_length; ++i) {
            prefix[i] = PROPERTY_ALPHABET[property_next(&rng) % sizeof(PROPERTY_ALPHABET)];
        }
        for (size_t i = 0; i < suffix_length; ++i) {
            suffix[i] = PROPERTY_ALPHABET[property_next(&rng) % sizeof(PROPERTY_ALPHABET)];
        }
        for (size_t i = 0; i < needle_length; ++i) {
            needle[i] = PROPERTY_ALPHABET[property_next(&rng) % sizeof(PROPERTY_ALPHABET)];
        }
        const size_t min_length = (size_t) property_next(&rng) % 6u;
        size_t max_length = min_length;
        if (max_length < prefix_length) {
            max_length = prefix_length;
        }
        if (max_length < suffix_length) {
            max_length = suffix_length;
        }
        if (max_length < needle_length) {
            max_length = needle_length;
        }
        max_length += (size_t) property_next(&rng) % 6u;

        cval_schema_t *schema = NULL;
        CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_string_min_length(schema, min_length), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_string_max_length(schema, max_length), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_string_starts_with(schema, prefix, prefix_length),
                     CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_string_ends_with(schema, suffix, suffix_length),
                     CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_string_contains(schema, needle, needle_length), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

        const bool expected =
            text_length >= min_length && text_length <= max_length &&
            text_length >= prefix_length && memcmp(text, prefix, prefix_length) == 0 &&
            text_length >= suffix_length &&
            memcmp(text + text_length - suffix_length, suffix, suffix_length) == 0 &&
            bytes_contains(text, text_length, needle, needle_length);

        cval_value_t value = cval_value_string(text, text_length);
        CHECK_STATUS(cval_validate(schema, &value, NULL, &result), CVAL_STATUS_OK);
        CHECK_MSG(cval_result_is_valid(&result) == expected, "random string verdict mismatch");
        cval_schema_destroy(schema);
    }

    cval_result_destroy(&result);
}

static void test_random_integer_bounds_match_reference(void) {
    property_rng_t rng = {UINT64_C(0x243f6a8885a308d3)};
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);

    for (int iteration = 0; iteration < 200; ++iteration) {
        const int64_t first = property_int32(&rng);
        const int64_t second = property_int32(&rng);
        const int64_t low = first < second ? first : second;
        const int64_t high = first < second ? second : first;
        const int64_t forbidden = property_int32(&rng);

        cval_schema_t *schema = NULL;
        CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &schema), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_int_min(schema, low), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_int_max(schema, high), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_int_not_equals(schema, forbidden), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

        const int64_t candidates[5] = {low, high, forbidden, low - 1, high + 1};
        for (size_t c = 0; c < sizeof(candidates) / sizeof(candidates[0]); ++c) {
            const bool expected =
                candidates[c] >= low && candidates[c] <= high && candidates[c] != forbidden;
            cval_value_t value = cval_value_int(candidates[c]);
            CHECK_STATUS(cval_validate(schema, &value, NULL, &result), CVAL_STATUS_OK);
            CHECK_MSG(cval_result_is_valid(&result) == expected, "random int verdict mismatch");
        }
        cval_schema_destroy(schema);
    }

    for (int iteration = 0; iteration < 150; ++iteration) {
        const uint64_t first = property_next(&rng);
        const uint64_t second = property_next(&rng);
        const uint64_t low = first < second ? first : second;
        const uint64_t high = first < second ? second : first;
        const uint64_t forbidden = ((uint64_t) property_next(&rng) << 32) | property_next(&rng);

        cval_schema_t *schema = NULL;
        CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_UINT, NULL, &schema), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_uint_min(schema, low), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_uint_max(schema, high), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_uint_not_equals(schema, forbidden), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

        const uint64_t candidates[5] = {low, high, forbidden, low > 0 ? low - 1u : 0u,
                                        high + 1u};
        for (size_t c = 0; c < sizeof(candidates) / sizeof(candidates[0]); ++c) {
            const bool expected =
                candidates[c] >= low && candidates[c] <= high && candidates[c] != forbidden;
            cval_value_t value = cval_value_uint(candidates[c]);
            CHECK_STATUS(cval_validate(schema, &value, NULL, &result), CVAL_STATUS_OK);
            CHECK_MSG(cval_result_is_valid(&result) == expected, "random uint verdict mismatch");
        }
        cval_schema_destroy(schema);
    }

    cval_result_destroy(&result);
}

static cval_schema_t *build_person_schema(void) {
    cval_schema_t *object = NULL;
    cval_schema_t *name = NULL;
    cval_schema_t *age = NULL;
    cval_schema_t *email = NULL;
    cval_schema_t *tags = NULL;
    cval_schema_t *tag_item = NULL;

    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &object), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &name), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(name, 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_max_length(name, 8), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &age), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_min(age, 18), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_int_max(age, 120), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &email), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_format(email, CVAL_FORMAT_EMAIL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &tag_item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(tag_item, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &tags), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(tags, tag_item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_min_items(tags, 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_unique(tags, true), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(object, "name", name, true, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(object, "age", age, true, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(object, "email", email, true, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_object_add_field(object, "tags", tags, true, NULL),
                 CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(object), CVAL_STATUS_OK);

    cval_schema_destroy(name);
    cval_schema_destroy(age);
    cval_schema_destroy(email);
    cval_schema_destroy(tags);
    cval_schema_destroy(tag_item);
    return object;
}

static cval_schema_t *build_required_fields_schema(size_t field_count) {
    cval_schema_t *object = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &object), CVAL_STATUS_OK);
    for (size_t i = 0; i < field_count; ++i) {
        char name[16];
        (void) snprintf(name, sizeof(name), "f%zu", i);
        cval_schema_t *field = NULL;
        CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &field), CVAL_STATUS_OK);
        CHECK_STATUS(cval_schema_object_add_field(object, name, field, true, NULL),
                     CVAL_STATUS_OK);
        cval_schema_destroy(field);
    }
    CHECK_STATUS(cval_schema_finalize(object), CVAL_STATUS_OK);
    return object;
}

static void test_deterministic_results_and_reuse(void) {
    cval_schema_t *schema = build_person_schema();

    cval_value_t tag_items_values[2] = {cval_value_string("x", 1), cval_value_string("x", 1)};
    cval_value_t tags_value = cval_value_array(tag_items_values, 2);
    cval_value_t name_value = cval_value_string("ab", 2);
    cval_value_t age_value = cval_value_int(17);
    cval_value_t email_value = cval_value_string("bad", 3);
    cval_value_t extra_value = cval_value_int(1);
    cval_field_t invalid_fields[5] = {
        cval_field_make(cval_string_view_cstr("name"), &name_value),
        cval_field_make(cval_string_view_cstr("age"), &age_value),
        cval_field_make(cval_string_view_cstr("email"), &email_value),
        cval_field_make(cval_string_view_cstr("tags"), &tags_value),
        cval_field_make(cval_string_view_cstr("extra"), &extra_value),
    };
    cval_value_t invalid_value = cval_value_object(invalid_fields, 5);
    cval_value_t missing_value = cval_value_object(NULL, 0);
    const cval_value_t inputs[2] = {invalid_value, missing_value};

    cval_result_t recycled;
    CHECK_STATUS(cval_result_init(&recycled, NULL), CVAL_STATUS_OK);

    for (size_t input_index = 0; input_index < 2; ++input_index) {
        cval_result_t fresh;
        CHECK_STATUS(cval_result_init(&fresh, NULL), CVAL_STATUS_OK);
        CHECK_STATUS(cval_validate(schema, &inputs[input_index], NULL, &fresh), CVAL_STATUS_OK);
        CHECK(!cval_result_is_valid(&fresh));
        CHECK_MSG(cval_result_error_count(&fresh) >= (input_index == 0 ? 5u : 4u),
                  "expected multiple errors");

        for (int repeat = 0; repeat < 3; ++repeat) {
            CHECK_STATUS(cval_validate(schema, &inputs[input_index], NULL, &recycled),
                         CVAL_STATUS_OK);
            check_results_equal(&fresh, &recycled);
        }
        cval_result_destroy(&fresh);
    }
    cval_result_destroy(&recycled);

    /* Inputs stay intact: the borrowed token still points at the same byte. */
    CHECK_UINT(tag_items_values[0].as.string.length, 1u);
    CHECK(tag_items_values[0].as.string.data[0] == 'x');
    CHECK_UINT(invalid_fields[0].name.length, 4u);
    cval_schema_destroy(schema);
}

static void test_error_budget_prefix_property(void) {
    cval_schema_t *schema = build_required_fields_schema(5);
    cval_value_t value = cval_value_object(NULL, 0);

    cval_validation_options_t unlimited = cval_validation_options_default();
    unlimited.max_errors = SIZE_MAX;
    cval_result_t full;
    CHECK_STATUS(cval_result_init(&full, NULL), CVAL_STATUS_OK);
    CHECK_STATUS(cval_validate(schema, &value, &unlimited, &full), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&full), 5u);
    CHECK(!cval_result_truncated(&full));

    cval_result_t partial;
    CHECK_STATUS(cval_result_init(&partial, NULL), CVAL_STATUS_OK);

    for (size_t budget = 1; budget <= 7; ++budget) {
        cval_validation_options_t options = cval_validation_options_default();
        options.max_errors = budget;
        CHECK_STATUS(cval_validate(schema, &value, &options, &partial), CVAL_STATUS_OK);
        const size_t expected_count = budget < 5u ? budget : 5u;
        CHECK_UINT(cval_result_error_count(&partial), expected_count);
        CHECK_MSG(cval_result_truncated(&partial) == (budget < 5u),
                  "truncation flag mismatch");
        for (size_t i = 0; i < expected_count; ++i) {
            CHECK_MSG(errors_equal(cval_result_error(&full, i), cval_result_error(&partial, i)),
                      "budgeted errors must match unlimited prefix");
        }
    }

    cval_validation_options_t first = cval_validation_options_default();
    first.error_mode = CVAL_ERROR_MODE_FIRST;
    first.max_errors = 3;
    CHECK_STATUS(cval_validate(schema, &value, &first, &partial), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&partial), 1u);
    CHECK(!cval_result_truncated(&partial));
    CHECK(errors_equal(cval_result_error(&full, 0), cval_result_error(&partial, 0)));

    cval_validation_options_t defaults = cval_validation_options_default();
    CHECK_STATUS(cval_validate(schema, &value, &defaults, &partial), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&partial), 5u);
    CHECK(!cval_result_truncated(&partial));

    cval_result_destroy(&partial);
    cval_result_destroy(&full);
    cval_schema_destroy(schema);
}

static void test_deep_equality_properties(void) {
    property_rng_t rng = {UINT64_C(0xb7e151628aed2a6a)};

    cval_value_t nan_value = cval_value_float(NAN);
    cval_value_t negative_zero = cval_value_float(-0.0);
    cval_value_t positive_zero = cval_value_float(0.0);
    cval_value_t infinity = cval_value_float(INFINITY);
    CHECK(!cval_value_equals(&nan_value, &nan_value));
    CHECK(cval_value_equals(&negative_zero, &positive_zero));
    CHECK(cval_value_equals(&positive_zero, &negative_zero));
    CHECK(cval_value_equals(&infinity, &infinity));
    cval_value_t null_value = cval_value_null();
    cval_value_t int_value = cval_value_int(0);
    CHECK(cval_value_equals(&null_value, &null_value));
    CHECK(!cval_value_equals(&null_value, &int_value));
    CHECK(!cval_value_equals(&null_value, NULL));
    CHECK(cval_value_equals(NULL, NULL));

    cval_value_t one = cval_value_int(1);
    cval_value_t two = cval_value_int(2);
    cval_value_t ascending_items[2] = {one, two};
    cval_value_t descending_items[2] = {two, one};
    cval_value_t ascending = cval_value_array(ascending_items, 2);
    cval_value_t descending = cval_value_array(descending_items, 2);
    CHECK(cval_value_equals(&ascending, &ascending));
    CHECK(!cval_value_equals(&ascending, &descending));

    for (int iteration = 0; iteration < 100; ++iteration) {
        char first_bytes[8];
        char second_bytes[8];
        const size_t length = (size_t) property_next(&rng) % sizeof(first_bytes);
        for (size_t i = 0; i < length; ++i) {
            first_bytes[i] = PROPERTY_ALPHABET[property_next(&rng) % sizeof(PROPERTY_ALPHABET)];
            second_bytes[i] = first_bytes[i];
        }
        cval_value_t first_string = cval_value_string(first_bytes, length);
        cval_value_t second_string = cval_value_string(second_bytes, length);
        CHECK(cval_value_equals(&first_string, &second_string));
        CHECK(cval_value_equals(&second_string, &first_string));
        if (length > 0) {
            second_bytes[length - 1] = (char) (second_bytes[length - 1] ^ 0x5a);
            cval_value_t changed_string = cval_value_string(second_bytes, length);
            CHECK(!cval_value_equals(&first_string, &changed_string));
        }
        if (length < sizeof(first_bytes)) {
            cval_value_t shorter_string = cval_value_string(first_bytes, length + 1u);
            CHECK(!cval_value_equals(&first_string, &shorter_string));
        }

        const char *const names[4] = {"a", "b", "c", "d"};
        int64_t raw_values[4];
        int64_t changed_raw[4];
        cval_value_t values[4];
        cval_value_t changed_values[4];
        for (size_t i = 0; i < 4; ++i) {
            raw_values[i] = property_int32(&rng);
            changed_raw[i] = raw_values[i];
            values[i] = cval_value_int(raw_values[i]);
        }
        changed_raw[0] += 1;
        for (size_t i = 0; i < 4; ++i) {
            changed_values[i] = cval_value_int(changed_raw[i]);
        }

        const bool reverse = (property_next(&rng) & 1u) != 0;
        const size_t shift = (size_t) property_next(&rng) % 4u;
        cval_field_t original_fields[4];
        cval_field_t permuted_fields[4];
        cval_field_t changed_fields[4];
        for (size_t i = 0; i < 4; ++i) {
            original_fields[i] =
                cval_field_make(cval_string_view_cstr(names[i]), &values[i]);
            size_t source = reverse ? 3u - i : i;
            source = (source + shift) % 4u;
            permuted_fields[i] = cval_field_make(cval_string_view_cstr(names[source]),
                                                 &values[source]);
            changed_fields[i] = cval_field_make(cval_string_view_cstr(names[source]),
                                                &changed_values[source]);
        }
        cval_value_t original = cval_value_object(original_fields, 4);
        cval_value_t permuted = cval_value_object(permuted_fields, 4);
        cval_value_t changed = cval_value_object(changed_fields, 4);
        CHECK(cval_value_equals(&original, &permuted));
        CHECK(cval_value_equals(&permuted, &original));
        CHECK(!cval_value_equals(&original, &changed));

        cval_field_t duplicate_fields[2] = {
            cval_field_make(cval_string_view_cstr("x"), &one),
            cval_field_make(cval_string_view_cstr("x"), &two),
        };
        cval_value_t duplicate = cval_value_object(duplicate_fields, 2);
        CHECK(!cval_value_equals(&duplicate, &duplicate));
        cval_field_t unique_fields[1] = {
            cval_field_make(cval_string_view_cstr("x"), &one),
        };
        cval_value_t unique = cval_value_object(unique_fields, 1);
        CHECK(!cval_value_equals(&duplicate, &unique));
    }

    cval_value_t none_value;
    memset(&none_value, 0, sizeof(none_value));
    CHECK(cval_value_equals(&none_value, &none_value));
    CHECK(!cval_value_equals(&none_value, &null_value));
}

static void test_array_unique_matches_pairwise_equality(void) {
    property_rng_t rng = {UINT64_C(0x13198a2e03707344)};
    cval_schema_t *array = NULL;
    cval_schema_t *item = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &array), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_INT, NULL, &item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_set_items(array, item), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_array_unique(array, true), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(array), CVAL_STATUS_OK);
    cval_schema_destroy(item);

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);

    for (int iteration = 0; iteration < 250; ++iteration) {
        const size_t count = (size_t) property_next(&rng) % 8u;
        cval_value_t items[8];
        for (size_t i = 0; i < count; ++i) {
            items[i] = cval_value_int((int64_t) (property_next(&rng) % 5u));
        }
        size_t duplicate_count = 0;
        for (size_t i = 0; i < count; ++i) {
            for (size_t j = 0; j < i; ++j) {
                if (cval_value_equals(&items[i], &items[j])) {
                    duplicate_count++;
                    break;
                }
            }
        }
        const bool unique = duplicate_count == 0;
        cval_value_t value = cval_value_array(items, count);
        CHECK_STATUS(cval_validate(array, &value, NULL, &result), CVAL_STATUS_OK);
        CHECK_MSG(cval_result_is_valid(&result) == unique, "array unique verdict mismatch");
        if (!unique) {
            CHECK_UINT(cval_result_error_count(&result), duplicate_count);
            for (size_t i = 0; i < cval_result_error_count(&result); ++i) {
                CHECK_INT(cval_result_error(&result, i)->code, CVAL_ERROR_ARRAY_NOT_UNIQUE);
            }
        }
    }

    cval_result_destroy(&result);
    cval_schema_destroy(array);
}

typedef struct property_allocator_state {
    size_t alloc_calls;
    size_t free_calls;
    size_t live_blocks;
    size_t mismatches;
    void *pointers[8];
    size_t sizes[8];
    size_t alignments[8];
} property_allocator_state_t;

static void property_record(property_allocator_state_t *state, void *pointer, size_t size,
                            size_t alignment) {
    for (size_t i = 0; i < 8; ++i) {
        if (state->pointers[i] == NULL) {
            state->pointers[i] = pointer;
            state->sizes[i] = size;
            state->alignments[i] = alignment;
            return;
        }
    }
    state->mismatches++;
}

static void *property_alloc(void *user_data, size_t size, size_t alignment) {
    property_allocator_state_t *state = (property_allocator_state_t *) user_data;
    state->alloc_calls++;
    void *pointer = NULL;
#if defined(_MSC_VER)
    pointer = _aligned_malloc(size, alignment);
#else
    if (posix_memalign(&pointer, alignment, size) != 0) {
        pointer = NULL;
    }
#endif
    if (pointer != NULL) {
        state->live_blocks++;
        property_record(state, pointer, size, alignment);
    }
    return pointer;
}

static void property_free(void *user_data, void *pointer, size_t size, size_t alignment) {
    property_allocator_state_t *state = (property_allocator_state_t *) user_data;
    if (pointer == NULL) {
        if (size != 0) {
            state->mismatches++;
        }
        return;
    }
    bool found = false;
    for (size_t i = 0; i < 8; ++i) {
        if (state->pointers[i] == pointer) {
            if (state->sizes[i] != size || state->alignments[i] != alignment) {
                state->mismatches++;
            }
            state->pointers[i] = NULL;
            found = true;
            break;
        }
    }
    if (!found) {
        state->mismatches++;
    }
    state->free_calls++;
    if (state->live_blocks > 0) {
        state->live_blocks--;
    }
#if defined(_MSC_VER)
    _aligned_free(pointer);
#else
    free(pointer);
#endif
}

static void test_error_storage_allocation_budget(void) {
    cval_schema_t *schema = build_required_fields_schema(5);
    cval_value_t value = cval_value_object(NULL, 0);

    property_allocator_state_t state;
    memset(&state, 0, sizeof(state));
    cval_allocator_t allocator;
    allocator.user_data = &state;
    allocator.alloc = property_alloc;
    allocator.free = property_free;

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, &allocator), CVAL_STATUS_OK);

    cval_validation_options_t first = cval_validation_options_default();
    first.error_mode = CVAL_ERROR_MODE_FIRST;
    CHECK_STATUS(cval_validate(schema, &value, &first, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_UINT(state.alloc_calls, 0u);

    cval_validation_options_t one = cval_validation_options_default();
    one.max_errors = 1;
    CHECK_STATUS(cval_validate(schema, &value, &one, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK(cval_result_truncated(&result));
    CHECK_UINT(state.alloc_calls, 0u);

    cval_validation_options_t four = cval_validation_options_default();
    four.max_errors = 4;
    CHECK_STATUS(cval_validate(schema, &value, &four, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 4u);
    CHECK(cval_result_truncated(&result));
    CHECK_UINT(state.alloc_calls, 1u);
    CHECK_UINT(state.live_blocks, 1u);

    /* A second run with the same budget reuses the retained array capacity. */
    CHECK_STATUS(cval_validate(schema, &value, &four, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 4u);
    CHECK_UINT(state.alloc_calls, 1u);

    cval_result_destroy(&result);
    CHECK_UINT(state.free_calls, state.alloc_calls);
    CHECK_UINT(state.live_blocks, 0u);
    CHECK_UINT(state.mismatches, 0u);
    cval_schema_destroy(schema);
}

int main(void) {
    RUN_TEST(test_random_string_constraints_match_reference);
    RUN_TEST(test_random_integer_bounds_match_reference);
    RUN_TEST(test_deterministic_results_and_reuse);
    RUN_TEST(test_error_budget_prefix_property);
    RUN_TEST(test_deep_equality_properties);
    RUN_TEST(test_array_unique_matches_pairwise_equality);
    RUN_TEST(test_error_storage_allocation_budget);
    return TEST_SUMMARY();
}
