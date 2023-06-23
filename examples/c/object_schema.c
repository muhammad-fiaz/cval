/*
 * CVAL C example: building an object schema with nested arrays and defaults.
 */

#include <cval/cval.h>

#include <stdio.h>
#include <string.h>

static cval_schema_t *build_person_schema(void) {
    cval_schema_t *person = NULL;
    cval_schema_t *name = NULL;
    cval_schema_t *age = NULL;
    cval_schema_t *role = NULL;
    cval_schema_t *tags = NULL;
    cval_schema_t *tag = NULL;

    if (cval_schema_create(CVAL_SCHEMA_OBJECT, NULL, &person) != CVAL_STATUS_OK) {
        return NULL;
    }
    if (cval_schema_set_name(person, "person") != CVAL_STATUS_OK ||
        cval_schema_set_description(person, "A person record used by the object example") !=
            CVAL_STATUS_OK) {
        goto fail;
    }

    if (cval_schema_create(CVAL_SCHEMA_STRING, NULL, &name) != CVAL_STATUS_OK ||
        cval_schema_string_min_length(name, 1) != CVAL_STATUS_OK ||
        cval_schema_string_max_length(name, 80) != CVAL_STATUS_OK ||
        cval_schema_object_add_field(person, "name", name, true, NULL) != CVAL_STATUS_OK) {
        goto fail;
    }

    if (cval_schema_create(CVAL_SCHEMA_INT, NULL, &age) != CVAL_STATUS_OK ||
        cval_schema_int_range(age, 0, 150) != CVAL_STATUS_OK ||
        cval_schema_object_add_field(person, "age", age, false, NULL) != CVAL_STATUS_OK) {
        goto fail;
    }

    if (cval_schema_create_enum(CVAL_TYPE_STRING, NULL, &role) != CVAL_STATUS_OK ||
        cval_schema_enum_add_string(role, "admin", 5) != CVAL_STATUS_OK ||
        cval_schema_enum_add_string(role, "member", 6) != CVAL_STATUS_OK) {
        goto fail;
    }
    cval_value_t default_role = cval_value_string("member", 6);
    if (cval_schema_object_add_field(person, "role", role, false, &default_role) !=
        CVAL_STATUS_OK) {
        goto fail;
    }

    if (cval_schema_create(CVAL_SCHEMA_STRING, NULL, &tag) != CVAL_STATUS_OK ||
        cval_schema_string_min_length(tag, 1) != CVAL_STATUS_OK ||
        cval_schema_string_max_length(tag, 20) != CVAL_STATUS_OK ||
        cval_schema_create(CVAL_SCHEMA_ARRAY, NULL, &tags) != CVAL_STATUS_OK ||
        cval_schema_array_set_items(tags, tag) != CVAL_STATUS_OK ||
        cval_schema_array_max_items(tags, 8) != CVAL_STATUS_OK ||
        cval_schema_array_unique(tags, true) != CVAL_STATUS_OK ||
        cval_schema_object_add_field(person, "tags", tags, false, NULL) != CVAL_STATUS_OK) {
        goto fail;
    }

    if (cval_schema_finalize(person) != CVAL_STATUS_OK) {
        goto fail;
    }

    cval_schema_destroy(name);
    cval_schema_destroy(age);
    cval_schema_destroy(role);
    cval_schema_destroy(tags);
    cval_schema_destroy(tag);
    return person;

fail:
    cval_schema_destroy(person);
    cval_schema_destroy(name);
    cval_schema_destroy(age);
    cval_schema_destroy(role);
    cval_schema_destroy(tags);
    cval_schema_destroy(tag);
    return NULL;
}

static void report(const cval_result_t *result) {
    if (cval_result_is_valid(result)) {
        puts("  valid");
        return;
    }
    size_t count = cval_result_error_count(result);
    for (size_t i = 0; i < count; ++i) {
        const cval_error_t *error = cval_result_error(result, i);
        printf("  %s: %s\n", error->path[0] != '\0' ? error->path : "<root>", error->message);
    }
}

int main(void) {
    cval_schema_t *schema = build_person_schema();
    if (schema == NULL) {
        fputs("failed to build schema\n", stderr);
        return 1;
    }

    cval_result_t result;
    if (cval_result_init(&result, NULL) != CVAL_STATUS_OK) {
        cval_schema_destroy(schema);
        return 1;
    }

    cval_value_t name = cval_value_string("Grace", 5);
    cval_value_t age = cval_value_int(37);
    cval_value_t tag_items[2] = {cval_value_string("math", 4), cval_value_string("code", 4)};
    cval_value_t tags = cval_value_array(tag_items, 2);
    cval_field_t valid_fields[3] = {
        cval_field_make(cval_string_view_cstr("name"), &name),
        cval_field_make(cval_string_view_cstr("age"), &age),
        cval_field_make(cval_string_view_cstr("tags"), &tags),
    };
    cval_value_t valid_person = cval_value_object(valid_fields, 3);

    puts("valid person:");
    cval_status_t status = cval_validate(schema, &valid_person, NULL, &result);
    if (status == CVAL_STATUS_OK) {
        report(&result);
    }

    cval_value_t bad_name = cval_value_string("", 0);
    cval_value_t bad_age = cval_value_int(200);
    cval_value_t duplicate_items[2] = {cval_value_string("x", 1), cval_value_string("x", 1)};
    cval_value_t duplicate_tags = cval_value_array(duplicate_items, 2);
    cval_field_t invalid_fields[4] = {
        cval_field_make(cval_string_view_cstr("name"), &bad_name),
        cval_field_make(cval_string_view_cstr("age"), &bad_age),
        cval_field_make(cval_string_view_cstr("tags"), &duplicate_tags),
        cval_field_make(cval_string_view_cstr("extra"), &age),
    };
    cval_value_t invalid_person = cval_value_object(invalid_fields, 4);

    puts("invalid person:");
    status = cval_validate(schema, &invalid_person, NULL, &result);
    if (status == CVAL_STATUS_OK) {
        report(&result);
    }

    cval_result_destroy(&result);
    cval_schema_destroy(schema);
    return status == CVAL_STATUS_OK ? 0 : 1;
}
