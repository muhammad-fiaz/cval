#include <cval/cval.h>

#include <stdio.h>
#include <string.h>

int main(void) {
    if (strcmp(cval_version(), CVAL_VERSION_STRING) != 0) {
        fprintf(stderr, "version string mismatch\n");
        return 1;
    }
    if (cval_version_major() != CVAL_VERSION_MAJOR || cval_version_minor() != CVAL_VERSION_MINOR ||
        cval_version_patch() != CVAL_VERSION_PATCH) {
        fprintf(stderr, "version component mismatch\n");
        return 1;
    }
    if (cval_abi_version() != CVAL_ABI_VERSION) {
        fprintf(stderr, "ABI version mismatch\n");
        return 1;
    }
    return 0;
}
