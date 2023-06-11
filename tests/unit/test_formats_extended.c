#include <cval/cval.h>

#include "test_harness.h"

#include <string.h>

static bool valid(cval_format_t format, const char *text) {
    return cval_format_is_valid(format, text, strlen(text));
}

static void check_list(cval_format_t format, const char *const *values, size_t count,
                       bool expected) {
    for (size_t i = 0; i < count; ++i) {
        bool actual = valid(format, values[i]);
        if (actual != expected) {
            fprintf(stderr, "format %s input \"%s\": got %d expected %d\n",
                    cval_format_name(format), values[i], (int) actual, (int) expected);
        }
        CHECK(actual == expected);
    }
}

static void test_network_formats(void) {
    const char *good_ipv4[] = {"0.0.0.0", "127.0.0.1", "255.255.255.255", "192.168.1.1",
                               "10.0.0.1"};
    const char *bad_ipv4[] = {"", "1.2.3", "1.2.3.4.5", "256.0.0.1", "1.2.3.-1", "01.2.3.4",
                              "1.02.3.4", "1.2.3.4 ", " 1.2.3.4", "1.2.3.4\n", "a.b.c.d",
                              "1.2.3.", ".1.2.3", "1..2.3"};
    check_list(CVAL_FORMAT_IPV4, good_ipv4, sizeof(good_ipv4) / sizeof(good_ipv4[0]), true);
    check_list(CVAL_FORMAT_IPV4, bad_ipv4, sizeof(bad_ipv4) / sizeof(bad_ipv4[0]), false);

    const char *good_ipv6[] = {
        "::", "::1", "2001:db8::1", "fe80::1", "2001:0db8:85a3:0000:0000:8a2e:0370:7334",
        "2001:db8:85a3::8a2e:370:7334", "::ffff:192.0.2.128", "1:2:3:4:5:6:7:8",
        "1:2:3:4:5:6:192.0.2.1",
    };
    const char *bad_ipv6[] = {
        "", ":", ":::", "1:2:3:4:5:6:7", "1:2:3:4:5:6:7:8:9", "1::2::3", "2001:db8::g",
        "12345::1", "::ffff:192.0.2.999", "2001:db8::1%eth0", "[::1]", "2001:db8::1 ",
        " 2001:db8::1", "1:2:3:4:5:6:7:8::", "::1:2:3:4:5:6:7:8",
    };
    check_list(CVAL_FORMAT_IPV6, good_ipv6, sizeof(good_ipv6) / sizeof(good_ipv6[0]), true);
    check_list(CVAL_FORMAT_IPV6, bad_ipv6, sizeof(bad_ipv6) / sizeof(bad_ipv6[0]), false);

    const char *good_hostnames[] = {"localhost", "example.com", "a-b.c-d", "a", "123",
                                    "xn--bcher-kva.example"};
    const char *bad_hostnames[] = {"", "-example.com", "example-.com", "example..com",
                                   ".example.com", "example.com.", "exa_mple.com",
                                   "example.com ", "exa mple.com"};
    check_list(CVAL_FORMAT_HOSTNAME, good_hostnames,
               sizeof(good_hostnames) / sizeof(good_hostnames[0]), true);
    check_list(CVAL_FORMAT_HOSTNAME, bad_hostnames,
               sizeof(bad_hostnames) / sizeof(bad_hostnames[0]), false);

    const char *good_domains[] = {"example.com", "a-b.c-d.co.uk", "xn--bcher-kva.example"};
    const char *bad_domains[] = {"localhost", "example.c", "example.123", "a..com",
                                 "example.com."};
    check_list(CVAL_FORMAT_DOMAIN, good_domains, sizeof(good_domains) / sizeof(good_domains[0]),
               true);
    check_list(CVAL_FORMAT_DOMAIN, bad_domains, sizeof(bad_domains) / sizeof(bad_domains[0]),
               false);

    /* Hostname label length limits. */
    char long_label[70];
    memset(long_label, 'a', 63);
    long_label[63] = '\0';
    CHECK(valid(CVAL_FORMAT_HOSTNAME, long_label));
    memset(long_label, 'a', 64);
    long_label[64] = '\0';
    CHECK(!valid(CVAL_FORMAT_HOSTNAME, long_label));
}

