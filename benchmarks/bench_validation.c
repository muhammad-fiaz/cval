/*
 * CVAL micro-benchmarks for schema construction and validation throughput.
 *
 * These are small, dependency-free measurements intended for relative
 * comparisons on one machine. They are not a substitute for profiling a real
 * application workload.
 */

#include <cval/cval.h>

#include <stdio.h>
#include <string.h>
#include <time.h>

#define ITERATIONS 200000

static volatile size_t sink;

static double now_seconds(void) {
    return (double) clock() / (double) CLOCKS_PER_SEC;
}

static void report(const char *name, double seconds, size_t operations) {
    double per_operation = operations == 0 ? 0.0 : seconds / (double) operations;
    printf("%-34s %10.2f ns/op  (%8.3f ms total, %zu ops)\n", name, per_operation * 1e9,
           seconds * 1e3, operations);
}

static void bench_email_format(void) {
    cval_schema_t *schema = NULL;
    if (cval_schema_create(CVAL_SCHEMA_STRING, NULL, &schema) != CVAL_STATUS_OK ||
        cval_schema_string_format(schema, CVAL_FORMAT_EMAIL) != CVAL_STATUS_OK ||
        cval_schema_string_max_length(schema, 254) != CVAL_STATUS_OK ||
        cval_schema_finalize(schema) != CVAL_STATUS_OK) {
        cval_schema_destroy(schema);
        return;
    }
    cval_result_t result;
    if (cval_result_init(&result, NULL) != CVAL_STATUS_OK) {
        cval_schema_destroy(schema);
        return;
    }
    cval_value_t value = cval_value_string("first.last+tag@example.co.uk", 28);

    double start = now_seconds();
    size_t valid = 0;
    for (int i = 0; i < ITERATIONS; ++i) {
        (void) cval_validate(schema, &value, NULL, &result);
        valid += cval_result_is_valid(&result) ? 1u : 0u;
    }
    double elapsed = now_seconds() - start;
    sink += valid;
    report("string format (email)", elapsed, ITERATIONS);

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

static void bench_object_valid(void) {
    cval_schema_t *person = NULL;
    cval_schema_t *name = NULL;
    cval_schema_t *age = NULL;
    cval_schema_t *tags = NULL;
    cval_schema_t *tag = NULL;
    bool built = cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &person) == CVAL_STATUS_OK &&
                 cval_schema_create(CVAL_SCHEMA_STRING, NULL, &name) == CVAL_STATUS_OK &&
                 cval_schema_string_min_length(name, 1) == CVAL_STATUS_OK &&
                 cval_schema_string_max_length(name, 64) == CVAL_STATUS_OK &&
                 cval_schema_create(CVAL_SCHEMA_INT, NULL, &age) == CVAL_STATUS_OK &&
                 cval_schema_int_range(age, 0, 150) == CVAL_STATUS_OK &&
                 cval_schema_create(CVAL_SCHEMA_STRING, NULL, &tag) == CVAL_STATUS_OK &&
                 cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &tags) == CVAL_STATUS_OK &&
                 cval_schema_array_set_items(tags, tag) == CVAL_STATUS_OK &&
                 cval_schema_array_max_items(tags, 8) == CVAL_STATUS_OK &&
                 cval_schema_object_add_field(person, "name", name, true, NULL) ==
                     CVAL_STATUS_OK &&
                 cval_schema_object_add_field(person, "age", age, false, NULL) == CVAL_STATUS_OK &&
                 cval_schema_object_add_field(person, "tags", tags, false, NULL) ==
                     CVAL_STATUS_OK &&
                 cval_schema_finalize(person) == CVAL_STATUS_OK;
    cval_schema_destroy(name);
    cval_schema_destroy(age);
    cval_schema_destroy(tag);
    cval_schema_destroy(tags);
    if (!built) {
        cval_schema_destroy(person);
        return;
    }

    cval_result_t result;
    if (cval_result_init(&result, NULL) != CVAL_STATUS_OK) {
        cval_schema_destroy(person);
        return;
    }
    cval_value_t name_value = cval_value_string("Ada", 3);
    cval_value_t age_value = cval_value_int(36);
    cval_value_t tag_items[2] = {cval_value_string("math", 4), cval_value_string("code", 4)};
    cval_value_t tags_value = cval_value_array(tag_items, 2);
    cval_field_t fields[3] = {
        cval_field_make(cval_string_view_cstr("name"), &name_value),
        cval_field_make(cval_string_view_cstr("age"), &age_value),
        cval_field_make(cval_string_view_cstr("tags"), &tags_value),
    };
    cval_value_t value = cval_value_object(fields, 3);

    double start = now_seconds();
    size_t valid = 0;
    for (int i = 0; i < ITERATIONS; ++i) {
        (void) cval_validate(person, &value, NULL, &result);
        valid += cval_result_is_valid(&result) ? 1u : 0u;
    }
    double elapsed = now_seconds() - start;
    sink += valid;
    report("object (3 fields, valid)", elapsed, ITERATIONS);

    cval_result_destroy(&result);
    cval_schema_destroy(person);
}

