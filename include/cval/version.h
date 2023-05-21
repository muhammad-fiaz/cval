#ifndef CVAL_VERSION_H
#define CVAL_VERSION_H

#include <cval/config.h>
#include <cval/export.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CVAL_VERSION_MAJOR 1
#define CVAL_VERSION_MINOR 0
#define CVAL_VERSION_PATCH 0
#define CVAL_VERSION_STRING "1.0.0"

/*
 * Returns the library version as a static NUL-terminated string "MAJOR.MINOR.PATCH".
 * The returned storage is owned by the library and remains valid for the lifetime
 * of the process. This function is thread-safe and never allocates.
 */
CVAL_API CVAL_NODISCARD const char *cval_version(void);

/* Returns the compiled major version. Thread-safe; never allocates. */
CVAL_API CVAL_NODISCARD unsigned int cval_version_major(void);

/* Returns the compiled minor version. Thread-safe; never allocates. */
CVAL_API CVAL_NODISCARD unsigned int cval_version_minor(void);

/* Returns the compiled patch version. Thread-safe; never allocates. */
CVAL_API CVAL_NODISCARD unsigned int cval_version_patch(void);

/*
 * Returns CVAL_ABI_VERSION of the compiled library. A consumer can compare this
 * value with the CVAL_ABI_VERSION it was compiled against to detect a mismatch.
 * Thread-safe; never allocates.
 */
CVAL_API CVAL_NODISCARD unsigned int cval_abi_version(void);

#ifdef __cplusplus
}
#endif

#endif /* CVAL_VERSION_H */
