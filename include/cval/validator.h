#ifndef CVAL_VALIDATOR_H
#define CVAL_VALIDATOR_H

#include <cval/export.h>
#include <cval/result.h>
#include <cval/schema.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How many validation errors a single run collects. ABI-stable enum. */
typedef enum cval_error_mode {
    CVAL_ERROR_MODE_FIRST = 0, /* stop validation after the first error */
    CVAL_ERROR_MODE_ALL = 1    /* collect errors up to max_errors */
} cval_error_mode_t;

/*
 * Per-call validation options.
 *
 * Initialize with cval_validation_options_default() or zero-initialize the
 * structure and set struct_size = sizeof(cval_validation_options_t) before
 * changing fields. Passing NULL to cval_validate() selects the defaults.
 *
 * struct_size: must equal sizeof(cval_validation_options_t).
 * error_mode:  FIRST stops at the first error; ALL collects up to max_errors.
 * max_errors:  maximum errors collected in ALL mode. Zero selects
 *              CVAL_DEFAULT_MAX_ERRORS. SIZE_MAX means unlimited. Values in
 *              FIRST mode are ignored.
 * max_depth:   maximum nesting depth of validation calls; the root value is
 *              depth 0. Zero selects CVAL_DEFAULT_MAX_DEPTH. Values greater
 *              than CVAL_MAX_DEPTH_LIMIT are rejected. Exceeding the limit
 *              records CVAL_ERROR_MAX_DEPTH and stops that branch.
 * reserved:    must be zero.
 */
typedef struct cval_validation_options {
    size_t struct_size;
    cval_error_mode_t error_mode;
    size_t max_errors;
    size_t max_depth;
    uint32_t reserved[4];
} cval_validation_options_t;

/*
 * Returns the default options: error_mode = ALL, max_errors = 0 (meaning
 * CVAL_DEFAULT_MAX_ERRORS), max_depth = 0 (meaning CVAL_DEFAULT_MAX_DEPTH),
 * struct_size = sizeof(cval_validation_options_t), reserved zeroed.
 * Never allocates; thread-safe.
 */
CVAL_API CVAL_NODISCARD cval_validation_options_t cval_validation_options_default(void);

/*
 * Validates value against a finalized schema.
 *
 * Parameters:
 * - schema: a finalized schema. Must remain alive for the duration of the call.
 * - value:  root value to validate. All borrowed storage it references must
 *           remain alive for the duration of the call. Validation never
 *           modifies the value or any data it references.
 * - options: optional per-call options; NULL selects the defaults.
 * - result: caller-owned result previously initialized with cval_result_init().
 *           It is reset at the start of the call, retaining any allocated error
 *           array capacity for reuse.
 *
 * Returns:
 * - CVAL_STATUS_OK when validation ran to completion, whether the value is
 *   valid or invalid. Inspect cval_result_is_valid() and the collected errors.
 * - CVAL_STATUS_UNFINALIZED if schema is not finalized. Finalize schemas with
 *   cval_schema_finalize() first; the C++ wrapper does this automatically.
 * - CVAL_STATUS_INVALID_ARGUMENT for NULL schema/value/result, malformed
 *   options, or an invalid value representation (non-zero flags, NULL array
 *   items with non-zero count, NULL object fields with non-zero count, or a
 *   NULL field value).
 * - CVAL_STATUS_OUT_OF_MEMORY if result error storage could not grow.
 * - Any non-validation status returned by a custom validator callback.
 *
 * On a non-OK return, result->status is set to the same status and the result
 * is not valid. Errors already collected before an operational failure remain
 * available. The returned result is invalid when it has at least one error.
 *
 * Thread safety: cval_validate() is thread-safe when the schema is finalized
 * and each thread uses its own result. A result must not be shared concurrently.
 * Custom validator callbacks are responsible for synchronizing their user_data.
 *
 * Allocation: validation of primitives and first-error reporting do not
 * allocate. Multiple-error collection may allocate from the result's allocator.
 */
CVAL_API cval_status_t cval_validate(const cval_schema_t *schema, const cval_value_t *value,
                                     const cval_validation_options_t *options,
                                     cval_result_t *result);

#ifdef __cplusplus
}
#endif

#endif /* CVAL_VALIDATOR_H */
