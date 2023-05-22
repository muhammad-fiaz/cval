#ifndef CVAL_INTERNAL_UTIL_H
#define CVAL_INTERNAL_UTIL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static inline bool cval__is_digit(char c) {
    return c >= '0' && c <= '9';
}

static inline bool cval__is_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static inline bool cval__is_alnum(char c) {
    return cval__is_alpha(c) || cval__is_digit(c);
}

static inline bool cval__is_hex(char c) {
    return cval__is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static inline char cval__ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char) (c + ('a' - 'A')) : c;
}

static inline bool cval__ascii_equal_ci(const char *lhs, const char *rhs, size_t length) {
    for (size_t i = 0; i < length; ++i) {
        if (cval__ascii_lower(lhs[i]) != cval__ascii_lower(rhs[i])) {
            return false;
        }
    }
    return true;
}

static inline bool cval__bytes_equal(const char *lhs, size_t lhs_len, const char *rhs,
                                     size_t rhs_len) {
    if (lhs_len != rhs_len) {
        return false;
    }
    if (lhs_len == 0) {
        return true;
    }
    if (lhs == NULL || rhs == NULL) {
        return false;
    }
    for (size_t i = 0; i < lhs_len; ++i) {
        if (lhs[i] != rhs[i]) {
            return false;
        }
    }
    return true;
}

static inline bool cval__is_power_of_two(size_t value) {
    return value != 0 && (value & (value - 1u)) == 0;
}

#endif /* CVAL_INTERNAL_UTIL_H */
