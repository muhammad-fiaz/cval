#ifndef CVAL_INTERNAL_MEMORY_H
#define CVAL_INTERNAL_MEMORY_H

#include <cval/allocator.h>
#include <cval/status.h>

#include <stdbool.h>
#include <stddef.h>

/*
 * Portable maximum alignment. Some C23 compilers do not expose max_align_t in
 * C mode, so use a union of the widest fundamental types instead.
 */
typedef union cval__max_align {
    long double ld;
    void *ptr;
    long long integer;
    double real;
} cval__max_align_t;

#define CVAL__MAX_ALIGNMENT _Alignof(cval__max_align_t)

/* Internal allocation helpers. Never exposed through public headers. */

const cval_allocator_t *cval__allocator_or_default(const cval_allocator_t *allocator);

void *cval__alloc(const cval_allocator_t *allocator, size_t size, size_t alignment);
void cval__free(const cval_allocator_t *allocator, void *ptr, size_t size, size_t alignment);

bool cval__add_overflow(size_t lhs, size_t rhs, size_t *out);
bool cval__mul_overflow(size_t lhs, size_t rhs, size_t *out);

/*
 * Grows *data from old_capacity to new_capacity elements of elem_size bytes.
 * On success *data points to the new allocation and the old allocation has
 * been freed. On failure *data is unchanged and OUT_OF_MEMORY or
 * INVALID_ARGUMENT (arithmetic overflow) is returned.
 */
cval_status_t cval__grow_array(const cval_allocator_t *allocator, void **data,
                               size_t old_capacity, size_t new_capacity, size_t elem_size);

/* Copies data[0..length) into a newly allocated NUL-terminated buffer. */
cval_status_t cval__strdup_len(const cval_allocator_t *allocator, const char *data, size_t length,
                               char **out);
cval_status_t cval__strdup_cstr(const cval_allocator_t *allocator, const char *cstr, char **out);

/* Frees a NUL-terminated string allocated by cval__strdup_len(). */
void cval__strfree(const cval_allocator_t *allocator, char *str);

#endif /* CVAL_INTERNAL_MEMORY_H */
