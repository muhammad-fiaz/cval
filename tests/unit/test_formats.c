#include <cval/cval.h>

#include "test_harness.h"

#include <string.h>

static bool valid(cval_format_t format, const char *text) {
    return cval_format_is_valid(format, text, strlen(text));
}

static void test_format_names(void) {
    CHECK_STR(cval_format_name(CVAL_FORMAT_NONE), "none");
    CHECK_STR(cval_format_name(CVAL_FORMAT_EMAIL), "email");
    CHECK_STR(cval_format_name(CVAL_FORMAT_URL), "url");
    CHECK_STR(cval_format_name(CVAL_FORMAT_URI), "uri");
    CHECK_STR(cval_format_name(CVAL_FORMAT_UUID), "uuid");
    CHECK_STR(cval_format_name(CVAL_FORMAT_IPV4), "ipv4");
    CHECK_STR(cval_format_name(CVAL_FORMAT_IPV6), "ipv6");
    CHECK_STR(cval_format_name(CVAL_FORMAT_HOSTNAME), "hostname");
    CHECK_STR(cval_format_name(CVAL_FORMAT_DOMAIN), "domain");
    CHECK_STR(cval_format_name(CVAL_FORMAT_SLUG), "slug");
    CHECK_STR(cval_format_name(CVAL_FORMAT_HEX), "hex");
    CHECK_STR(cval_format_name(CVAL_FORMAT_BASE64), "base64");
    CHECK_STR(cval_format_name(CVAL_FORMAT_DATE), "date");
    CHECK_STR(cval_format_name(CVAL_FORMAT_TIME), "time");
    CHECK_STR(cval_format_name(CVAL_FORMAT_DATETIME), "datetime");
    CHECK_STR(cval_format_name(CVAL_FORMAT_SEMVER), "semver");
    CHECK_STR(cval_format_name((cval_format_t) 0), "none");
    CHECK_STR(cval_format_name((cval_format_t) 999), "unknown");
    CHECK_STR(cval_format_name((cval_format_t) -5), "unknown");

    /* Every format rejects empty input and NULL with zero length. */
    for (int format = (int) CVAL_FORMAT_EMAIL; format <= (int) CVAL_FORMAT_SEMVER; ++format) {
        CHECK(!cval_format_is_valid((cval_format_t) format, "", 0));
        CHECK(!cval_format_is_valid((cval_format_t) format, NULL, 0));
    }
    CHECK(!cval_format_is_valid(CVAL_FORMAT_NONE, "x", 1));
    CHECK(!cval_format_is_valid((cval_format_t) 999, "x", 1));
    /* Non-zero length with NULL data is rejected. */
    CHECK(!cval_format_is_valid(CVAL_FORMAT_EMAIL, NULL, 3));
}

static void test_email_profile(void) {
    const char *good[] = {
        "user@example.com",
        "first.last+tag@sub.example.co.uk",
        "a@b.co",
        "A!#$%&'*+-/=?^_`{|}~@example.org",
        "1234567890@example.com",
    };
    for (size_t i = 0; i < sizeof(good) / sizeof(good[0]); ++i) {
        CHECK_MSG(valid(CVAL_FORMAT_EMAIL, good[i]), good[i]);
    }
    const char *bad[] = {
        "",
        "plainaddress",
        "@example.com",
        "user@",
        "user@localhost",
        "user@example.c",
        "user@@example.com",
        "user..name@example.com",
        ".user@example.com",
        "user.@example.com",
        "user@-example.com",
        "user@example-.com",
        "user@exa_mple.com",
        "user name@example.com",
        "user@example.com ",
        " user@example.com",
        "user@example.123",
        "user@example.com\n",
        "user@1.2.3.4",
        "user@[127.0.0.1]",
        "\"quoted\"@example.com",
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        CHECK_MSG(!valid(CVAL_FORMAT_EMAIL, bad[i]), bad[i]);
    }
    /* 64-byte local part is accepted, 65 bytes is rejected. */
    char local[80];
    memset(local, 'a', sizeof(local));
    local[64] = '@';
    memcpy(local + 65, "e.co", 5);
    CHECK(valid(CVAL_FORMAT_EMAIL, local));
    memmove(local + 65, local + 64, 6);
    local[64] = 'a';
    CHECK(!valid(CVAL_FORMAT_EMAIL, local));
}

