#include <cval/config.h>
#include <cval/export.h>
#include <cval/version.h>
#include <cval/cval.h>

#include <cstring>
#include <string_view>

int main() {
    const std::string_view version = cval_version();
    return version == CVAL_VERSION_STRING ? 0 : 1;
}
