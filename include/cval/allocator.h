#ifndef CVAL_ALLOCATOR_H
#define CVAL_ALLOCATOR_H

#include <cval/export.h>

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Custom memory allocation callbacks.
 *
 * alloc(user_data, size, alignment) must return a pointer suitably aligned for
 * any object of at most 'alignment' bytes alignment (alignment is a power of
 * two) and at least 'size' bytes, or NULL on failure. size is always greater
 * than zero for allocations made by CVAL.
 *
 * free(user_data, ptr, size, alignment) receives the same size and alignment
 * that were passed to alloc for the same pointer. ptr is never NULL. After
 * free returns, ptr must not be used again.
 *
 * Callbacks must not throw C++ exceptions or longjmp across the C ABI.
 */
typedef void *(*cval_alloc_fn)(void *user_data, size_t size, size_t alignment);
typedef void (*cval_free_fn)(void *user_data, void *ptr, size_t size, size_t alignment);

/*
 * An allocator copied by value into schemas and results. user_data is opaque
 * to CVAL and is passed to both callbacks. When an allocator is supplied to
 * cval_schema_create(), cval_schema_create_enum(), or cval_result_init(), CVAL
 * copies this structure; the caller's structure need not outlive the object.
 * user_data itself must remain valid until the schema or result is destroyed.
 *
 * A NULL allocator pointer always selects cval_allocator_default().
 */
typedef struct cval_allocator {
    void *user_data;
    cval_alloc_fn alloc;
    cval_free_fn free;
} cval_allocator_t;

/*
 * Returns the built-in allocator, which uses the C runtime heap. The returned
 * pointer refers to static storage and must not be freed or modified.
 * Thread-safe; never allocates.
 */
CVAL_API CVAL_NODISCARD const cval_allocator_t *cval_allocator_default(void);

/*
 * Returns true when allocator is NULL (meaning the default allocator) or has
 * both alloc and free callbacks non-NULL. Returns false otherwise.
 * Thread-safe; never allocates.
 */
CVAL_API CVAL_NODISCARD bool cval_allocator_is_valid(const cval_allocator_t *allocator);

#ifdef __cplusplus
}
#endif

#endif /* CVAL_ALLOCATOR_H */
