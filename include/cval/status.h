#ifndef CVAL_STATUS_H
#define CVAL_STATUS_H

#include <cval/export.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Operational status codes returned by CVAL functions.
 *
 * CVAL_STATUS_VALIDATION_FAILED is used by custom validator callbacks to report
 * that a value is invalid. The cval_validate() function itself returns
 * CVAL_STATUS_OK when validation ran to completion, even when the validated
 * value is invalid; inspect the result object for validation errors.
 *
 * Enum values are part of the ABI and will only be appended in compatible
 * releases.
 */
typedef enum cval_status {
    CVAL_STATUS_OK = 0,
    CVAL_STATUS_VALIDATION_FAILED = 1,
    CVAL_STATUS_INVALID_ARGUMENT = 2,
    CVAL_STATUS_OUT_OF_MEMORY = 3,
    CVAL_STATUS_UNSUPPORTED = 4,
    CVAL_STATUS_UNFINALIZED = 5,
    CVAL_STATUS_INVALID_SCHEMA = 6,
    CVAL_STATUS_LIMIT_EXCEEDED = 7,
    CVAL_STATUS_INTERNAL = 8,
    CVAL_STATUS_ABI_MISMATCH = 9,
    CVAL_STATUS_INVALID_STATE = 10
} cval_status_t;

/*
 * Returns a static, human-readable English description of a status code.
 * Unknown values return "unknown status". The returned string is owned by
 * the library, valid for the process lifetime, and never allocated.
 * Thread-safe. Never fails.
 */
CVAL_API CVAL_NODISCARD const char *cval_status_string(cval_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* CVAL_STATUS_H */
