#include <cval/format.h>

#include "internal/util.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------------- */
/* Shared helpers                                                            */
/* ------------------------------------------------------------------------- */

static bool valid_scheme(const char *data, size_t length) {
    if (length == 0 || length > 32u || !cval__is_alpha(data[0])) {
        return false;
    }
    for (size_t i = 1; i < length; ++i) {
        char c = data[i];
        if (!cval__is_alnum(c) && c != '+' && c != '-' && c != '.') {
            return false;
        }
    }
    return true;
}

static bool valid_percent_at(const char *data, size_t length, size_t index) {
    return index + 2u < length && cval__is_hex(data[index + 1u]) && cval__is_hex(data[index + 2u]);
}

static bool parse_uint(const char *data, size_t length, unsigned int *out) {
    if (length == 0 || length > 9u) {
        return false;
    }
    unsigned int value = 0;
    for (size_t i = 0; i < length; ++i) {
        if (!cval__is_digit(data[i])) {
            return false;
        }
        value = value * 10u + (unsigned int) (data[i] - '0');
    }
    *out = value;
    return true;
}

/* ------------------------------------------------------------------------- */
/* Network formats                                                           */
/* ------------------------------------------------------------------------- */

static bool valid_ipv4(const char *data, size_t length) {
    if (length < 7u || length > 15u) {
        return false;
    }
    size_t position = 0;
    for (int octet = 0; octet < 4; ++octet) {
        size_t start = position;
        unsigned int value = 0;
        while (position < length && data[position] != '.') {
            if (!cval__is_digit(data[position]) || position - start >= 3u) {
                return false;
            }
            value = value * 10u + (unsigned int) (data[position] - '0');
            position++;
        }
        size_t digits = position - start;
        if (digits == 0 || value > 255u) {
            return false;
        }
        if (digits > 1u && data[start] == '0') {
            return false;
        }
        if (octet < 3) {
            if (position >= length || data[position] != '.') {
                return false;
            }
            position++;
        }
    }
    return position == length;
}

static bool valid_ipv6(const char *data, size_t length) {
    if (length < 2u || length > 45u) {
        return false;
    }
    size_t position = 0;
    int groups = 0;
    bool compressed = false;

    if (data[0] == ':') {
        if (length < 2u || data[1] != ':') {
            return false;
        }
        compressed = true;
        position = 2u;
        if (position == length) {
            return true;
        }
    }

    while (position < length) {
        size_t start = position;
        while (position < length && data[position] != ':') {
            position++;
        }
        size_t token_length = position - start;
        if (token_length == 0) {
            return false;
        }
        bool has_dot = false;
        for (size_t i = start; i < position; ++i) {
            if (data[i] == '.') {
                has_dot = true;
                break;
            }
        }
        if (has_dot) {
            if (position != length || !valid_ipv4(data + start, token_length)) {
                return false;
            }
            groups += 2;
            break;
        }
        if (token_length > 4u) {
            return false;
        }
        for (size_t i = start; i < position; ++i) {
            if (!cval__is_hex(data[i])) {
                return false;
            }
        }
        groups++;
        if (position < length) {
            /* data[position] is ':'. */
            position++;
            if (position == length) {
                return false;
            }
            if (data[position] == ':') {
                if (compressed) {
                    return false;
                }
                compressed = true;
                position++;
                if (position == length) {
                    break;
                }
            }
        }
    }

    return compressed ? groups < 8 : groups == 8;
}

static bool valid_hostname_profile(const char *data, size_t length, bool require_domain) {
    if (length == 0 || length > 253u) {
        return false;
    }
    size_t labels = 0;
    size_t label_length = 0;
    size_t last_label_start = 0;
    for (size_t i = 0; i < length; ++i) {
        char c = data[i];
        if (c == '.') {
            if (label_length == 0 || data[i - 1u] == '-') {
                return false;
            }
            labels++;
            label_length = 0;
        } else {
            if (label_length == 0) {
                if (c == '-') {
                    return false;
                }
                last_label_start = i;
            }
            if (!cval__is_alnum(c) && c != '-') {
                return false;
            }
            label_length++;
            if (label_length > 63u) {
                return false;
            }
        }
    }
    if (label_length == 0 || data[length - 1u] == '-') {
        return false;
    }
    labels++;
    if (!require_domain) {
        return true;
    }
    if (labels < 2u || label_length < 2u) {
        return false;
    }
    for (size_t i = last_label_start; i < length; ++i) {
        if (!cval__is_alpha(data[i])) {
            return false;
        }
    }
    return true;
}