static void test_url_and_uri_profiles(void) {
    const char *good_urls[] = {
        "https://example.com",
        "http://example.com/path?query=1#frag",
        "ftp://user:pass@example.com:21/file.txt",
        "https://[::1]:8080/",
        "https://127.0.0.1/",
        "custom+scheme://host/path%20with%20escape",
        "https://example.com/a%2Fb?x=%41",
    };
    for (size_t i = 0; i < sizeof(good_urls) / sizeof(good_urls[0]); ++i) {
        CHECK_MSG(valid(CVAL_FORMAT_URL, good_urls[i]), good_urls[i]);
    }
    const char *bad_urls[] = {
        "example.com",
        "/relative/path",
        "http://",
        "://example.com",
        "1http://example.com",
        "http:/example.com",
        "http://example.com:65536",
        "http://example.com:abc",
        "http://exa mple.com",
        "http://example.com/%zz",
        "http://example.com/%2",
        "http://example.com/with space",
        "http://[::1/",
        "http://[not-ipv6]/",
        "http://example.com/\x01",
    };
    for (size_t i = 0; i < sizeof(bad_urls) / sizeof(bad_urls[0]); ++i) {
        CHECK_MSG(!valid(CVAL_FORMAT_URL, bad_urls[i]), bad_urls[i]);
    }
    CHECK(valid(CVAL_FORMAT_URL, "https://example.com:65535"));
    CHECK(valid(CVAL_FORMAT_URL, "https://example.com:0"));

    const char *good_uris[] = {
        "urn:isbn:0451450523",
        "mailto:user@example.com",
        "https://example.com/path?q=1#frag",
        "file:///tmp/test.txt",
        "scheme:opaque%20data",
    };
    for (size_t i = 0; i < sizeof(good_uris) / sizeof(good_uris[0]); ++i) {
        CHECK_MSG(valid(CVAL_FORMAT_URI, good_uris[i]), good_uris[i]);
    }
    const char *bad_uris[] = {
        "no-colon",
        ":no-scheme",
        "1scheme:value",
        "http://example.com/space here",
        "urn:bad%2",
        "urn:bad%GG",
        "urn:value\n",
        "urn:val\x7Fue",
    };
    for (size_t i = 0; i < sizeof(bad_uris) / sizeof(bad_uris[0]); ++i) {
        CHECK_MSG(!valid(CVAL_FORMAT_URI, bad_uris[i]), bad_uris[i]);
    }
    /* An absolute URL is also a valid generic URI. */
    CHECK(valid(CVAL_FORMAT_URI, "https://example.com/path"));
    CHECK(valid(CVAL_FORMAT_URI, "urn:isbn:0451450523"));

    /* Total length limits are enforced. */
    char long_url[2100];
    memcpy(long_url, "https://example.com/", 20);
    memset(long_url + 20, 'a', 2040);
    CHECK(!cval_format_is_valid(CVAL_FORMAT_URL, long_url, 2049));
}

static void test_uuid_profile(void) {
    CHECK(valid(CVAL_FORMAT_UUID, "123e4567-e89b-12d3-a456-426614174000"));
    CHECK(valid(CVAL_FORMAT_UUID, "123E4567-E89B-12D3-A456-426614174000"));
    CHECK(valid(CVAL_FORMAT_UUID, "00000000-0000-0000-0000-000000000000"));
    CHECK(valid(CVAL_FORMAT_UUID, "ffffffff-ffff-ffff-ffff-ffffffffffff"));

    const char *bad[] = {
        "123e4567e89b12d3a456426614174000",
        "123e4567-e89b-12d3-a456-42661417400",
        "123e4567-e89b-12d3-a456-4266141740000",
        "{123e4567-e89b-12d3-a456-426614174000}",
        "123e4567-e89b-12d3-a456-42661417400g",
        "123e4567-e89b-12d3-a456_426614174000",
        "123e4567-e89b-12d3-a456-426614174000 ",
        " 123e4567-e89b-12d3-a456-426614174000",
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        CHECK_MSG(!valid(CVAL_FORMAT_UUID, bad[i]), bad[i]);
    }
}

static void test_schema_integration(void) {
    cval_schema_t *schema = NULL;
    CHECK_STATUS(cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_string_format(schema, CVAL_FORMAT_UUID), CVAL_STATUS_OK);
    CHECK_STATUS(cval_schema_finalize(schema), CVAL_STATUS_OK);

    cval_result_t result;
    CHECK_STATUS(cval_result_init(&result, NULL), CVAL_STATUS_OK);
    cval_value_t good = cval_value_string("123e4567-e89b-12d3-a456-426614174000", 36);
    CHECK_STATUS(cval_validate(schema, &good, NULL, &result), CVAL_STATUS_OK);
    CHECK(cval_result_is_valid(&result));
    cval_result_reset(&result);

    cval_value_t bad = cval_value_string("not-a-uuid", 10);
    CHECK_STATUS(cval_validate(schema, &bad, NULL, &result), CVAL_STATUS_OK);
    CHECK_UINT(cval_result_error_count(&result), 1u);
    CHECK_INT(cval_result_error(&result, 0)->code, CVAL_ERROR_STRING_FORMAT);
    CHECK_STR(cval_result_error(&result, 0)->constraint, "uuid");
    CHECK_STR(cval_result_error(&result, 0)->message, "string does not match the required format");
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

int main(void) {
    RUN_TEST(test_format_names);
    RUN_TEST(test_email_profile);
    RUN_TEST(test_url_and_uri_profiles);
    RUN_TEST(test_uuid_profile);
    RUN_TEST(test_schema_integration);
    return TEST_SUMMARY();
}
