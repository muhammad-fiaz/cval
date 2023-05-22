#include <cval/status.h>

const char *cval_status_string(cval_status_t status) {
    switch (status) {
        case CVAL_STATUS_OK:
            return "ok";
        case CVAL_STATUS_VALIDATION_FAILED:
            return "validation failed";
        case CVAL_STATUS_INVALID_ARGUMENT:
            return "invalid argument";
        case CVAL_STATUS_OUT_OF_MEMORY:
            return "out of memory";
        case CVAL_STATUS_UNSUPPORTED:
            return "unsupported";
        case CVAL_STATUS_UNFINALIZED:
            return "schema is not finalized";
        case CVAL_STATUS_INVALID_SCHEMA:
            return "invalid schema";
        case CVAL_STATUS_LIMIT_EXCEEDED:
            return "limit exceeded";
        case CVAL_STATUS_INTERNAL:
            return "internal error";
        case CVAL_STATUS_ABI_MISMATCH:
            return "ABI mismatch";
        case CVAL_STATUS_INVALID_STATE:
            return "invalid state";
        default:
            return "unknown status";
    }
}
