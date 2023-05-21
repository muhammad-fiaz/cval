#include <cval/config.h>
#include <cval/export.h>
#include <cval/version.h>
#include <cval/cval.h>

#include <string.h>

int main(void) {
    return strcmp(cval_version(), CVAL_VERSION_STRING) == 0 ? 0 : 1;
}