static bool valid_email(const char *data, size_t length) {
    if (length > 254u) {
        return false;
    }
    size_t at = length;
    for (size_t i = 0; i < length; ++i) {
        if (data[i] == '@') {
            if (at != length) {
                return false;
            }
            at = i;
        }
    }
    if (at == length || at == 0 || at > 64u || at + 1u >= length) {
        return false;
    }
    const char *local = data;
    const size_t local_length = at;
    if (local[0] == '.' || local[local_length - 1u] == '.') {
        return false;
    }
    for (size_t i = 0; i < local_length; ++i) {
        char c = local[i];
        if (c == '.') {
            if (i + 1u < local_length && local[i + 1u] == '.') {
                return false;
            }
            continue;
        }
        if (!cval__is_alnum(c) && c != '!' && c != '#' && c != '$' && c != '%' && c != '&' &&
            c != '\'' && c != '*' && c != '+' && c != '-' && c != '/' && c != '=' && c != '?' &&
            c != '^' && c != '_' && c != '`' && c != '{' && c != '|' && c != '}' && c != '~') {
            return false;
        }
    }
    return valid_hostname_profile(data + at + 1u, length - at - 1u, true);
}

static bool valid_userinfo(const char *data, size_t length) {
    if (length == 0) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        char c = data[i];
        if (c == '%') {
            if (!valid_percent_at(data, length, i)) {
                return false;
            }
            i += 2u;
            continue;
        }
        if (!cval__is_alnum(c) && c != '-' && c != '.' && c != '_' && c != '~' && c != '!' &&
            c != '$' && c != '&' && c != '\'' && c != '(' && c != ')' && c != '*' && c != '+' &&
            c != ',' && c != ';' && c != '=' && c != ':') {
            return false;
        }
    }
    return true;
}

static bool valid_port(const char *data, size_t length) {
    unsigned int value = 0;
    if (length == 0 || length > 5u) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        if (!cval__is_digit(data[i])) {
            return false;
        }
        value = value * 10u + (unsigned int) (data[i] - '0');
    }
    return value <= 65535u;
}

static bool valid_url_component(const char *data, size_t length, bool allow_slash, bool allow_question) {
    for (size_t i = 0; i < length; ++i) {
        char c = data[i];
        if (c == '%') {
            if (!valid_percent_at(data, length, i)) {
                return false;
            }
            i += 2u;
            continue;
        }
        if (cval__is_alnum(c) || c == '-' || c == '.' || c == '_' || c == '~' || c == '!' ||
            c == '$' || c == '&' || c == '\'' || c == '(' || c == ')' || c == '*' || c == '+' ||
            c == ',' || c == ';' || c == '=' || c == ':' || c == '@') {
            continue;
        }
        if ((allow_slash && c == '/') || (allow_question && c == '?')) {
            continue;
        }
        return false;
    }
    return true;
}

