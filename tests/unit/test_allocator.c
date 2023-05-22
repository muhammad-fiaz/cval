#include <cval/cval.h>

#include "test_harness.h"

#include <stdlib.h>

#if defined(_MSC_VER)
#    include <malloc.h>
#endif

typedef struct counting_allocator {
    size_t allocations;
    size_t frees;
    size_t live_bytes;
    size_t fail_after;
    size_t allocation_calls;
} counting_allocator_t;

static void *counting_alloc(void *user_data, size_t size, size_t alignment) {
    counting_allocator_t *state = (counting_allocator_t *) user_data;
    (void) alignment;
    state->allocation_calls++;
    if (state->fail_after != 0 && state->allocation_calls >= state->fail_after) {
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

static void counting_free(void *user_data, void *ptr, size_t size, size_t alignment) {
    counting_allocator_t *state = (counting_allocator_t *) user_data;
    (void) size;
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
    (void) alignment;
    free(ptr);
#endif
}

static cval_allocator_t make_allocator(counting_allocator_t *state) {
    cval_allocator_t allocator;
    allocator.user_data = state;
    allocator.alloc = counting_alloc;
    allocator.free = counting_free;
    return allocator;
}

static void test_default_allocator(void) {
    const cval_allocator_t *allocator = cval_allocator_default();
    CHECK(allocator != NULL);
    CHECK(allocator->alloc != NULL);
    CHECK(allocator->free != NULL);
    CHECK(cval_allocator_is_valid(NULL));
    CHECK(cval_allocator_is_valid(allocator));
    CHECK(!cval_allocator_is_valid(&(cval_allocator_t){0}));

    cval_allocator_t missing_free = *allocator;
    missing_free.free = NULL;
    CHECK(!cval_allocator_is_valid(&missing_free));
    cval_allocator_t missing_alloc = *allocator;
    missing_alloc.alloc = NULL;
    CHECK(!cval_allocator_is_valid(&missing_alloc));

    void *block = allocator->alloc(allocator->user_data, 64, 8);
    CHECK(block != NULL);
    allocator->free(allocator->user_data, block, 64, 8);
}

static void test_custom_allocator_roundtrip(void) {
    counting_allocator_t state = {0};
    cval_allocator_t allocator = make_allocator(&state);
    CHECK(cval_allocator_is_valid(&allocator));

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, &allocator), CVAL_STATUS_OK);
    cval_error_t error;
    cval_error_init(&error);
    error.code = CVAL_ERROR_CUSTOM;
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    CHECK_INT(state.allocations, 1u);
    CHECK(state.live_bytes > 0u);
    cval_result_destroy(&result);
    CHECK_INT(state.allocations, state.frees);
    CHECK_INT(state.live_bytes, 0u);
}

static void test_failing_allocator(void) {
    counting_allocator_t state = {0};
    state.fail_after = 1;
    cval_allocator_t allocator = make_allocator(&state);

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, &allocator), CVAL_STATUS_OK);
    cval_error_t error;
    cval_error_init(&error);
    error.code = CVAL_ERROR_CUSTOM;
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OK);
    CHECK_STATUS(cval_result_add_error(&result, &error), CVAL_STATUS_OUT_OF_MEMORY);
    CHECK_INT(cval_result_error_count(&result), 1u);
    CHECK_STR(cval_result_error(&result, 0)->message, "");
    cval_result_destroy(&result);
    CHECK_INT(state.live_bytes, 0u);
}

int main(void) {
    RUN_TEST(test_default_allocator);
    RUN_TEST(test_custom_allocator_roundtrip);
    RUN_TEST(test_failing_allocator);
    return TEST_SUMMARY();
}