static void bench_object_invalid(void) {
    cval_schema_t *person = NULL;
    cval_schema_t *name = NULL;
    cval_schema_t *age = NULL;
    bool built = cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &person) == CVAL_STATUS_OK &&
                 cval_schema_create(CVAL_SCHEMA_STRING, NULL, &name) == CVAL_STATUS_OK &&
                 cval_schema_string_min_length(name, 5) == CVAL_STATUS_OK &&
                 cval_schema_create(CVAL_SCHEMA_INT, NULL, &age) == CVAL_STATUS_OK &&
                 cval_schema_int_range(age, 0, 150) == CVAL_STATUS_OK &&
                 cval_schema_object_add_field(person, "name", name, true, NULL) ==
                     CVAL_STATUS_OK &&
                 cval_schema_object_add_field(person, "age", age, true, NULL) == CVAL_STATUS_OK &&
                 cval_schema_finalize(person) == CVAL_STATUS_OK;
    cval_schema_destroy(name);
    cval_schema_destroy(age);
    if (!built) {
        cval_schema_destroy(person);
        return;
    }

    cval_result_t result;
    if (cval_result_init(&result, NULL) != CVAL_STATUS_OK) {
        cval_schema_destroy(person);
        return;
    }
    cval_value_t name_value = cval_value_string("x", 1);
    cval_value_t age_value = cval_value_int(200);
    cval_field_t fields[2] = {
        cval_field_make(cval_string_view_cstr("name"), &name_value),
        cval_field_make(cval_string_view_cstr("age"), &age_value),
    };
    cval_value_t value = cval_value_object(fields, 2);

    double start = now_seconds();
    size_t errors = 0;
    for (int i = 0; i < ITERATIONS; ++i) {
        (void) cval_validate(person, &value, NULL, &result);
        errors += cval_result_error_count(&result);
    }
    double elapsed = now_seconds() - start;
    sink += errors;
    report("object (2 errors collected)", elapsed, ITERATIONS);

    cval_result_destroy(&result);
    cval_schema_destroy(person);
}

static void bench_array_of_strings(void) {
    cval_schema_t *array = NULL;
    cval_schema_t *item = NULL;
    bool built = cval_schema_create(CVAL_SCHEMA_STRING, NULL, &item) == CVAL_STATUS_OK &&
                 cval_schema_string_min_length(item, 1) == CVAL_STATUS_OK &&
                 cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &array) == CVAL_STATUS_OK &&
                 cval_schema_array_set_items(array, item) == CVAL_STATUS_OK &&
                 cval_schema_array_min_items(array, 1) == CVAL_STATUS_OK &&
                 cval_schema_array_max_items(array, 16) == CVAL_STATUS_OK &&
                 cval_schema_array_unique(array, true) == CVAL_STATUS_OK &&
                 cval_schema_finalize(array) == CVAL_STATUS_OK;
    cval_schema_destroy(item);
    if (!built) {
        cval_schema_destroy(array);
        return;
    }

    cval_value_t items[8];
    for (size_t i = 0; i < 8; ++i) {
        items[i] = cval_value_string("value", 5);
    }
    cval_value_t value = cval_value_array(items, 8);

    cval_result_t result;
    if (cval_result_init(&result, NULL) != CVAL_STATUS_OK) {
        cval_schema_destroy(array);
        return;
    }
    double start = now_seconds();
    size_t valid = 0;
    for (int i = 0; i < ITERATIONS / 4; ++i) {
        (void) cval_validate(array, &value, NULL, &result);
        valid += cval_result_is_valid(&result) ? 1u : 0u;
    }
    double elapsed = now_seconds() - start;
    sink += valid;
    report("array (8 unique strings)", elapsed, ITERATIONS / 4);

    cval_result_destroy(&result);
    cval_schema_destroy(array);
}

static cval_status_t even_validator(const cval_value_t *value,
                                    const cval_validation_context_t *context,
                                    cval_error_t *error) {
    (void) context;
    if (value->type != CVAL_TYPE_INT || value->as.integer % 2 != 0) {
        cval_error_set_message(error, "value must be an even integer");
        return CVAL_STATUS_VALIDATION_FAILED;
    }
    return CVAL_STATUS_OK;
}

static void bench_custom_validator(void) {
    cval_schema_t *schema = NULL;
    bool built = cval_schema_create(CVAL_SCHEMA_CUSTOM, NULL, &schema) == CVAL_STATUS_OK &&
                 cval_schema_add_custom_validator(schema, even_validator, NULL, NULL) ==
                     CVAL_STATUS_OK &&
                 cval_schema_finalize(schema) == CVAL_STATUS_OK;
    if (!built) {
        cval_schema_destroy(schema);
        return;
    }
    cval_result_t result;
    if (cval_result_init(&result, NULL) != CVAL_STATUS_OK) {
        cval_schema_destroy(schema);
        return;
    }
    cval_value_t value = cval_value_int(42);
    double start = now_seconds();
    size_t valid = 0;
    for (int i = 0; i < ITERATIONS; ++i) {
        (void) cval_validate(schema, &value, NULL, &result);
        valid += cval_result_is_valid(&result) ? 1u : 0u;
    }
    double elapsed = now_seconds() - start;
    sink += valid;
    report("custom validator (even int)", elapsed, ITERATIONS);
    cval_result_destroy(&result);
    cval_schema_destroy(schema);
}

int main(void) {
    printf("CVAL benchmarks (clock() resolution, single thread)\n");
    printf("library version: %s\n\n", cval_version());
    bench_email_format();
    bench_object_valid();
    bench_object_invalid();
    bench_array_of_strings();
    bench_custom_validator();
    printf("\nsink: %zu\n", (size_t) sink);
    return 0;
}