static bool valid_url(const char *data, size_t length) {
    if (length == 0 || length > 2048u) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        unsigned char c = (unsigned char) data[i];
        if (c <= 0x20u || c >= 0x7Fu) {
            return false;
        }
    }
    size_t colon = 0;
    while (colon < length && data[colon] != ':') {
        colon++;
    }
    if (colon + 2u >= length || data[colon + 1u] != '/' || data[colon + 2u] != '/' ||
        !valid_scheme(data, colon)) {
        return false;
    }
    size_t authority_start = colon + 3u;
    size_t authority_end = authority_start;
    while (authority_end < length && data[authority_end] != '/' && data[authority_end] != '?' &&
           data[authority_end] != '#') {
        authority_end++;
    }
    if (authority_end == authority_start) {
        return false;
    }

    const char *authority = data + authority_start;
    size_t authority_length = authority_end - authority_start;
    size_t at = authority_length;
    for (size_t i = 0; i < authority_length; ++i) {
        if (authority[i] == '@') {
            if (at != authority_length) {
                return false;
            }
            at = i;
        }
    }
    if (at != authority_length) {
        if (!valid_userinfo(authority, at)) {
            return false;
        }
    }
    const char *host_port = authority + (at == authority_length ? 0 : at + 1u);
    size_t host_port_length = authority_length - (at == authority_length ? 0 : at + 1u);
    if (host_port_length == 0) {
        return false;
    }

    if (host_port[0] == '[') {
        size_t close = 1;
        while (close < host_port_length && host_port[close] != ']') {
            close++;
        }
        if (close == host_port_length || !valid_ipv6(host_port + 1u, close - 1u)) {
            return false;
        }
        if (close + 1u < host_port_length) {
            if (host_port[close + 1u] != ':' ||
                !valid_port(host_port + close + 2u, host_port_length - close - 2u)) {
                return false;
            }
        }
    } else {
        size_t port_colon = host_port_length;
        for (size_t i = 0; i < host_port_length; ++i) {
            if (host_port[i] == ':') {
                if (port_colon != host_port_length) {
                    return false;
                }
                port_colon = i;
            }
        }
        size_t host_length = port_colon;
        if (host_length == 0) {
            return false;
        }
        if (port_colon < host_port_length &&
            !valid_port(host_port + port_colon + 1u, host_port_length - port_colon - 1u)) {
            return false;
        }
        bool numeric_host = true;
        for (size_t i = 0; i < host_length; ++i) {
            if (!cval__is_digit(host_port[i]) && host_port[i] != '.') {
                numeric_host = false;
                break;
            }
        }
        if (numeric_host) {
            if (!valid_ipv4(host_port, host_length)) {
                return false;
            }
        } else if (!valid_hostname_profile(host_port, host_length, false)) {
            return false;
        }
    }

    size_t position = authority_end;
    if (position < length && data[position] == '/') {
        size_t start = position;
        while (position < length && data[position] != '?' && data[position] != '#') {
            position++;
        }
        if (!valid_url_component(data + start, position - start, true, false)) {
            return false;
        }
    }
    if (position < length && data[position] == '?') {
        size_t start = ++position;
        while (position < length && data[position] != '#') {
            position++;
        }
        if (!valid_url_component(data + start, position - start, true, true)) {
            return false;
        }
    }
    if (position < length && data[position] == '#') {
        size_t start = ++position;
        while (position < length) {
            position++;
        }
        if (!valid_url_component(data + start, position - start, true, true)) {
            return false;
        }
    }
    return position == length;
}

static bool valid_uri(const char *data, size_t length) {
    if (length == 0 || length > 2048u) {
        return false;
    }
    size_t colon = 0;
    while (colon < length && data[colon] != ':') {
        colon++;
    }
    if (colon == length || colon + 1u >= length || !valid_scheme(data, colon)) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        unsigned char c = (unsigned char) data[i];
        if (c <= 0x20u || c >= 0x7Fu) {
            return false;
        }
    }
    for (size_t i = colon + 1u; i < length; ++i) {
        char c = data[i];
        if (c == '%') {
            if (!valid_percent_at(data, length, i)) {
                return false;
            }
            i += 2u;
            continue;
        }
        if (cval__is_alnum(c) || c == '-' || c == '.' || c == '_' || c == '~' || c == ':' ||
            c == '/' || c == '?' || c == '#' || c == '[' || c == ']' || c == '@' || c == '!' ||
            c == '$') {
            continue;
        }
        if (c == '&' || c == '\'' || c == '(' || c == ')' || c == '*' || c == '+' || c == ',' ||
            c == ';' || c == '=') {
            continue;
        }
        return false;
    }
    return true;
}

/* ------------------------------------------------------------------------- */
/* Identifiers and binary encodings                                          */
/* ------------------------------------------------------------------------- */

static bool valid_uuid(const char *data, size_t length) {
    if (length != 36u) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        if (i == 8u || i == 13u || i == 18u || i == 23u) {
            if (data[i] != '-') {
                return false;
            }
        } else if (!cval__is_hex(data[i])) {
            return false;
        }
    }
    return true;
}

static bool valid_slug(const char *data, size_t length) {
    if (length == 0 || length > 128u || data[0] == '-' || data[length - 1u] == '-') {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        char c = data[i];
        if (c == '-') {
            if (i + 1u < length && data[i + 1u] == '-') {
                return false;
            }
        } else if (!((c >= 'a' && c <= 'z') || cval__is_digit(c))) {
            return false;
        }
    }
    return true;
}

static bool valid_hex(const char *data, size_t length) {
    if (length < 2u || (length % 2u) != 0) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        if (!cval__is_hex(data[i])) {
            return false;
        }
    }
    return true;
}

static int base64_value(char c) {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    if (c == '+') {
        return 62;
    }
    if (c == '/') {
        return 63;
    }
    return -1;
}

