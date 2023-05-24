#include <cval/cval.h>

#include "test_harness.h"

#include <stdlib.h>

#if defined(_MSC_VER)
#    include <malloc.h>
#endif

typedef struct fail_allocator {
    size_t calls;
    size_t fail_on_call;
    size_t allocations;
    size_t frees;
    size_t live_bytes;
} fail_allocator_t;

static void *fail_alloc(void *user_data, size_t size, size_t alignment) {
    fail_allocator_t *state = (fail_allocator_t *) user_data;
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
        state->live_bytes += size;
    }
    return pointer;
}

static void fail_free(void *user_data, void *ptr, size_t size, size_t alignment) {
    fail_allocator_t *state = (fail_allocator_t *) user_data;
    (void) alignment;
    if (ptr == NULL) {
        return;
    }
    state->frees++;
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

static cval_allocator_t fail_allocator(fail_allocator_t *state) {
    cval_allocator_t allocator;
    allocator.user_data = state;
    allocator.alloc = fail_alloc;
    allocator.free = fail_free;
    return allocator;
}

static cval_status_t build_schema(const cval_allocator_t *allocator, cval_schema_t **out) {
    *out = NULL;
    cval_schema_t *object = NULL;
    cval_schema_t *name = NULL;
    cval_schema_t *age = NULL;
    cval_schema_t *tags = NULL;
    cval_schema_t *tag_item = NULL;
    cval_schema_t *role = NULL;
    cval_status_t status = cval_schema_create(CVAL_SCHEMA_OBJECT, allocator, &object);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    status = cval_schema_set_name(object, "person schema");
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_set_description(object, "A schema used to exercise allocation failures");
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }

    status = cval_schema_create(CVAL_SCHEMA_STRING, allocator, &name);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_string_min_length(name, 1);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_string_max_length(name, 64);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_string_starts_with(name, "Dr", 2);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_string_contains(name, "x", 1);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_string_ends_with(name, "z", 1);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    cval_value_t default_name = cval_value_string("Dr xz", 6);
    status = cval_schema_object_add_field(object, "name", name, false, &default_name);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }

    status = cval_schema_create(CVAL_SCHEMA_INT, allocator, &age);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_int_range(age, 0, 150);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_object_add_field(object, "age", age, true, NULL);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }

    status = cval_schema_create(CVAL_SCHEMA_STRING, allocator, &tag_item);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_create(CVAL_SCHEMA_ARRAY, allocator, &tags);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_array_set_items(tags, tag_item);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    cval_value_t default_tags_items[1] = {cval_value_string("default", 7)};
    cval_value_t default_tags = cval_value_array(default_tags_items, 1);
    status = cval_schema_object_add_field(object, "tags", tags, false, &default_tags);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }

    status = cval_schema_create_enum(CVAL_TYPE_STRING, allocator, &role);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_enum_add_string(role, "admin", 5);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_enum_add_string(role, "user", 4);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }
    status = cval_schema_object_add_field(object, "role", role, false, NULL);
    if (status != CVAL_STATUS_OK) {
        goto cleanup;
    }

    status = cval_schema_finalize(object);
    if (status == CVAL_STATUS_OK) {
        *out = object;
        object = NULL;
    }

cleanup:
    cval_schema_destroy(object);
    cval_schema_destroy(name);
    cval_schema_destroy(age);
    cval_schema_destroy(tags);
    cval_schema_destroy(tag_item);
    cval_schema_destroy(role);
    return status;
}

static void test_schema_allocation_failures(void) {
    bool reached_success = false;
    for (size_t fail_at = 1; fail_at <= 256u; ++fail_at) {
        fail_allocator_t state = {0};
        state.fail_on_call = fail_at;
        cval_allocator_t allocator = fail_allocator(&state);

        cval_schema_t *schema = NULL;
        cval_status_t status = build_schema(&allocator, &schema);
        CHECK(status == CVAL_STATUS_OK || status == CVAL_STATUS_OUT_OF_MEMORY);
        if (status == CVAL_STATUS_OK) {
            CHECK(schema != NULL);
            CHECK(cval_schema_is_finalized(schema));
            cval_schema_destroy(schema);
            reached_success = true;
        } else {
            CHECK(schema == NULL);
            CHECK_UINT(state.calls, fail_at);
        }
        CHECK_UINT(state.allocations, state.frees);
        CHECK_UINT(state.live_bytes, 0u);
        if (reached_success) {
            break;
        }
    }
    CHECK(reached_success);
}

static void test_result_allocation_failures(void) {
    fail_allocator_t state = {0};
    state.fail_on_call = 1;
    cval_allocator_t allocator = fail_allocator(&state);
    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, &allocator), CVAL_STATUS_OK);
    cval_error_t error;
    cval_error_init(&error);
    error.code = CVAL_ERROR_CUSTOM;
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OUT_OF_MEMORY);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    cval_result_destroy(&result);
    CHECK_UINT(state.allocations, state.frees);
    CHECK_UINT(state.live_bytes, 0u);
}

int main(void) {
    RUN_TEST(test_schema_allocation_failures);
    RUN_TEST(test_result_allocation_failures);
    return TEST_SUMMARY();
}
