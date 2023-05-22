#include <cval/result.h>

#include "internal/memory.h"

#include <stddef.h>
#include <string.h>

#define CVAL__RESULT_INITIAL_CAPACITY 4u

static size_t result_max_errors(const cval_result_t *result) {
    if (result->max_errors == 0) {
        return CVAL_DEFAULT_MAX_ERRORS;
    }
    return result->max_errors;
}

static void sanitize_error(cval_error_t *error) {
    error->struct_size = (uint32_t) sizeof(*error);
    error->field[sizeof(error->field) - 1u] = '\0';
    error->path[sizeof(error->path) - 1u] = '\0';
    error->message[sizeof(error->message) - 1u] = '\0';
    error->constraint[sizeof(error->constraint) - 1u] = '\0';
    error->reserved0 = 0;
    error->reserved[0] = 0;
    error->reserved[1] = 0;
    error->reserved[2] = 0;
    error->reserved[3] = 0;
}

cval_status_t cval_result_init(cval_result_t *result, const cval_allocator_t *allocator) {
    if (result == NULL || !cval_allocator_is_valid(allocator)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    memset(result, 0, sizeof(*result));
    result->status = CVAL_STATUS_OK;
    result->max_errors = CVAL_DEFAULT_MAX_ERRORS;
    cval_error_init(&result->first_error);
    result->allocator = *cval__allocator_or_default(allocator);
    return CVAL_STATUS_OK;
}

void cval_result_reset(cval_result_t *result) {
    if (result == NULL) {
        return;
    }
    result->status = CVAL_STATUS_OK;
    result->flags = 0;
    result->error_count = 0;
    cval_error_init(&result->first_error);
}

void cval_result_destroy(cval_result_t *result) {
    if (result == NULL) {
        return;
    }
    if (result->errors != NULL) {
        size_t size = 0;
        if (!cval__mul_overflow(result->error_capacity, sizeof(cval_error_t), &size)) {
            cval__free(&result->allocator, result->errors, size, CVAL__MAX_ALIGNMENT);
        }
    }
    memset(result, 0, sizeof(*result));
}

bool cval_result_is_valid(const cval_result_t *result) {
    return result != NULL && result->status == CVAL_STATUS_OK && result->error_count == 0;
}

cval_status_t cval_result_status(const cval_result_t *result) {
    return result != NULL ? result->status : CVAL_STATUS_INVALID_ARGUMENT;
}

void cval_result_set_status(cval_result_t *result, cval_status_t status) {
    if (result != NULL) {
        result->status = status;
    }
}

size_t cval_result_error_count(const cval_result_t *result) {
    return result != NULL ? result->error_count : 0;
}

const cval_error_t *cval_result_error(const cval_result_t *result, size_t index) {
    if (result == NULL || index >= result->error_count) {
        return NULL;
    }
    if (result->errors != NULL) {
        return &result->errors[index];
    }
    return index == 0 ? &result->first_error : NULL;
}

static cval_status_t result_ensure_two_slots(cval_result_t *result) {
    if (result->errors != NULL) {
        return CVAL_STATUS_OK;
    }
    size_t limit = result_max_errors(result);
    size_t capacity = CVAL__RESULT_INITIAL_CAPACITY;
    if (limit != SIZE_MAX && capacity > limit) {
        capacity = limit;
    }
    if (capacity < 2u) {
        capacity = 2u;
    }
    void *storage = NULL;
    cval_status_t status = cval__grow_array(&result->allocator, &storage, 0, capacity,
                                            sizeof(cval_error_t));
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    result->errors = storage;
    result->error_capacity = capacity;
    result->errors[0] = result->first_error;
    cval_error_init(&result->first_error);
    return CVAL_STATUS_OK;
}

cval_status_t cval_result_add_error(cval_result_t *result, const cval_error_t *error) {
    if (result == NULL || error == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    size_t limit = result_max_errors(result);
    if (result->error_count >= limit) {
        result->flags |= CVAL_RESULT_FLAG_TRUNCATED;
        return CVAL_STATUS_LIMIT_EXCEEDED;
    }
    if (result->errors == NULL && result->error_count == 0) {
        result->first_error = *error;
        sanitize_error(&result->first_error);
        result->error_count = 1;
        return CVAL_STATUS_OK;
    }
    if (result->errors == NULL) {
        cval_status_t grow_status = result_ensure_two_slots(result);
        if (grow_status != CVAL_STATUS_OK) {
            return grow_status;
        }
    }
    if (result->error_count >= result->error_capacity) {
        size_t new_capacity = result->error_capacity;
        if (new_capacity > SIZE_MAX / 2u) {
            new_capacity = SIZE_MAX;
        } else {
            new_capacity *= 2u;
        }
        if (limit != SIZE_MAX && new_capacity > limit) {
            new_capacity = limit;
        }
        if (new_capacity <= result->error_capacity) {
            result->flags |= CVAL_RESULT_FLAG_TRUNCATED;
            return CVAL_STATUS_LIMIT_EXCEEDED;
        }
        void *grown = result->errors;
        cval_status_t grow_status =
            cval__grow_array(&result->allocator, &grown, result->error_capacity, new_capacity,
                             sizeof(cval_error_t));
        if (grow_status != CVAL_STATUS_OK) {
            return grow_status;
        }
        result->errors = grown;
        result->error_capacity = new_capacity;
    }
    result->errors[result->error_count] = *error;
    sanitize_error(&result->errors[result->error_count]);
    result->error_count += 1u;
    return CVAL_STATUS_OK;
}

bool cval_result_truncated(const cval_result_t *result) {
    return result != NULL && (result->flags & CVAL_RESULT_FLAG_TRUNCATED) != 0;
}

cval_status_t cval_result_move(cval_result_t *dst, cval_result_t *src) {
    if (dst == NULL || src == NULL || dst == src) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    *dst = *src;

    cval_allocator_t allocator = src->allocator;
    if (!cval_allocator_is_valid(&allocator)) {
        allocator = *cval_allocator_default();
    }
    memset(src, 0, sizeof(*src));
    src->status = CVAL_STATUS_OK;
    src->max_errors = CVAL_DEFAULT_MAX_ERRORS;
    src->allocator = allocator;
    cval_error_init(&src->first_error);
    return CVAL_STATUS_OK;
}

size_t cval_result_format(const cval_result_t *result, char *buffer, size_t buffer_size) {
    if (buffer != NULL && buffer_size > 0) {
        buffer[0] = '\0';
    }
    if (result == NULL || result->error_count == 0) {
        return 0;
    }
    size_t total = 0;
    size_t used = 0;
    for (size_t i = 0; i < result->error_count; ++i) {
        const cval_error_t *error = cval_result_error(result, i);
        if (error == NULL) {
            continue;
        }
        if (i > 0) {
            if (buffer != NULL && buffer_size > 0 && used + 1u < buffer_size) {
                buffer[used] = '\n';
                buffer[used + 1u] = '\0';
                used += 1u;
            }
            total += 1u;
        }
        size_t required = cval_error_format(error, NULL, 0);
        if (buffer != NULL && buffer_size > 0 && used + 1u < buffer_size) {
            cval_error_format(error, buffer + used, buffer_size - used);
            size_t written = required < buffer_size - 1u - used ? required : buffer_size - 1u - used;
            used += written;
        }
        total += required;
    }
    return total;
}
