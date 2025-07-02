#include <cval/cval.h>

#include <stdio.h>
#include <string.h>

int main(void) {
    cval_schema_t *schema = NULL;
    if (cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema) != CVAL_STATUS_OK) {
        fputs("schema creation failed\n", stderr);
        return 1;
    }
    cval_status_t status = cval_schema_string_min_length(schema, 2);
    if (status == CVAL_STATUS_OK) {
        status = cval_schema_string_max_length(schema, 32);
    }
    if (status == CVAL_STATUS_OK) {
        status = cval_schema_string_format(schema, CVAL_FORMAT_SLUG);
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

    cval_value_t good = cval_value_string("installed-package", 17);
    status = cval_validate(schema, &good, NULL, &result);
    if (status != CVAL_STATUS_OK || !cval_result_is_valid(&result)) {
        fprintf(stderr, "unexpected failure for a valid value\n");
        cval_result_destroy(&result);
        cval_schema_destroy(schema);
        return 1;
    }

    cval_value_t bad = cval_value_string("Not A Slug", 10);
    status = cval_validate(schema, &bad, NULL, &result);
    if (status != CVAL_STATUS_OK || cval_result_is_valid(&result)) {
        fprintf(stderr, "unexpected success for an invalid value\n");
        cval_result_destroy(&result);
        cval_schema_destroy(schema);
        return 1;
    }
    if (cval_result_error_count(&result) != 1u ||
        cval_result_error(&result, 0)->code != CVAL_ERROR_STRING_FORMAT) {
        fprintf(stderr, "unexpected error reporting\n");
        cval_result_destroy(&result);
        cval_schema_destroy(schema);
        return 1;
    }

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    printf("package consumer: valid (cval %s)\n", cval_version());
    return 0;
}
