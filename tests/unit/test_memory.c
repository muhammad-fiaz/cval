#include <cval/cval.h>

#include "test_harness.h"

#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#    include <malloc.h>
#endif

#define MAX_RECORDS 512

typedef struct allocation_record {
    void *pointer;
    size_t size;
    size_t alignment;
} allocation_record_t;

typedef struct tracking_allocator {
    size_t calls;
    size_t fail_on_call;
    size_t allocations;
    size_t frees;
    size_t live_bytes;
    size_t mismatches;
    size_t live_blocks;
    allocation_record_t records[MAX_RECORDS];
} tracking_allocator_t;

static void record_allocation(tracking_allocator_t *state, void *pointer, size_t size,
                              size_t alignment) {
    for (size_t i = 0; i < MAX_RECORDS; ++i) {
        if (state->records[i].pointer == NULL) {
            state->records[i].pointer = pointer;
            state->records[i].size = size;
            state->records[i].alignment = alignment;
            return;
        }
    }
    state->mismatches++;
}

static void *track_alloc(void *user_data, size_t size, size_t alignment) {
    tracking_allocator_t *state = (tracking_allocator_t *) user_data;
    state->calls++;
    if (state->fail_on_call != 0 && state->calls == state->fail_on_call) {
        return NULL;
    }
    void *pointer = NULL;
#if defined(_MSC_VER)
    pointer = _aligned_malloc(size, alignment);
#else
    if (posix_memalign(&pointer, alignment, size) != 0) {
        pointer = NULL;
    }
#endif
    if (pointer != NULL) {
        state->allocations++;
        state->live_blocks++;
        state->live_bytes += size;
        record_allocation(state, pointer, size, alignment);
    }
    return pointer;
}

static void track_free(void *user_data, void *ptr, size_t size, size_t alignment) {
    tracking_allocator_t *state = (tracking_allocator_t *) user_data;
    if (ptr == NULL) {
        if (size != 0) {
            state->mismatches++;
        }
        return;
    }
    bool found = false;
    for (size_t i = 0; i < MAX_RECORDS; ++i) {
        if (state->records[i].pointer == ptr) {
            if (state->records[i].size != size || state->records[i].alignment != alignment) {
                state->mismatches++;
            }
            state->records[i].pointer = NULL;
            found = true;
            break;
        }
    }
    if (!found) {
        state->mismatches++;
    }
    state->frees++;
    if (state->live_blocks > 0) {
        state->live_blocks--;
    }
    if (state->live_bytes >= size) {
        state->live_bytes -= size;
    } else {
        state->live_bytes = 0;
    }
#if defined(_MSC_VER)
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

static cval_allocator_t make_tracking_allocator(tracking_allocator_t *state) {
    cval_allocator_t allocator;
    allocator.user_data = state;
    allocator.alloc = track_alloc;
    allocator.free = track_free;
    return allocator;
}

static void expect_balanced(const tracking_allocator_t *state) {
    CHECK_UINT(state->allocations, state->frees);
    CHECK_UINT(state->live_blocks, 0u);
    CHECK_UINT(state->live_bytes, 0u);
    CHECK_UINT(state->mismatches, 0u);
}

static void test_invalid_allocator_is_rejected(void) {
    cval_allocator_t missing_free = *cval_allocator_default();
    missing_free.free = NULL;
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, &missing_free, &schema),
                 CVAL_STATUS_INVALID_ARGUMENT);
    CHECK(schema == NULL);

    cval_allocator_t missing_alloc = *cval_allocator_default();
    missing_alloc.alloc = NULL;
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, &missing_alloc), CVAL_STATUS_INVALID_ARGUMENT);
}

static void test_embedded_nul_strings_free_exact_size(void) {
    tracking_allocator_t state = {0};
    cval_allocator_t allocator = make_tracking_allocator(&state);

    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, &allocator, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_equals(schema, "a\0b", 3), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_starts_with(schema, "a\0", 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_ends_with(schema, "\0b", 2), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_contains(schema, "\0", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_set_name(schema, "embedded"), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_value_t value = cval_value_string("a\0b", 3);
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, &allocator), CVAL_STATUS_OK);
    CHECK_STATUS(cval_validate(schema, &value, NULL, &result), CVAL_STATUS_OK);
    CHECK(cval_result_is_valid(&result));

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    CHECK(state.allocations > 0);
    expect_balanced(&state);
}

