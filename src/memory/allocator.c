#include <cval/allocator.h>
#include <cval/status.h>

#include "internal/memory.h"
#include "internal/util.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#    include <malloc.h>
#endif

static void *cval__default_alloc(void *user_data, size_t size, size_t alignment) {
    (void) user_data;
    if (size == 0 || !cval__is_power_of_two(alignment)) {
        return NULL;
    }
    if (alignment <= CVAL__MAX_ALIGNMENT) {
        return malloc(size);
    }
#if defined(_MSC_VER)
    return _aligned_malloc(size, alignment);
#else
    {
        size_t remainder = size % alignment;
        if (remainder != 0) {
            size_t padding = alignment - remainder;
            size_t rounded = 0;
            if (cval__add_overflow(size, padding, &rounded)) {
                return NULL;
            }
            size = rounded;
        }
        return aligned_alloc(alignment, size);
    }
#endif
}

static void cval__default_free(void *user_data, void *ptr, size_t size, size_t alignment) {
    (void) user_data;
    (void) size;
    if (ptr == NULL) {
        return;
    }
    if (alignment <= CVAL__MAX_ALIGNMENT) {
        free(ptr);
    } else {
#if defined(_MSC_VER)
        _aligned_free(ptr);
#else
        free(ptr);
#endif
    }
}

static const cval_allocator_t cval__default_allocator = {
    NULL,
    cval__default_alloc,
    cval__default_free,
};

const cval_allocator_t *cval_allocator_default(void) {
    return &cval__default_allocator;
}

bool cval_allocator_is_valid(const cval_allocator_t *allocator) {
    if (allocator == NULL) {
        return true;
    }
    return allocator->alloc != NULL && allocator->free != NULL;
}

const cval_allocator_t *cval__allocator_or_default(const cval_allocator_t *allocator) {
    if (allocator == NULL || !cval_allocator_is_valid(allocator)) {
        return &cval__default_allocator;
    }
    return allocator;
}

void *cval__alloc(const cval_allocator_t *allocator, size_t size, size_t alignment) {
    const cval_allocator_t *resolved = cval__allocator_or_default(allocator);
    if (size == 0 || !cval__is_power_of_two(alignment)) {
        return NULL;
    }
    return resolved->alloc(resolved->user_data, size, alignment);
}

void cval__free(const cval_allocator_t *allocator, void *ptr, size_t size, size_t alignment) {
    const cval_allocator_t *resolved = cval__allocator_or_default(allocator);
    if (ptr == NULL) {
        return;
    }
    resolved->free(resolved->user_data, ptr, size, alignment);
}

bool cval__add_overflow(size_t lhs, size_t rhs, size_t *out) {
    if (lhs > SIZE_MAX - rhs) {
        return true;
    }
    *out = lhs + rhs;
    return false;
}

bool cval__mul_overflow(size_t lhs, size_t rhs, size_t *out) {
    if (lhs != 0 && rhs > SIZE_MAX / lhs) {
        return true;
    }
    *out = lhs * rhs;
    return false;
}

cval_status_t cval__grow_array(const cval_allocator_t *allocator, void **data,
                               size_t old_capacity, size_t new_capacity, size_t elem_size) {
    if (data == NULL || new_capacity <= old_capacity) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    size_t new_size = 0;
    size_t old_size = 0;
    if (cval__mul_overflow(new_capacity, elem_size, &new_size) ||
        cval__mul_overflow(old_capacity, elem_size, &old_size)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    void *replacement = cval__alloc(allocator, new_size, CVAL__MAX_ALIGNMENT);
    if (replacement == NULL) {
        return CVAL_STATUS_OUT_OF_MEMORY;
    }
    if (*data != NULL && old_size > 0) {
        memcpy(replacement, *data, old_size);
        cval__free(allocator, *data, old_size, CVAL__MAX_ALIGNMENT);
    }
    *data = replacement;
    return CVAL_STATUS_OK;
}

cval_status_t cval__strdup_len(const cval_allocator_t *allocator, const char *data, size_t length,
                               char **out) {
    if (out == NULL || (data == NULL && length != 0)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    *out = NULL;
    size_t allocation_size = 0;
    if (cval__add_overflow(length, 1u, &allocation_size)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    char *copy = cval__alloc(allocator, allocation_size, _Alignof(char));
    if (copy == NULL) {
        return CVAL_STATUS_OUT_OF_MEMORY;
    }
    if (length > 0) {
        memcpy(copy, data, length);
    }
    copy[length] = '\0';
    *out = copy;
    return CVAL_STATUS_OK;
}

cval_status_t cval__strdup_cstr(const cval_allocator_t *allocator, const char *cstr, char **out) {
    if (cstr == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    return cval__strdup_len(allocator, cstr, strlen(cstr), out);
}

void cval__strfree(const cval_allocator_t *allocator, char *str) {
    if (str != NULL) {
        cval__free(allocator, str, strlen(str) + 1u, _Alignof(char));
    }
}