static void test_encoded_formats(void) {
    const char *good_slugs[] = {"a", "hello-world", "a1-b2-c3", "0", "one-two-three"};
    const char *bad_slugs[] = {"", "Hello", "-leading", "trailing-", "two--hyphens", "under_score",
                               "with space", "caf\xC3\xA9"};
    check_list(CVAL_FORMAT_SLUG, good_slugs, sizeof(good_slugs) / sizeof(good_slugs[0]), true);
    check_list(CVAL_FORMAT_SLUG, bad_slugs, sizeof(bad_slugs) / sizeof(bad_slugs[0]), false);

    const char *good_hex[] = {"00", "deadBEEF", "0123456789abcdef", "ABCDEF"};
    const char *bad_hex[] = {"", "0", "abc", "0x12", "gg", "12 34", "12\n"};
    check_list(CVAL_FORMAT_HEX, good_hex, sizeof(good_hex) / sizeof(good_hex[0]), true);
    check_list(CVAL_FORMAT_HEX, bad_hex, sizeof(bad_hex) / sizeof(bad_hex[0]), false);

    const char *good_base64[] = {"TWFu", "TQ==", "TWE=", "YWJjZA==", "AAAA", "////", "++++"};
    const char *bad_base64[] = {"", "TQ", "TWE", "TWFu=", "TQ=", "====", "TW=u", "TWFu\n",
                                "TW-=", "AB==", "A===", "AAAA===="};
    check_list(CVAL_FORMAT_BASE64, good_base64, sizeof(good_base64) / sizeof(good_base64[0]),
               true);
    check_list(CVAL_FORMAT_BASE64, bad_base64, sizeof(bad_base64) / sizeof(bad_base64[0]),
               false);
}

static void test_date_time_formats(void) {
    const char *good_dates[] = {"2024-02-29", "2023-02-28", "0000-01-01", "9999-12-31",
                                "2000-02-29", "2024-12-31"};
    const char *bad_dates[] = {"", "2023-02-29", "1900-02-29", "2023-13-01", "2023-00-01",
                               "2023-01-00", "2023-04-31", "2023-1-01", "2023-01-1",
                               "2023/01/01", "2023-01-01 ", "2023-01-01T"};
    check_list(CVAL_FORMAT_DATE, good_dates, sizeof(good_dates) / sizeof(good_dates[0]), true);
    check_list(CVAL_FORMAT_DATE, bad_dates, sizeof(bad_dates) / sizeof(bad_dates[0]), false);

    const char *good_times[] = {"00:00:00", "23:59:59", "12:30:45.123", "12:30:45.123456789",
                                "12:30:45Z", "12:30:45+05:30", "12:30:45-08:00",
                                "00:00:00.5+00:00"};
    const char *bad_times[] = {"", "24:00:00", "12:60:00", "12:00:60", "12:00:00.",
                               "12:00:00.1234567890", "12:00:00z", "12:00:00+0530",
                               "12:00:00+24:00", "12:00:00+05:60", "12:00", "12:00:00 ",
                               " 12:00:00"};
    check_list(CVAL_FORMAT_TIME, good_times, sizeof(good_times) / sizeof(good_times[0]), true);
    check_list(CVAL_FORMAT_TIME, bad_times, sizeof(bad_times) / sizeof(bad_times[0]), false);

    const char *good_datetimes[] = {"2024-02-29T12:30:45Z", "2023-01-01T00:00:00.123+05:30",
                                    "1970-01-01T00:00:00-00:00"};
    const char *bad_datetimes[] = {"", "2024-02-29 12:30:45Z", "2024-02-29T12:30:45",
                                   "2024-02-29t12:30:45Z", "2024-02-29T12:30:45z",
                                   "2023-02-29T12:30:45Z", "2024-02-29T24:00:00Z",
                                   "2024-02-29T12:30:45+24:00"};
    check_list(CVAL_FORMAT_DATETIME, good_datetimes,
               sizeof(good_datetimes) / sizeof(good_datetimes[0]), true);
    check_list(CVAL_FORMAT_DATETIME, bad_datetimes,
               sizeof(bad_datetimes) / sizeof(bad_datetimes[0]), false);
}

static void test_semver_profile(void) {
    const char *good[] = {
        "0.0.0",
        "1.2.3",
        "10.20.30",
        "1.0.0-alpha",
        "1.0.0-alpha.1",
        "1.0.0-0.3.7",
        "1.0.0-x.7.z.92",
        "1.0.0+20130313144700",
        "1.0.0-beta+exp.sha.5114f85",
        "1.0.0-alpha-1",
    };
    const char *bad[] = {
        "",
        "v1.2.3",
        "1.2",
        "1.2.3.4",
        "01.2.3",
        "1.02.3",
        "1.2.03",
        "1.2.3-",
        "1.2.3+",
        "1.2.3-alpha..1",
        "1.2.3-alpha_1",
        "1.2.3 ",
        "1.2.3\n",
        "-1.2.3",
    };
    check_list(CVAL_FORMAT_SEMVER, good, sizeof(good) / sizeof(good[0]), true);
    check_list(CVAL_FORMAT_SEMVER, bad, sizeof(bad) / sizeof(bad[0]), false);

    /* Length limit of 256 bytes. */
    char long_version[300];
    memset(long_version, 'a', sizeof(long_version));
    memcpy(long_version, "1.0.0+", 6);
    CHECK(!cval_format_is_valid(CVAL_FORMAT_SEMVER, long_version, 257));
}

int main(void) {
    RUN_TEST(test_network_formats);
    RUN_TEST(test_encoded_formats);
    RUN_TEST(test_date_time_formats);
    RUN_TEST(test_semver_profile);
    return TEST_SUMMARY();
}
