#include <cval/version.h>

const char *cval_version(void) {
    return CVAL_VERSION_STRING;
}

unsigned int cval_version_major(void) {
    return (unsigned int) CVAL_VERSION_MAJOR;
}

unsigned int cval_version_minor(void) {
    return (unsigned int) CVAL_VERSION_MINOR;
}

unsigned int cval_version_patch(void) {
    return (unsigned int) CVAL_VERSION_PATCH;
}

unsigned int cval_abi_version(void) {
    return (unsigned int) CVAL_ABI_VERSION;
}
