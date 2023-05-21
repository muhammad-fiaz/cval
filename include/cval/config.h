#ifndef CVAL_CONFIG_H
#define CVAL_CONFIG_H

/*
 * Public compile-time limits of the CVAL 1.x ABI.
 *
 * These values are part of the documented ABI. Increasing a capacity in a
 * future release does not change existing function signatures, but callers
 * should not assume that a later release keeps the same value.
 */

/* Inline capacities include the trailing NUL byte. */
#define CVAL_ERROR_FIELD_CAPACITY 64u
#define CVAL_ERROR_PATH_CAPACITY 192u
#define CVAL_ERROR_MESSAGE_CAPACITY 192u
#define CVAL_ERROR_CONSTRAINT_CAPACITY 96u

/* Defaults used when a zero value is supplied for a configurable limit. */
#define CVAL_DEFAULT_MAX_ERRORS 16u
#define CVAL_DEFAULT_MAX_DEPTH 64u

/* Hard upper bound accepted for cval_validation_options_t::max_depth. */
#define CVAL_MAX_DEPTH_LIMIT 256u

/* ABI version of the compiled library. */
#define CVAL_ABI_VERSION 1u

#endif /* CVAL_CONFIG_H */