static bool valid_base64(const char *data, size_t length) {
    if (length < 4u || (length % 4u) != 0) {
        return false;
    }
    size_t padding = 0;
    while (padding < 2u && length - 1u - padding < length &&
           data[length - 1u - padding] == '=') {
        padding++;
    }
    if (length - padding == 0) {
        return false;
    }
    for (size_t i = 0; i < length - padding; ++i) {
        if (base64_value(data[i]) < 0) {
            return false;
        }
    }
    for (size_t i = length - padding; i < length; ++i) {
        if (data[i] != '=') {
            return false;
        }
    }
    int last = base64_value(data[length - padding - 1u]);
    if (padding == 1u && (last & 0x3) != 0) {
        return false;
    }
    if (padding == 2u && (last & 0xF) != 0) {
        return false;
    }
    return true;
}

/* ------------------------------------------------------------------------- */
/* Date, time, and semantic version                                          */
/* ------------------------------------------------------------------------- */

static bool is_leap_year(unsigned int year) {
    return (year % 4u == 0 && year % 100u != 0) || year % 400u == 0;
}

static unsigned int days_in_month(unsigned int year, unsigned int month) {
    static const unsigned int days[12] = {31u, 28u, 31u, 30u, 31u, 30u,
                                          31u, 31u, 30u, 31u, 30u, 31u};
    if (month == 2u && is_leap_year(year)) {
        return 29u;
    }
    return days[month - 1u];
}

static bool valid_date(const char *data, size_t length) {
    if (length != 10u || data[4] != '-' || data[7] != '-') {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        if (i != 4u && i != 7u && !cval__is_digit(data[i])) {
            return false;
        }
    }
    unsigned int year = 0;
    unsigned int month = 0;
    unsigned int day = 0;
    if (!parse_uint(data, 4u, &year) || !parse_uint(data + 5u, 2u, &month) ||
        !parse_uint(data + 8u, 2u, &day)) {
        return false;
    }
    if (month < 1u || month > 12u || day < 1u) {
        return false;
    }
    return day <= days_in_month(year, month);
}

static bool valid_time(const char *data, size_t length, bool require_zone) {
    if (length < 8u || data[2] != ':' || data[5] != ':') {
        return false;
    }
    unsigned int hour = 0;
    unsigned int minute = 0;
    unsigned int second = 0;
    if (!parse_uint(data, 2u, &hour) || !parse_uint(data + 3u, 2u, &minute) ||
        !parse_uint(data + 6u, 2u, &second)) {
        return false;
    }
    if (hour > 23u || minute > 59u || second > 59u) {
        return false;
    }
    size_t position = 8u;
    if (position < length && data[position] == '.') {
        position++;
        size_t fraction_start = position;
        while (position < length && cval__is_digit(data[position])) {
            position++;
        }
        size_t fraction_length = position - fraction_start;
        if (fraction_length == 0 || fraction_length > 9u) {
            return false;
        }
    }
    if (position == length) {
        return !require_zone;
    }
    if (data[position] == 'Z') {
        return position + 1u == length;
    }
    if (data[position] == '+' || data[position] == '-') {
        if (position + 6u != length) {
            return false;
        }
        unsigned int zone_hour = 0;
        unsigned int zone_minute = 0;
        if (data[position + 3u] != ':' ||
            !parse_uint(data + position + 1u, 2u, &zone_hour) ||
            !parse_uint(data + position + 4u, 2u, &zone_minute)) {
            return false;
        }
        return zone_hour <= 23u && zone_minute <= 59u;
    }
    return false;
}

static bool valid_datetime(const char *data, size_t length) {
    if (length < 20u || length > 35u || data[10] != 'T') {
        return false;
    }
    return valid_date(data, 10u) && valid_time(data + 11u, length - 11u, true);
}

static bool valid_semver_numeric(const char *data, size_t length) {
    if (length == 0 || (length > 1u && data[0] == '0')) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        if (!cval__is_digit(data[i])) {
            return false;
        }
    }
    return true;
}

static bool valid_semver_prerelease(const char *data, size_t length) {
    if (length == 0) {
        return false;
    }
    size_t start = 0;
    for (size_t i = 0; i <= length; ++i) {
        if (i == length || data[i] == '.') {
            size_t identifier_length = i - start;
            if (identifier_length == 0) {
                return false;
            }
            bool all_digits = true;
            for (size_t j = start; j < i; ++j) {
                char c = data[j];
                if (!cval__is_alnum(c) && c != '-') {
                    return false;
                }
                if (!cval__is_digit(c)) {
                    all_digits = false;
                }
            }
            if (all_digits && !valid_semver_numeric(data + start, identifier_length)) {
                return false;
            }
            start = i + 1u;
        }
    }
    return true;
}