static cval_status_t add_default_field(const cval_allocator_t *allocator, cval_schema_t *object,
                                       const cval_value_t *default_value) {
    cval_schema_t *field = NULL;
    cval_status_t status = cval_schema_create(CVAL_SCHEMA_OBJECT, allocator, &field);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    cval_schema_t *label = NULL;
    cval_schema_t *numbers = NULL;
    cval_schema_t *number = NULL;
    status = cval_schema_create(CVAL_SCHEMA_STRING, allocator, &label);
    if (status == CVAL_STATUS_OK) {
        status = cval_schema_object_add_field(field, "label", label, false, NULL);
    }
    if (status == CVAL_STATUS_OK) {
        status = cval_schema_create(CVAL_SCHEMA_UINT, allocator, &number);
    }
    if (status == CVAL_STATUS_OK) {
        status = cval_schema_create(CVAL_SCHEMA_ARRAY, allocator, &numbers);
    }
    if (status == CVAL_STATUS_OK) {
        status = cval_schema_array_set_items(numbers, number);
    }
    if (status == CVAL_STATUS_OK) {
        status = cval_schema_object_add_field(field, "numbers", numbers, false, NULL);
    }
    if (status == CVAL_STATUS_OK) {
        status = cval_schema_object_add_field(object, "nested", field, false, default_value);
    }
    cval_schema_destroy(label);
    cval_schema_destroy(number);
    cval_schema_destroy(numbers);
    cval_schema_destroy(field);
    return status;
}

static void build_default_value(cval_value_t *label_value, cval_value_t *numbers,
                                cval_value_t *items, cval_field_t *fields,
                                cval_value_t *nested) {
    *label_value = cval_value_string("deep", 4);
    items[0] = cval_value_uint(1);
    items[1] = cval_value_uint(2);
    *numbers = cval_value_array(items, 2);
    fields[0] = cval_field_make(cval_string_view_cstr("label"), label_value);
    fields[1] = cval_field_make(cval_string_view_cstr("numbers"), numbers);
    *nested = cval_value_object(fields, 2);
}

static void test_nested_default_deep_copy_lifetime(void) {
    tracking_allocator_t state = {0};
    cval_allocator_t allocator = make_tracking_allocator(&state);

    cval_schema_t *object = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_OBJECT, &allocator, &object), CVAL_STATUS_OK);
    cval_value_t label_value;
    cval_value_t numbers;
    cval_value_t items[2];
    cval_field_t fields[2];
    cval_value_t nested;
    build_default_value(&label_value, &numbers, items, fields, &nested);
    CHECK_STATUS(add_default_field(&allocator, object, &nested), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(object), CVAL_STATUS_OK);

    /* The source default is borrowed only during add_field; destroy the schema
       after the stack storage is out of scope. */
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, &allocator), CVAL_STATUS_OK);
    cval_field_t empty_fields[1];
    cval_value_t other = cval_value_int(7);
    empty_fields[0] = cval_field_make(cval_string_view_cstr("other"), &other);
    cval_value_t input = cval_value_object(empty_fields, 1);
    cval_validation_options_t options = cval_validation_options_default();
    options.max_errors = 1;
    /* Unknown "other" is rejected, but the absent nested field default is
       still validated against the deep copy. */
    CHECK_STATUS(cval_validate(object, &input, &options, &result), CVAL_STATUS_OK);
    CHECK(!cval_result_is_valid(&result));

    cval_result_destroy(&result);
    cval_schema_destroy(object);
    CHECK(state.allocations > 8);
    expect_balanced(&state);
}

