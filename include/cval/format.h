#ifndef CVAL_FORMAT_H
#define CVAL_FORMAT_H

#include <cval/export.h>

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Built-in string format profiles.
 *
 * These validators recognize practical, explicitly bounded profiles. They are
 * byte-oriented ASCII validators and are NOT full implementations of the
 * underlying RFCs or ISO standards. Enum values are ABI-stable and append-only.
 */
typedef enum cval_format {
    CVAL_FORMAT_NONE = 0,

    /*
     * Practical email dot-atom profile: local@domain, total length <= 254,
     * local part 1..64 ASCII characters from [A-Za-z0-9!#$%&'*+-/=?^_`{|}~]
     * with single dots only between atoms; domain has at least two labels,
     * each 1..63 characters [A-Za-z0-9-], no leading/trailing hyphen, and the
     * final label is 2..63 ASCII letters. Quoted local parts, comments,
     * address literals, and internationalized addresses are not supported.
     */
    CVAL_FORMAT_EMAIL = 1,

    /*
     * Absolute URL with an explicit authority: scheme://authority[path][?query][#fragment].
     * Scheme is 1..32 characters [A-Za-z][A-Za-z0-9+.-]*. The authority may
     * contain userinfo, a bracketed IPv6 literal or IPv4/hostname host, and an
     * optional decimal port 0..65535. Only printable ASCII is accepted,
     * whitespace and control bytes are rejected, and every '%' must introduce
     * two hexadecimal digits. Total length <= 2048. No scheme-specific rules
     * (for example HTTP semantics) are applied.
     */
    CVAL_FORMAT_URL = 2,

    /*
     * Generic absolute URI: scheme ":" hier-part ["?" query] ["#" fragment].
     * Scheme is 1..32 characters [A-Za-z][A-Za-z0-9+.-]*. Only unreserved,
     * reserved, and percent-encoded printable ASCII characters are accepted;
     * whitespace, control bytes, and malformed '%' escapes are rejected.
     * Total length <= 2048. Relative references are not accepted.
     */
    CVAL_FORMAT_URI = 3,

    /* Canonical UUID text: 8-4-4-4-12 hexadecimal digits (36 bytes, any case). */
    CVAL_FORMAT_UUID = 4,

    /* Dotted-decimal IPv4 with exactly four octets 0..255 and no leading zeros. */
    CVAL_FORMAT_IPV4 = 5,

    /*
     * IPv6 text form per RFC 4291 section 2.2: up to eight 1..4-digit hex
     * groups, at most one "::" compression, and an optional embedded IPv4 tail.
     * Zone identifiers and brackets are not accepted.
     */
    CVAL_FORMAT_IPV6 = 6,

    /*
     * RFC 1123-style hostname: one or more dot-separated labels of 1..63
     * ASCII letters, digits, or hyphens; labels do not start or end with a
     * hyphen; total length 1..253; no trailing dot; no underscores.
     */
    CVAL_FORMAT_HOSTNAME = 7,

    /*
     * Hostname syntax with at least two labels and a final label of 2..63
     * ASCII letters. Total length 2..253. No trailing dot.
     */
    CVAL_FORMAT_DOMAIN = 8,

    /*
     * Lowercase slug: 1..128 bytes, one or more segments of [a-z0-9] separated
     * by a single '-', with no leading, trailing, or consecutive hyphens.
     */
    CVAL_FORMAT_SLUG = 9,

    /* Even-length, non-empty string of hexadecimal digits; no 0x prefix. */
    CVAL_FORMAT_HEX = 10,

    /*
     * Standard padded Base64 (RFC 4648 section 4): non-empty, length a
     * multiple of four, alphabet [A-Za-z0-9+/], at most two '=' padding bytes
     * at the end, and zero unused bits in the final quantum. No whitespace or
     * URL-safe alphabet.
     */
    CVAL_FORMAT_BASE64 = 11,

    /*
     * Proleptic Gregorian calendar date "YYYY-MM-DD": exactly 10 bytes, year
     * 0000..9999, month 01..12, and a day valid for that month and leap year.
     */
    CVAL_FORMAT_DATE = 12,

    /*
     * ISO 8601 time profile "hh:mm:ss[.fraction][Z|+hh:mm|-hh:mm]": hours
     * 00..23, minutes 00..59, seconds 00..59 (no leap second 60), fraction
     * 1..9 digits, and optional zone offset with hours 00..23 and minutes
     * 00..59. Lowercase 'z' and a missing colon in the offset are rejected.
     */
    CVAL_FORMAT_TIME = 13,

    /*
     * Date-time profile: DATE + 'T' + hh:mm:ss[.fraction] + mandatory zone
     * ('Z' or '+hh:mm'/'-hh:mm'). The date and time components follow the
     * DATE and TIME profiles; 'T' and 'Z' must be uppercase. Total length
     * 20..35. No offset-vs-local consistency is checked.
     */
    CVAL_FORMAT_DATETIME = 14,

    /*
     * Semantic Versioning 2.0.0: MAJOR.MINOR.PATCH[-prerelease][+build].
     * Numeric identifiers have no leading zeros unless they are exactly "0";
     * prerelease and build identifiers are dot-separated non-empty strings of
     * ASCII alphanumerics and hyphens. Total length <= 256. A leading "v" is
     * rejected.
     */
    CVAL_FORMAT_SEMVER = 15
} cval_format_t;

/*
 * Returns true when data[0..length) conforms to format. data may be NULL only
 * when length is zero. All supported formats reject the empty string. The
 * function is byte-oriented, linear-time in length (with small bounded
 * lookahead), never allocates, and is thread-safe.
 */
CVAL_API CVAL_NODISCARD bool cval_format_is_valid(cval_format_t format, const char *data,
                                                  size_t length);

/*
 * Returns a static lowercase name for a format ("email", "uuid", ...), or
 * "none" for CVAL_FORMAT_NONE and "unknown" for unrecognized values. The
 * returned string is owned by the library and never allocated. Thread-safe.
 */
CVAL_API CVAL_NODISCARD const char *cval_format_name(cval_format_t format);

#ifdef __cplusplus
}
#endif

#endif /* CVAL_FORMAT_H */
