#ifndef CVAL_RESULT_H
#define CVAL_RESULT_H

#include <cval/allocator.h>
#include <cval/error.h>
#include <cval/export.h>
#include <cval/status.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Result flags. */
#define CVAL_RESULT_FLAG_TRUNCATED 0x1u

/*
 * The outcome of one validation run.
 *
 * A cval_result_t is caller-owned storage. Initialize it with
 * cval_result_init() before its first use, release it with
 * cval_result_destroy(), and reuse it with cval_result_reset(). The fields are
 * public so the structure can live on the stack without heap allocation; the
 * accessor functions are the preferred way to read them.
 *
 * Error storage:
 * - The first error is stored inline in first_error, so single-error and
 *   first-error validation never allocates for errors.
 * - When more than one error is collected, a dynamic array is allocated from
 *   the result's allocator. Its capacity is retained across cval_result_reset()
 *   calls so repeated validation can reuse memory.
 * - error_count and errors are managed by CVAL; do not modify them.
 * - When error_mode is FIRST, validation stops after the first error. When
 *   error_mode is ALL, up to max_errors errors are collected; if more errors
 *   exist, CVAL_RESULT_FLAG_TRUNCATED is set and validation may stop early.
 *   max_errors == SIZE_MAX means unlimited.
 *
 * A result must not be shared between threads while it is in use. After
 * validation completes, read-only accessors may be called from one thread at
 * a time.
 */
typedef struct cval_result {
    cval_status_t status;
    uint32_t flags;
    size_t error_count;
    size_t error_capacity;
    size_t max_errors;
    cval_error_t first_error;
    cval_error_t *errors;
    cval_allocator_t allocator;
    uint32_t reserved[4];
} cval_result_t;

/*
 * Initializes result as an empty, valid result using allocator (NULL selects
 * the default allocator). max_errors is set to CVAL_DEFAULT_MAX_ERRORS.
 *
 * Returns CVAL_STATUS_OK on success, CVAL_STATUS_INVALID_ARGUMENT when result
 * is NULL or allocator is invalid.
 *
 * Ownership: result is caller-owned. CVAL copies the allocator structure but
 * not allocator->user_data, which must outlive result. No memory is allocated.
 */
CVAL_API cval_status_t cval_result_init(cval_result_t *result, const cval_allocator_t *allocator);

/*
 * Clears errors, flags, and status while retaining any allocated error-array
 * capacity for reuse. If result is NULL this function does nothing. Does not
 * allocate or free memory.
 */
CVAL_API void cval_result_reset(cval_result_t *result);

/*
 * Releases the dynamic error array owned by result and zeroes the structure.
 * Safe on a NULL pointer or an already-destroyed/zeroed structure. Does not
 * free the result structure itself.
 */
CVAL_API void cval_result_destroy(cval_result_t *result);

/*
 * Returns true when result is non-NULL, its operational status is
 * CVAL_STATUS_OK, and it contains no validation errors. A result that was not
 * initialized or whose validation aborted is not valid. Never allocates.
 */
CVAL_API CVAL_NODISCARD bool cval_result_is_valid(const cval_result_t *result);

/*
 * Returns the operational status of the validation run, or
 * CVAL_STATUS_INVALID_ARGUMENT when result is NULL.
 */
CVAL_API CVAL_NODISCARD cval_status_t cval_result_status(const cval_result_t *result);

/*
 * Sets the operational status of result. Intended for wrappers and embedders;
 * validation failures are recorded as errors, not as a non-OK status. If result
 * is NULL this function does nothing.
 */
CVAL_API void cval_result_set_status(cval_result_t *result, cval_status_t status);

/*
 * Returns the number of collected errors, or zero when result is NULL.
 * Never allocates.
 */
CVAL_API CVAL_NODISCARD size_t cval_result_error_count(const cval_result_t *result);

/*
 * Returns a borrowed pointer to the error at index, or NULL when result is
 * NULL or index is out of range. The pointer remains valid until the next
 * cval_validate(), cval_result_reset(), cval_result_destroy(), or
 * cval_result_move() on the same result.
 */
CVAL_API CVAL_NODISCARD const cval_error_t *cval_result_error(const cval_result_t *result,
                                                             size_t index);

/*
 * Copies error into result, enforcing max_errors. Returns:
 * - CVAL_STATUS_OK when the error was stored;
 * - CVAL_STATUS_LIMIT_EXCEEDED when max_errors was reached (the error was not
 *   stored and CVAL_RESULT_FLAG_TRUNCATED is set);
 * - CVAL_STATUS_INVALID_ARGUMENT for NULL arguments;
 * - CVAL_STATUS_OUT_OF_MEMORY if growing the error array failed.
 *
 * A NULL error is rejected. The error text is copied, so the caller's
 * cval_error_t need not outlive the call.
 */
CVAL_API cval_status_t cval_result_add_error(cval_result_t *result, const cval_error_t *error);

/*
 * Returns true when errors were discarded because max_errors was reached.
 * Returns false for NULL.
 */
CVAL_API CVAL_NODISCARD bool cval_result_truncated(const cval_result_t *result);

/*
 * Moves src into dst. dst must be uninitialized memory (not an initialized
 * result); src is left as an initialized, empty result that must still be
 * destroyed. After the call dst owns all dynamic storage previously owned by
 * src. This supports storing results in C containers and implementing C++
 * move constructors without double-free.
 *
 * Returns CVAL_STATUS_OK on success or CVAL_STATUS_INVALID_ARGUMENT when dst
 * or src is NULL or dst == src.
 */
CVAL_API cval_status_t cval_result_move(cval_result_t *dst, cval_result_t *src);

/*
 * Formats all collected errors into a caller-provided buffer, one error per
 * line. Lines are separated by '\n' and the output is NUL-terminated when the
 * buffer has room. An empty result formats as an empty string.
 *
 * Returns the number of characters (excluding the NUL terminator) that the
 * complete text requires. If buffer is NULL or buffer_size is zero, nothing is
 * written and the required length is still returned. Truncation is safe and
 * NUL-terminates when buffer_size > 0. Never allocates.
 */
CVAL_API CVAL_NODISCARD size_t cval_result_format(const cval_result_t *result, char *buffer,
                                                  size_t buffer_size);

#ifdef __cplusplus
}
#endif

#endif /* CVAL_RESULT_H */
