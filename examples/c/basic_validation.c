/*
 * CVAL C example: validating a primitive value.
 *
 * Build with -DCVAL_BUILD_EXAMPLES=ON and run the `cval_example_basic`
 * executable. The example demonstrates schema construction, finalization,
 * validation, error inspection, and deterministic cleanup.
 */

#include <cval/cval.h>

#include <stdio.h>
#include <string.h>

static void print_result(const cval_result_t *result) {
    if (cval_result_is_valid(result)) {
        puts("valid");
        return;
    }
    size_t count = cval_result_error_count(result);
    for (size_t i = 0; i < count; ++i) {
        const cval_error_t *error = cval_result_error(result, i);
        char line[512];
        (void) cval_error_format(error, line, sizeof(line));
        printf("  %s\n", line);
    }
    if (cval_result_truncated(result)) {
        puts("  (additional errors were truncated)");
    }
}

static int validate_email(const char *text) {
    cval_schema_t *schema = NULL;
    cval_status_t status = cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema);
    if (status != CVAL_STATUS_OK) {
        fprintf(stderr, "schema creation failed: %s\n", cval_status_string(status));
        return 1;
    }

    status = cval_schema_string_format(schema, CVAL_FORMAT_EMAIL);
    if (status == CVAL_STATUS_OK) {
        status = cval_schema_string_max_length(schema, 254);
    }
    if (status == CVAL_STATUS_OK) {
        status = cval_schema_finalize(schema);
    }
    if (status != CVAL_STATUS_OK) {
        fprintf(stderr, "schema setup failed: %s\n", cval_status_string(status));
        cval_schema_destroy(schema);
        return 1;
    }

    cval_result_t result;
    status = cval_result_init(&result, NULL);
    if (status != CVAL_STATUS_OK) {
        cval_schema_destroy(schema);
        return 1;
    }

    cval_value_t value = cval_value_string(text, strlen(text));
    status = cval_validate(schema, &value, NULL, &result);
    if (status != CVAL_STATUS_OK) {
        fprintf(stderr, "validation aborted: %s\n", cval_status_string(status));
    } else {
        printf("validating \"%s\": ", text);
        print_result(&result);
    }

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    return status == CVAL_STATUS_OK ? 0 : 1;
}

int main(void) {
    printf("CVAL %s\n", cval_version());
    int failures = 0;
    failures += validate_email("user@example.com");
    failures += validate_email("not-an-email");
    failures += validate_email("");
    return failures == 0 ? 0 : 1;
}