static void test_default_copy_failure_is_leak_free(void) {
    bool reached_success = false;
    for (size_t fail_at = 1; fail_at <= 128u; ++fail_at) {
        tracking_allocator_t state = {0};
        state.fail_on_call = fail_at;
        cval_allocator_t allocator = make_tracking_allocator(&state);

        cval_schema_t *object = NULL;
        cval_status_t status = cval_schema_create(CVAL_SCHEMA_OBJECT, &allocator, &object);
        cval_value_t label_value;
        cval_value_t numbers;
        cval_value_t items[2];
        cval_field_t fields[2];
        cval_value_t nested;
        build_default_value(&label_value, &numbers, items, fields, &nested);
        if (status == CVAL_STATUS_OK) {
            status = add_default_field(&allocator, object, &nested);
        }
        if (status == CVAL_STATUS_OK) {
            cval_schema_destroy(object);
            object = NULL;
            reached_success = true;
        } else {
            CHECK(status == CVAL_STATUS_OUT_OF_MEMORY || status == CVAL_STATUS_OK);
            cval_schema_destroy(object);
        }
        expect_balanced(&state);
        if (reached_success) {
            break;
        }
    }
    CHECK(reached_success);
}

static void test_result_growth_and_reuse(void) {
    tracking_allocator_t state = {0};
    cval_allocator_t allocator = make_tracking_allocator(&state);

    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, &allocator, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_min_length(schema, 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_starts_with(schema, "x", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_ends_with(schema, "y", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_contains(schema, "z", 1), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_equals(schema, "xabzy", 5), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, &allocator), CVAL_STATUS_OK);
    cval_value_t value = cval_value_string("abc", 3);
    CHECK_STATUS(cval_validate(schema, &value, NULL, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 5u);
    size_t allocations_after_first = state.allocations;
    CHECK(allocations_after_first > 0);

    /* Reusing the result does not allocate again. */
    for (int i = 0; i < 10; ++i) {
        CHECK_STATUS(cval_validate(schema, &value, NULL, &result), CVAL_STATUS_OK);
        CHECK_UINT(cval_result_error_count(&result), 5u);
    }
    CHECK_UINT(state.allocations, allocations_after_first);

    /* An error-storage allocation failure leaves the first error intact. */
    cval_result_t failing;
    CHECK_STATUS(cval_result_init(&failing, &allocator), CVAL_STATUS_OK);
    state.fail_on_call = state.calls + 1u;
    cval_error_t error;
    cval_error_init(&error);
    error.code = CVAL_ERROR_CUSTOM;
    CHECK_STATUS(cval_result_add_error(&failing, &error), CVAL_STATUS_OK);
    CHECK_STATUS(cval_result_add_error(&failing, &error), CVAL_STATUS_OUT_OF_MEMORY);
    CHECK_UINT(cval_result_error_count(&failing), 1u);
    state.fail_on_call = 0;
    cval_result_destroy(&failing);

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    expect_balanced(&state);
}

static void test_result_move_preserves_allocator_pairing(void) {
    tracking_allocator_t state = {0};
    cval_allocator_t allocator = make_tracking_allocator(&state);

    cval_result_t first;
    CHECK_STATUS(cval_result_init(&first, &allocator), CVAL_STATUS_OK);
    cval_error_t error;
    cval_error_init(&error);
    error.code = CVAL_ERROR_CUSTOM;
    CHECK_STATUS(cval_result_add_error(&first, &error), CVAL_STATUS_OK);
    CHECK_STATUS(cval_result_add_error(&first, &error), CVAL_STATUS_OK);
    CHECK_UINT(state.live_blocks, 1u);

    cval_result_t second;
    CHECK_STATUS(cval_result_move(&second, &first), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&second), 2u);
    CHECK_UINT(cval_result_error_count(&first), 0u);
    CHECK_UINT(state.live_blocks, 1u);

    /* The moved-from result can still be used and destroyed safely. */
    CHECK_STATUS(cval_result_add_error(&first, &error), CVAL_STATUS_OK);
    cval_result_destroy(&first);
    CHECK_UINT(state.live_blocks, 1u);
    cval_result_destroy(&second);
    expect_balanced(&state);
}

int main(void) {
    RUN_TEST(test_invalid_allocator_is_rejected);
    RUN_TEST(test_embedded_nul_strings_free_exact_size);
    RUN_TEST(test_nested_default_deep_copy_lifetime);
    RUN_TEST(test_default_copy_failure_is_leak_free);
    RUN_TEST(test_result_growth_and_reuse);
    RUN_TEST(test_result_move_preserves_allocator_pairing);
    return TEST_SUMMARY();
}