static bool valid_semver_build(const char *data, size_t length) {
    if (length == 0) {
        return false;
    }
    size_t start = 0;
    for (size_t i = 0; i <= length; ++i) {
        if (i == length || data[i] == '.') {
            if (i == start) {
                return false;
            }
            for (size_t j = start; j < i; ++j) {
                if (!cval__is_alnum(data[j]) && data[j] != '-') {
                    return false;
                }
            }
            start = i + 1u;
        }
    }
    return true;
}

static bool valid_semver(const char *data, size_t length) {
    if (length == 0 || length > 256u) {
        return false;
    }
    size_t position = 0;
    for (int component = 0; component < 3; ++component) {
        size_t start = position;
        while (position < length && data[position] != '.' && data[position] != '-' &&
               data[position] != '+') {
            position++;
        }
        if (!valid_semver_numeric(data + start, position - start)) {
            return false;
        }
        if (component < 2) {
            if (position >= length || data[position] != '.') {
                return false;
            }
            position++;
        }
    }
    if (position < length && data[position] == '-') {
        position++;
        size_t start = position;
        while (position < length && data[position] != '+') {
            position++;
        }
        if (!valid_semver_prerelease(data + start, position - start)) {
            return false;
        }
    }
    if (position < length && data[position] == '+') {
        position++;
        if (!valid_semver_build(data + position, length - position)) {
            return false;
        }
        position = length;
    }
    return position == length;
}

/* ------------------------------------------------------------------------- */
/* Public API                                                                */
/* ------------------------------------------------------------------------- */

bool cval_format_is_valid(cval_format_t format, const char *data, size_t length) {
    if (data == NULL || length == 0) {
        return false;
    }
    switch (format) {
        case CVAL_FORMAT_EMAIL:
            return valid_email(data, length);
        case CVAL_FORMAT_URL:
            return valid_url(data, length);
        case CVAL_FORMAT_URI:
            return valid_uri(data, length);
        case CVAL_FORMAT_UUID:
            return valid_uuid(data, length);
        case CVAL_FORMAT_IPV4:
            return valid_ipv4(data, length);
        case CVAL_FORMAT_IPV6:
            return valid_ipv6(data, length);
        case CVAL_FORMAT_HOSTNAME:
            return valid_hostname_profile(data, length, false);
        case CVAL_FORMAT_DOMAIN:
            return valid_hostname_profile(data, length, true);
        case CVAL_FORMAT_SLUG:
            return valid_slug(data, length);
        case CVAL_FORMAT_HEX:
            return valid_hex(data, length);
        case CVAL_FORMAT_BASE64:
            return valid_base64(data, length);
        case CVAL_FORMAT_DATE:
            return valid_date(data, length);
        case CVAL_FORMAT_TIME:
            return valid_time(data, length, false);
        case CVAL_FORMAT_DATETIME:
            return valid_datetime(data, length);
        case CVAL_FORMAT_SEMVER:
            return valid_semver(data, length);
        default:
            return false;
    }
}

const char *cval_format_name(cval_format_t format) {
    switch (format) {
        case CVAL_FORMAT_NONE:
            return "none";
        case CVAL_FORMAT_EMAIL:
            return "email";
        case CVAL_FORMAT_URL:
            return "url";
        case CVAL_FORMAT_URI:
            return "uri";
        case CVAL_FORMAT_UUID:
            return "uuid";
        case CVAL_FORMAT_IPV4:
            return "ipv4";
        case CVAL_FORMAT_IPV6:
            return "ipv6";
        case CVAL_FORMAT_HOSTNAME:
            return "hostname";
        case CVAL_FORMAT_DOMAIN:
            return "domain";
        case CVAL_FORMAT_SLUG:
            return "slug";
        case CVAL_FORMAT_HEX:
            return "hex";
        case CVAL_FORMAT_BASE64:
            return "base64";
        case CVAL_FORMAT_DATE:
            return "date";
        case CVAL_FORMAT_TIME:
            return "time";
        case CVAL_FORMAT_DATETIME:
            return "datetime";
        case CVAL_FORMAT_SEMVER:
            return "semver";
        default:
            return "unknown";
    }
}
