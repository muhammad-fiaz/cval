#include <cval/schema.h>

#include "internal/memory.h"
#include "internal/schema_internal.h"
#include "internal/util.h"
#include "internal/value_internal.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#if defined(_MSC_VER)
#    include <intrin.h>
#endif

#define CVAL__SCHEMA_GRAPH_LIMIT 512u
#define CVAL__DEFAULT_VALUE_DEPTH 256u

/* ------------------------------------------------------------------------- */
/* Atomic reference counting without requiring optional C11/C23 atomics      */
/* ------------------------------------------------------------------------- */

static uint32_t refcount_increment(uint32_t *value) {
#if defined(_MSC_VER)
    return (uint32_t) _InterlockedIncrement((volatile long *) value);
#elif defined(__GNUC__) || defined(__clang__)
    return __atomic_add_fetch(value, 1u, __ATOMIC_RELAXED);
#else
    return ++*value;
#endif
}

static uint32_t refcount_decrement(uint32_t *value) {
#if defined(_MSC_VER)
    return (uint32_t) _InterlockedDecrement((volatile long *) value);
#elif defined(__GNUC__) || defined(__clang__)
    return __atomic_sub_fetch(value, 1u, __ATOMIC_ACQ_REL);
#else
    return --*value;
#endif
}

/* ------------------------------------------------------------------------- */
/* Small helpers                                                             */
/* ------------------------------------------------------------------------- */

static cval_status_t builder_check(const cval_schema_t *schema, cval_schema_type_t type) {
    if (schema == NULL || schema->type != type) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    if (schema->finalized) {
        return CVAL_STATUS_INVALID_STATE;
    }
    return CVAL_STATUS_OK;
}

static cval_status_t any_builder_check(const cval_schema_t *schema) {
    if (schema == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    if (schema->finalized) {
        return CVAL_STATUS_INVALID_STATE;
    }
    return CVAL_STATUS_OK;
}

static cval_status_t set_optional_cstr(const cval_allocator_t *allocator, char **slot,
                                       const char *value) {
    if (value == NULL) {
        if (*slot != NULL) {
            cval__strfree(allocator, *slot);
            *slot = NULL;
        }
        return CVAL_STATUS_OK;
    }
    char *copy = NULL;
    cval_status_t status = cval__strdup_cstr(allocator, value, &copy);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (*slot != NULL) {
        cval__strfree(allocator, *slot);
    }
    *slot = copy;
    return CVAL_STATUS_OK;
}

static cval_status_t set_optional_bytes(const cval_allocator_t *allocator, char **slot,
                                        size_t *slot_length, bool *has_value, const char *data,
                                        size_t length) {
    if (data == NULL && length != 0) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    char *copy = NULL;
    cval_status_t status = cval__strdup_len(allocator, data, length, &copy);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (*slot != NULL) {
        cval__free(allocator, *slot, *slot_length + 1u, _Alignof(char));
    }
    *slot = copy;
    *slot_length = length;
    *has_value = true;
    return CVAL_STATUS_OK;
}

/* ------------------------------------------------------------------------- */
/* Owned deep copies used for default values                                 */
/* ------------------------------------------------------------------------- */

static void owned_blocks_free(const cval_allocator_t *allocator, cval_owned_block_t *blocks) {
    while (blocks != NULL) {
        cval_owned_block_t *next = blocks->link.next;
        cval__free(allocator, blocks, blocks->link.total_size, CVAL__MAX_ALIGNMENT);
        blocks = next;
    }
}

static void *owned_block_alloc(const cval_allocator_t *allocator, cval_owned_block_t **blocks,
                               size_t size) {
    size_t total = 0;
    if (cval__add_overflow(sizeof(cval_owned_block_t), size, &total)) {
        return NULL;
    }
    cval_owned_block_t *block = cval__alloc(allocator, total, CVAL__MAX_ALIGNMENT);
    if (block == NULL) {
        return NULL;
    }
    block->link.next = *blocks;
    block->link.total_size = total;
    *blocks = block;
    return (void *) (block + 1);
}

static cval_status_t clone_value_into(const cval_allocator_t *allocator, const cval_value_t *source,
                                      cval_value_t *destination, cval_owned_block_t **blocks,
                                      size_t depth) {
    if (depth > CVAL__DEFAULT_VALUE_DEPTH) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    memset(destination, 0, sizeof(*destination));
    destination->type = source->type;

    switch (source->type) {
        case CVAL_TYPE_NULL:
            return CVAL_STATUS_OK;
        case CVAL_TYPE_BOOLEAN:
            destination->as.boolean = source->as.boolean;
            return CVAL_STATUS_OK;
        case CVAL_TYPE_INT:
            destination->as.integer = source->as.integer;
            return CVAL_STATUS_OK;
        case CVAL_TYPE_UINT:
            destination->as.uinteger = source->as.uinteger;
            return CVAL_STATUS_OK;
        case CVAL_TYPE_FLOAT:
            destination->as.floating = source->as.floating;
            return CVAL_STATUS_OK;
        case CVAL_TYPE_STRING: {
            size_t length = source->as.string.length;
            size_t bytes = 0;
            if (cval__add_overflow(length, 1u, &bytes)) {
                return CVAL_STATUS_INVALID_ARGUMENT;
            }
            char *copy = owned_block_alloc(allocator, blocks, bytes);
            if (copy == NULL) {
                return CVAL_STATUS_OUT_OF_MEMORY;
            }
            if (length > 0) {
                memcpy(copy, source->as.string.data, length);
            }
            copy[length] = '\0';
            destination->as.string.data = copy;
            destination->as.string.length = length;
            return CVAL_STATUS_OK;
        }
        case CVAL_TYPE_ARRAY: {
            const size_t count = source->as.array.count;
            if (count == 0) {
                return CVAL_STATUS_OK;
            }
            size_t bytes = 0;
            if (cval__mul_overflow(count, sizeof(cval_value_t), &bytes)) {
                return CVAL_STATUS_INVALID_ARGUMENT;
            }
            cval_value_t *items = owned_block_alloc(allocator, blocks, bytes);
            if (items == NULL) {
                return CVAL_STATUS_OUT_OF_MEMORY;
            }
            memset(items, 0, bytes);
            destination->as.array.items = items;
            destination->as.array.count = count;
            for (size_t i = 0; i < count; ++i) {
                cval_status_t status = clone_value_into(allocator, &source->as.array.items[i],
                                                        &items[i], blocks, depth + 1u);
                if (status != CVAL_STATUS_OK) {
                    return status;
                }
            }
            return CVAL_STATUS_OK;
        }
        case CVAL_TYPE_OBJECT: {
            const size_t count = source->as.object.count;
            if (count == 0) {
                return CVAL_STATUS_OK;
            }
            size_t fields_bytes = 0;
            size_t values_bytes = 0;
            if (cval__mul_overflow(count, sizeof(cval_field_t), &fields_bytes) ||
                cval__mul_overflow(count, sizeof(cval_value_t), &values_bytes)) {
                return CVAL_STATUS_INVALID_ARGUMENT;
            }
            cval_field_t *fields = owned_block_alloc(allocator, blocks, fields_bytes);
            if (fields == NULL) {
                return CVAL_STATUS_OUT_OF_MEMORY;
            }
            cval_value_t *values = owned_block_alloc(allocator, blocks, values_bytes);
            if (values == NULL) {
                return CVAL_STATUS_OUT_OF_MEMORY;
            }
            memset(fields, 0, fields_bytes);
            memset(values, 0, values_bytes);
            destination->as.object.fields = fields;
            destination->as.object.count = count;
            for (size_t i = 0; i < count; ++i) {
                const cval_field_t *src_field = &source->as.object.fields[i];
                size_t name_bytes = 0;
                if (cval__add_overflow(src_field->name.length, 1u, &name_bytes)) {
                    return CVAL_STATUS_INVALID_ARGUMENT;
                }
                char *name_copy = owned_block_alloc(allocator, blocks, name_bytes);
                if (name_copy == NULL) {
                    return CVAL_STATUS_OUT_OF_MEMORY;
                }
                if (src_field->name.length > 0) {
                    memcpy(name_copy, src_field->name.data, src_field->name.length);
                }
                name_copy[src_field->name.length] = '\0';
                fields[i].name.data = name_copy;
                fields[i].name.length = src_field->name.length;
                fields[i].value = &values[i];
                cval_status_t status = clone_value_into(allocator, src_field->value, &values[i],
                                                        blocks, depth + 1u);
                if (status != CVAL_STATUS_OK) {
                    return status;
                }
            }
            return CVAL_STATUS_OK;
        }
        default:
            return CVAL_STATUS_INVALID_ARGUMENT;
    }
}

/* ------------------------------------------------------------------------- */
/* Cycle prevention and reference management                                 */
/* ------------------------------------------------------------------------- */

static bool schema_references(const cval_schema_t *root, const cval_schema_t *target,
                              size_t depth) {
    if (root == NULL) {
        return false;
    }
    if (root == target) {
        return true;
    }
    if (depth > CVAL__SCHEMA_GRAPH_LIMIT) {
        return true;
    }
    switch (root->type) {
        case CVAL_SCHEMA_ARRAY:
            return schema_references(root->as.array.items, target, depth + 1u);
        case CVAL_SCHEMA_OBJECT:
            for (size_t i = 0; i < root->as.object.count; ++i) {
                if (schema_references(root->as.object.fields[i].schema, target, depth + 1u)) {
                    return true;
                }
            }
            return false;
        case CVAL_SCHEMA_ALL_OF:
        case CVAL_SCHEMA_ANY_OF:
            for (size_t i = 0; i < root->as.branches.count; ++i) {
                if (schema_references(root->as.branches.branches[i], target, depth + 1u)) {
                    return true;
                }
            }
            return false;
        case CVAL_SCHEMA_NOT:
            return schema_references(root->as.inner, target, depth + 1u);
        case CVAL_SCHEMA_CONDITIONAL:
            return schema_references(root->as.conditional.condition, target, depth + 1u) ||
                   schema_references(root->as.conditional.then_branch, target, depth + 1u) ||
                   schema_references(root->as.conditional.else_branch, target, depth + 1u);
        default:
            return false;
    }
}

static void custom_validators_destroy(const cval_allocator_t *allocator,
                                      cval_custom_validator_t *validators, size_t count) {
    if (validators == NULL) {
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        if (validators[i].destroy != NULL) {
            validators[i].destroy(validators[i].user_data);
        }
    }
    size_t bytes = 0;
    if (!cval__mul_overflow(count, sizeof(cval_custom_validator_t), &bytes)) {
        cval__free(allocator, validators, bytes, CVAL__MAX_ALIGNMENT);
    }
}

static void schema_release(cval_schema_t *schema);

static void schema_release_children(cval_schema_t *schema) {
    const cval_allocator_t *allocator = &schema->allocator;
    switch (schema->type) {
        case CVAL_SCHEMA_STRING:
            cval__free(allocator, schema->as.string.equals, schema->as.string.equals_length + 1u,
                       _Alignof(char));
            cval__free(allocator, schema->as.string.equals_ci,
                       schema->as.string.equals_ci_length + 1u, _Alignof(char));
            cval__free(allocator, schema->as.string.prefix, schema->as.string.prefix_length + 1u,
                       _Alignof(char));
            cval__free(allocator, schema->as.string.suffix, schema->as.string.suffix_length + 1u,
                       _Alignof(char));
            cval__free(allocator, schema->as.string.contains,
                       schema->as.string.contains_length + 1u, _Alignof(char));
            break;
        case CVAL_SCHEMA_ENUM:
            for (size_t i = 0; i < schema->as.enumeration.count; ++i) {
                if (schema->as.enumeration.base_type == CVAL_TYPE_STRING) {
                    cval__free(allocator, schema->as.enumeration.values[i].as.string.data,
                               schema->as.enumeration.values[i].as.string.length + 1u, _Alignof(char));
                }
            }
            if (schema->as.enumeration.values != NULL) {
                size_t bytes = 0;
                if (!cval__mul_overflow(schema->as.enumeration.capacity, sizeof(cval_enum_value_t),
                                        &bytes)) {
                    cval__free(allocator, schema->as.enumeration.values, bytes,
                               CVAL__MAX_ALIGNMENT);
                }
            }
            break;
        case CVAL_SCHEMA_ARRAY:
            schema_release(schema->as.array.items);
            break;
        case CVAL_SCHEMA_OBJECT:
            for (size_t i = 0; i < schema->as.object.count; ++i) {
                cval_object_field_t *field = &schema->as.object.fields[i];
                schema_release(field->schema);
                cval__strfree(allocator, field->name);
                owned_blocks_free(allocator, field->default_value.blocks);
            }
            if (schema->as.object.fields != NULL) {
                size_t bytes = 0;
                if (!cval__mul_overflow(schema->as.object.capacity, sizeof(cval_object_field_t),
                                        &bytes)) {
                    cval__free(allocator, schema->as.object.fields, bytes, CVAL__MAX_ALIGNMENT);
                }
            }
            break;
        case CVAL_SCHEMA_ALL_OF:
        case CVAL_SCHEMA_ANY_OF:
            for (size_t i = 0; i < schema->as.branches.count; ++i) {
                schema_release(schema->as.branches.branches[i]);
            }
            if (schema->as.branches.branches != NULL) {
                size_t bytes = 0;
                if (!cval__mul_overflow(schema->as.branches.capacity, sizeof(cval_schema_t *),
                                        &bytes)) {
                    cval__free(allocator, schema->as.branches.branches, bytes,
                               CVAL__MAX_ALIGNMENT);
                }
            }
            break;
        case CVAL_SCHEMA_NOT:
            schema_release(schema->as.inner);
            break;
        case CVAL_SCHEMA_CONDITIONAL:
            schema_release(schema->as.conditional.condition);
            schema_release(schema->as.conditional.then_branch);
            schema_release(schema->as.conditional.else_branch);
            break;
        default:
            break;
    }
    custom_validators_destroy(allocator, schema->customs, schema->custom_count);
    cval__strfree(allocator, schema->name);
    cval__strfree(allocator, schema->description);
}

static void schema_release(cval_schema_t *schema) {
    if (schema == NULL) {
        return;
    }
    if (refcount_decrement(&schema->refcount) != 0u) {
        return;
    }
    cval_allocator_t allocator = schema->allocator;
    schema_release_children(schema);
    cval__free(&allocator, schema, sizeof(*schema), CVAL__MAX_ALIGNMENT);
}

/* ------------------------------------------------------------------------- */
/* Lifecycle and metadata                                                    */
/* ------------------------------------------------------------------------- */

static bool schema_type_is_creatable(cval_schema_type_t type) {
    switch (type) {
        case CVAL_SCHEMA_STRING:
        case CVAL_SCHEMA_INT:
        case CVAL_SCHEMA_UINT:
        case CVAL_SCHEMA_FLOAT:
        case CVAL_SCHEMA_BOOLEAN:
        case CVAL_SCHEMA_NULL:
        case CVAL_SCHEMA_ARRAY:
        case CVAL_SCHEMA_OBJECT:
        case CVAL_SCHEMA_CUSTOM:
        case CVAL_SCHEMA_ALL_OF:
        case CVAL_SCHEMA_ANY_OF:
        case CVAL_SCHEMA_NOT:
        case CVAL_SCHEMA_CONDITIONAL:
            return true;
        default:
            return false;
    }
}

static cval_status_t schema_allocate(cval_schema_type_t type,
                                     const cval_allocator_t *allocator,
                                     cval_schema_t **out_schema) {
    if (out_schema == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    *out_schema = NULL;
    if (!cval_allocator_is_valid(allocator)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    const cval_allocator_t *resolved = cval__allocator_or_default(allocator);
    cval_schema_t *schema = cval__alloc(resolved, sizeof(*schema), CVAL__MAX_ALIGNMENT);
    if (schema == NULL) {
        return CVAL_STATUS_OUT_OF_MEMORY;
    }
    memset(schema, 0, sizeof(*schema));
    schema->refcount = 1u;
    schema->allocator = *resolved;
    schema->type = type;
    if (type == CVAL_SCHEMA_OBJECT) {
        schema->as.object.unknown_policy = CVAL_UNKNOWN_FIELD_REJECT;
        schema->as.object.duplicate_policy = CVAL_DUPLICATE_FIELD_REJECT;
        schema->as.object.max_fields = SIZE_MAX;
    } else if (type == CVAL_SCHEMA_FLOAT) {
        schema->as.floating.allow_nan = true;
    } else if (type == CVAL_SCHEMA_ARRAY) {
        schema->as.array.max_items = SIZE_MAX;
    }
    *out_schema = schema;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_create(cval_schema_type_t type, const cval_allocator_t *allocator,
                                 cval_schema_t **out_schema) {
    if (out_schema == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    *out_schema = NULL;
    if (!schema_type_is_creatable(type)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    return schema_allocate(type, allocator, out_schema);
}

cval_status_t cval_schema_create_enum(cval_type_t base_type, const cval_allocator_t *allocator,
                                      cval_schema_t **out_schema) {
    if (out_schema == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    *out_schema = NULL;
    if (base_type != CVAL_TYPE_STRING && base_type != CVAL_TYPE_INT &&
        base_type != CVAL_TYPE_UINT) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    cval_status_t status = schema_allocate(CVAL_SCHEMA_ENUM, allocator, out_schema);
    if (status == CVAL_STATUS_OK) {
        (*out_schema)->as.enumeration.base_type = base_type;
    }
    return status;
}

cval_schema_t *cval_schema_retain(cval_schema_t *schema) {
    if (schema != NULL) {
        (void) refcount_increment(&schema->refcount);
    }
    return schema;
}

void cval_schema_destroy(cval_schema_t *schema) {
    schema_release(schema);
}

cval_status_t cval_schema_set_name(cval_schema_t *schema, const char *name) {
    cval_status_t status = any_builder_check(schema);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    return set_optional_cstr(&schema->allocator, &schema->name, name);
}

cval_status_t cval_schema_set_description(cval_schema_t *schema, const char *description) {
    cval_status_t status = any_builder_check(schema);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    return set_optional_cstr(&schema->allocator, &schema->description, description);
}

cval_status_t cval_schema_set_user_tag(cval_schema_t *schema, uint64_t tag) {
    cval_status_t status = any_builder_check(schema);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    schema->user_tag = tag;
    return CVAL_STATUS_OK;
}

const char *cval_schema_name(const cval_schema_t *schema) {
    return schema != NULL && schema->name != NULL ? schema->name : "";
}

const char *cval_schema_description(const cval_schema_t *schema) {
    return schema != NULL && schema->description != NULL ? schema->description : "";
}

uint64_t cval_schema_user_tag(const cval_schema_t *schema) {
    return schema != NULL ? schema->user_tag : 0u;
}

bool cval_schema_is_finalized(const cval_schema_t *schema) {
    return schema != NULL && schema->finalized;
}

cval_schema_type_t cval_schema_get_type(const cval_schema_t *schema) {
    return schema != NULL ? schema->type : CVAL_SCHEMA_NONE;
}

cval_type_t cval_schema_expected_type(const cval_schema_t *schema) {
    if (schema == NULL) {
        return CVAL_TYPE_NONE;
    }
    switch (schema->type) {
        case CVAL_SCHEMA_STRING:
            return CVAL_TYPE_STRING;
        case CVAL_SCHEMA_INT:
            return CVAL_TYPE_INT;
        case CVAL_SCHEMA_UINT:
            return CVAL_TYPE_UINT;
        case CVAL_SCHEMA_FLOAT:
            return CVAL_TYPE_FLOAT;
        case CVAL_SCHEMA_BOOLEAN:
            return CVAL_TYPE_BOOLEAN;
        case CVAL_SCHEMA_NULL:
            return CVAL_TYPE_NULL;
        case CVAL_SCHEMA_ARRAY:
            return CVAL_TYPE_ARRAY;
        case CVAL_SCHEMA_OBJECT:
            return CVAL_TYPE_OBJECT;
        case CVAL_SCHEMA_ENUM:
            return schema->as.enumeration.base_type;
        default:
            return CVAL_TYPE_NONE;
    }
}

/* ------------------------------------------------------------------------- */
/* String builders                                                           */
/* ------------------------------------------------------------------------- */

cval_status_t cval_schema_string_min_length(cval_schema_t *schema, size_t min_length) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_STRING);
    if (status == CVAL_STATUS_OK) {
        schema->as.string.min_length = min_length;
        schema->as.string.has_min = true;
    }
    return status;
}

cval_status_t cval_schema_string_max_length(cval_schema_t *schema, size_t max_length) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_STRING);
    if (status == CVAL_STATUS_OK) {
        schema->as.string.max_length = max_length;
        schema->as.string.has_max = true;
    }
    return status;
}

cval_status_t cval_schema_string_length(cval_schema_t *schema, size_t exact_length) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_STRING);
    if (status == CVAL_STATUS_OK) {
        schema->as.string.exact_length = exact_length;
        schema->as.string.has_exact = true;
    }
    return status;
}

cval_status_t cval_schema_string_equals(cval_schema_t *schema, const char *data, size_t length) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_STRING);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    return set_optional_bytes(&schema->allocator, &schema->as.string.equals,
                              &schema->as.string.equals_length, &schema->as.string.has_equals,
                              data, length);
}

cval_status_t cval_schema_string_equals_ignore_case(cval_schema_t *schema, const char *data,
                                                    size_t length) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_STRING);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    return set_optional_bytes(&schema->allocator, &schema->as.string.equals_ci,
                              &schema->as.string.equals_ci_length,
                              &schema->as.string.has_equals_ci, data, length);
}

cval_status_t cval_schema_string_starts_with(cval_schema_t *schema, const char *data,
                                             size_t length) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_STRING);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    return set_optional_bytes(&schema->allocator, &schema->as.string.prefix,
                              &schema->as.string.prefix_length, &schema->as.string.has_prefix,
                              data, length);
}

cval_status_t cval_schema_string_ends_with(cval_schema_t *schema, const char *data, size_t length) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_STRING);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    return set_optional_bytes(&schema->allocator, &schema->as.string.suffix,
                              &schema->as.string.suffix_length, &schema->as.string.has_suffix,
                              data, length);
}

cval_status_t cval_schema_string_contains(cval_schema_t *schema, const char *data, size_t length) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_STRING);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    return set_optional_bytes(&schema->allocator, &schema->as.string.contains,
                              &schema->as.string.contains_length, &schema->as.string.has_contains,
                              data, length);
}

cval_status_t cval_schema_string_format(cval_schema_t *schema, cval_format_t format) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_STRING);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (format == CVAL_FORMAT_NONE || format < CVAL_FORMAT_EMAIL || format > CVAL_FORMAT_SEMVER) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.string.format = format;
    schema->as.string.has_format = true;
    return CVAL_STATUS_OK;
}

/* ------------------------------------------------------------------------- */
/* Numeric builders                                                          */
/* ------------------------------------------------------------------------- */

cval_status_t cval_schema_int_min(cval_schema_t *schema, int64_t min_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status == CVAL_STATUS_OK) {
        schema->as.sint.min_value = min_value;
        schema->as.sint.min_exclusive = false;
        schema->as.sint.has_min = true;
    }
    return status;
}

cval_status_t cval_schema_int_max(cval_schema_t *schema, int64_t max_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status == CVAL_STATUS_OK) {
        schema->as.sint.max_value = max_value;
        schema->as.sint.max_exclusive = false;
        schema->as.sint.has_max = true;
    }
    return status;
}

cval_status_t cval_schema_int_exclusive_min(cval_schema_t *schema, int64_t min_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status == CVAL_STATUS_OK) {
        schema->as.sint.min_value = min_value;
        schema->as.sint.min_exclusive = true;
        schema->as.sint.has_min = true;
    }
    return status;
}

cval_status_t cval_schema_int_exclusive_max(cval_schema_t *schema, int64_t max_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status == CVAL_STATUS_OK) {
        schema->as.sint.max_value = max_value;
        schema->as.sint.max_exclusive = true;
        schema->as.sint.has_max = true;
    }
    return status;
}

cval_status_t cval_schema_int_range(cval_schema_t *schema, int64_t min_value, int64_t max_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status == CVAL_STATUS_OK) {
        schema->as.sint.min_value = min_value;
        schema->as.sint.min_exclusive = false;
        schema->as.sint.has_min = true;
        schema->as.sint.max_value = max_value;
        schema->as.sint.max_exclusive = false;
        schema->as.sint.has_max = true;
    }
    return status;
}

cval_status_t cval_schema_int_equals(cval_schema_t *schema, int64_t expected) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status == CVAL_STATUS_OK) {
        schema->as.sint.equals_value = expected;
        schema->as.sint.has_equals = true;
    }
    return status;
}

cval_status_t cval_schema_int_not_equals(cval_schema_t *schema, int64_t unexpected) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status == CVAL_STATUS_OK) {
        schema->as.sint.not_equals_value = unexpected;
        schema->as.sint.has_not_equals = true;
    }
    return status;
}

cval_status_t cval_schema_int_positive(cval_schema_t *schema) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status == CVAL_STATUS_OK) {
        schema->as.sint.positive = true;
    }
    return status;
}

cval_status_t cval_schema_int_negative(cval_schema_t *schema) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status == CVAL_STATUS_OK) {
        schema->as.sint.negative = true;
    }
    return status;
}

cval_status_t cval_schema_int_non_zero(cval_schema_t *schema) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status == CVAL_STATUS_OK) {
        schema->as.sint.non_zero = true;
    }
    return status;
}

cval_status_t cval_schema_int_multiple_of(cval_schema_t *schema, uint64_t divisor) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_INT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (divisor == 0 || divisor > (uint64_t) INT64_MAX + 1u) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.sint.multiple = divisor;
    schema->as.sint.has_multiple = true;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_uint_min(cval_schema_t *schema, uint64_t min_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_UINT);
    if (status == CVAL_STATUS_OK) {
        schema->as.uint.min_value = min_value;
        schema->as.uint.min_exclusive = false;
        schema->as.uint.has_min = true;
    }
    return status;
}

cval_status_t cval_schema_uint_max(cval_schema_t *schema, uint64_t max_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_UINT);
    if (status == CVAL_STATUS_OK) {
        schema->as.uint.max_value = max_value;
        schema->as.uint.max_exclusive = false;
        schema->as.uint.has_max = true;
    }
    return status;
}

cval_status_t cval_schema_uint_exclusive_min(cval_schema_t *schema, uint64_t min_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_UINT);
    if (status == CVAL_STATUS_OK) {
        schema->as.uint.min_value = min_value;
        schema->as.uint.min_exclusive = true;
        schema->as.uint.has_min = true;
    }
    return status;
}

cval_status_t cval_schema_uint_exclusive_max(cval_schema_t *schema, uint64_t max_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_UINT);
    if (status == CVAL_STATUS_OK) {
        schema->as.uint.max_value = max_value;
        schema->as.uint.max_exclusive = true;
        schema->as.uint.has_max = true;
    }
    return status;
}

cval_status_t cval_schema_uint_range(cval_schema_t *schema, uint64_t min_value, uint64_t max_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_UINT);
    if (status == CVAL_STATUS_OK) {
        schema->as.uint.min_value = min_value;
        schema->as.uint.min_exclusive = false;
        schema->as.uint.has_min = true;
        schema->as.uint.max_value = max_value;
        schema->as.uint.max_exclusive = false;
        schema->as.uint.has_max = true;
    }
    return status;
}

cval_status_t cval_schema_uint_equals(cval_schema_t *schema, uint64_t expected) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_UINT);
    if (status == CVAL_STATUS_OK) {
        schema->as.uint.equals_value = expected;
        schema->as.uint.has_equals = true;
    }
    return status;
}

cval_status_t cval_schema_uint_not_equals(cval_schema_t *schema, uint64_t unexpected) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_UINT);
    if (status == CVAL_STATUS_OK) {
        schema->as.uint.not_equals_value = unexpected;
        schema->as.uint.has_not_equals = true;
    }
    return status;
}

cval_status_t cval_schema_uint_positive(cval_schema_t *schema) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_UINT);
    if (status == CVAL_STATUS_OK) {
        schema->as.uint.positive = true;
    }
    return status;
}

cval_status_t cval_schema_uint_non_zero(cval_schema_t *schema) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_UINT);
    if (status == CVAL_STATUS_OK) {
        schema->as.uint.non_zero = true;
    }
    return status;
}

cval_status_t cval_schema_uint_multiple_of(cval_schema_t *schema, uint64_t divisor) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_UINT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (divisor == 0) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.uint.multiple = divisor;
    schema->as.uint.has_multiple = true;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_float_min(cval_schema_t *schema, double min_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (isnan(min_value)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.floating.min_value = min_value;
    schema->as.floating.min_exclusive = false;
    schema->as.floating.has_min = true;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_float_max(cval_schema_t *schema, double max_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (isnan(max_value)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.floating.max_value = max_value;
    schema->as.floating.max_exclusive = false;
    schema->as.floating.has_max = true;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_float_exclusive_min(cval_schema_t *schema, double min_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (isnan(min_value)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.floating.min_value = min_value;
    schema->as.floating.min_exclusive = true;
    schema->as.floating.has_min = true;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_float_exclusive_max(cval_schema_t *schema, double max_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (isnan(max_value)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.floating.max_value = max_value;
    schema->as.floating.max_exclusive = true;
    schema->as.floating.has_max = true;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_float_range(cval_schema_t *schema, double min_value, double max_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (isnan(min_value) || isnan(max_value)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.floating.min_value = min_value;
    schema->as.floating.min_exclusive = false;
    schema->as.floating.has_min = true;
    schema->as.floating.max_value = max_value;
    schema->as.floating.max_exclusive = false;
    schema->as.floating.has_max = true;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_float_equals(cval_schema_t *schema, double expected, double tolerance) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (isnan(expected) || isnan(tolerance) || !isfinite(tolerance) || tolerance < 0.0) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.floating.equals_value = expected;
    schema->as.floating.tolerance = tolerance;
    schema->as.floating.has_equals = true;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_float_positive(cval_schema_t *schema) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status == CVAL_STATUS_OK) {
        schema->as.floating.positive = true;
    }
    return status;
}

cval_status_t cval_schema_float_negative(cval_schema_t *schema) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status == CVAL_STATUS_OK) {
        schema->as.floating.negative = true;
    }
    return status;
}

cval_status_t cval_schema_float_non_zero(cval_schema_t *schema) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status == CVAL_STATUS_OK) {
        schema->as.floating.non_zero = true;
    }
    return status;
}

cval_status_t cval_schema_float_finite(cval_schema_t *schema, bool enabled) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status == CVAL_STATUS_OK) {
        schema->as.floating.finite = enabled;
    }
    return status;
}

cval_status_t cval_schema_float_allow_nan(cval_schema_t *schema, bool allow) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_FLOAT);
    if (status == CVAL_STATUS_OK) {
        schema->as.floating.allow_nan = allow;
    }
    return status;
}

/* ------------------------------------------------------------------------- */
/* Boolean and enum builders                                                 */
/* ------------------------------------------------------------------------- */

cval_status_t cval_schema_boolean_equals(cval_schema_t *schema, bool expected) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_BOOLEAN);
    if (status == CVAL_STATUS_OK) {
        schema->as.boolean.expected = expected;
        schema->as.boolean.has_expected = true;
    }
    return status;
}

static cval_status_t enum_add_common(cval_schema_t *schema, cval_enum_value_t *value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_ENUM);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    const size_t count = schema->as.enumeration.count;
    for (size_t i = 0; i < count; ++i) {
        const cval_enum_value_t *existing = &schema->as.enumeration.values[i];
        bool duplicate = false;
        switch (schema->as.enumeration.base_type) {
            case CVAL_TYPE_STRING:
                duplicate = cval__bytes_equal(existing->as.string.data, existing->as.string.length,
                                              value->as.string.data, value->as.string.length);
                break;
            case CVAL_TYPE_INT:
                duplicate = existing->as.integer == value->as.integer;
                break;
            case CVAL_TYPE_UINT:
                duplicate = existing->as.uinteger == value->as.uinteger;
                break;
            default:
                duplicate = true;
                break;
        }
        if (duplicate) {
            return CVAL_STATUS_INVALID_ARGUMENT;
        }
    }
    if (count == schema->as.enumeration.capacity) {
        size_t new_capacity =
            schema->as.enumeration.capacity == 0 ? 4u : schema->as.enumeration.capacity * 2u;
        if (new_capacity < schema->as.enumeration.capacity) {
            return CVAL_STATUS_OUT_OF_MEMORY;
        }
        void *grown = schema->as.enumeration.values;
        cval_status_t grow_status = cval__grow_array(
            &schema->allocator, &grown, schema->as.enumeration.capacity, new_capacity,
            sizeof(cval_enum_value_t));
        if (grow_status != CVAL_STATUS_OK) {
            return grow_status;
        }
        schema->as.enumeration.values = grown;
        schema->as.enumeration.capacity = new_capacity;
    }
    schema->as.enumeration.values[count] = *value;
    schema->as.enumeration.count += 1u;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_enum_add_string(cval_schema_t *schema, const char *data, size_t length) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_ENUM);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (schema->as.enumeration.base_type != CVAL_TYPE_STRING ||
        (data == NULL && length != 0)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    char *copy = NULL;
    status = cval__strdup_len(&schema->allocator, data, length, &copy);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    cval_enum_value_t value;
    memset(&value, 0, sizeof(value));
    value.as.string.data = copy;
    value.as.string.length = length;
    status = enum_add_common(schema, &value);
    if (status != CVAL_STATUS_OK) {
        cval__strfree(&schema->allocator, copy);
    }
    return status;
}

cval_status_t cval_schema_enum_add_int(cval_schema_t *schema, int64_t value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_ENUM);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (schema->as.enumeration.base_type != CVAL_TYPE_INT) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    cval_enum_value_t entry;
    memset(&entry, 0, sizeof(entry));
    entry.as.integer = value;
    return enum_add_common(schema, &entry);
}

cval_status_t cval_schema_enum_add_uint(cval_schema_t *schema, uint64_t value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_ENUM);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (schema->as.enumeration.base_type != CVAL_TYPE_UINT) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    cval_enum_value_t entry;
    memset(&entry, 0, sizeof(entry));
    entry.as.uinteger = value;
    return enum_add_common(schema, &entry);
}

/* ------------------------------------------------------------------------- */
/* Array builders                                                            */
/* ------------------------------------------------------------------------- */

cval_status_t cval_schema_array_min_items(cval_schema_t *schema, size_t min_items) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_ARRAY);
    if (status == CVAL_STATUS_OK) {
        schema->as.array.min_items = min_items;
        schema->as.array.has_min = true;
    }
    return status;
}

cval_status_t cval_schema_array_max_items(cval_schema_t *schema, size_t max_items) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_ARRAY);
    if (status == CVAL_STATUS_OK) {
        schema->as.array.max_items = max_items;
        schema->as.array.has_max = true;
    }
    return status;
}

cval_status_t cval_schema_array_length(cval_schema_t *schema, size_t exact_items) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_ARRAY);
    if (status == CVAL_STATUS_OK) {
        schema->as.array.exact_items = exact_items;
        schema->as.array.has_exact = true;
    }
    return status;
}

cval_status_t cval_schema_array_set_items(cval_schema_t *schema, const cval_schema_t *child) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_ARRAY);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (child == schema || (child != NULL && schema_references(child, schema, 0))) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    cval_schema_t *new_child = cval_schema_retain((cval_schema_t *) child);
    cval_schema_t *old_child = schema->as.array.items;
    schema->as.array.items = new_child;
    schema_release(old_child);
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_array_unique(cval_schema_t *schema, bool enabled) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_ARRAY);
    if (status == CVAL_STATUS_OK) {
        schema->as.array.unique = enabled;
    }
    return status;
}

/* ------------------------------------------------------------------------- */
/* Object builders                                                           */
/* ------------------------------------------------------------------------- */

cval_status_t cval_schema_object_add_field(cval_schema_t *schema, const char *name,
                                           const cval_schema_t *field_schema, bool required,
                                           const cval_value_t *default_value) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_OBJECT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (name == NULL || name[0] == '\0' || field_schema == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    if (field_schema == schema || schema_references(field_schema, schema, 0)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    for (size_t i = 0; i < schema->as.object.count; ++i) {
        if (strcmp(schema->as.object.fields[i].name, name) == 0) {
            return CVAL_STATUS_INVALID_ARGUMENT;
        }
    }

    cval_owned_value_t owned;
    memset(&owned, 0, sizeof(owned));
    if (default_value != NULL) {
        status = cval__value_check_structure(default_value, 0);
        if (status != CVAL_STATUS_OK) {
            return CVAL_STATUS_INVALID_ARGUMENT;
        }
        status = clone_value_into(&schema->allocator, default_value, &owned.value, &owned.blocks,
                                  0);
        if (status != CVAL_STATUS_OK) {
            owned_blocks_free(&schema->allocator, owned.blocks);
            return status;
        }
    }

    char *name_copy = NULL;
    status = cval__strdup_cstr(&schema->allocator, name, &name_copy);
    if (status != CVAL_STATUS_OK) {
        owned_blocks_free(&schema->allocator, owned.blocks);
        return status;
    }

    if (schema->as.object.count == schema->as.object.capacity) {
        size_t new_capacity =
            schema->as.object.capacity == 0 ? 4u : schema->as.object.capacity * 2u;
        if (new_capacity < schema->as.object.capacity) {
            cval__strfree(&schema->allocator, name_copy);
            owned_blocks_free(&schema->allocator, owned.blocks);
            return CVAL_STATUS_OUT_OF_MEMORY;
        }
        void *grown = schema->as.object.fields;
        status = cval__grow_array(&schema->allocator, &grown, schema->as.object.capacity,
                                  new_capacity, sizeof(cval_object_field_t));
        if (status != CVAL_STATUS_OK) {
            cval__strfree(&schema->allocator, name_copy);
            owned_blocks_free(&schema->allocator, owned.blocks);
            return status;
        }
        schema->as.object.fields = grown;
        schema->as.object.capacity = new_capacity;
    }

    cval_object_field_t *field = &schema->as.object.fields[schema->as.object.count];
    memset(field, 0, sizeof(*field));
    field->name = name_copy;
    field->name_length = strlen(name);
    field->schema = cval_schema_retain((cval_schema_t *) field_schema);
    field->required = required;
    field->has_default = default_value != NULL;
    field->default_value = owned;
    schema->as.object.count += 1u;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_object_min_fields(cval_schema_t *schema, size_t min_fields) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_OBJECT);
    if (status == CVAL_STATUS_OK) {
        schema->as.object.min_fields = min_fields;
        schema->as.object.has_min = true;
    }
    return status;
}

cval_status_t cval_schema_object_max_fields(cval_schema_t *schema, size_t max_fields) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_OBJECT);
    if (status == CVAL_STATUS_OK) {
        schema->as.object.max_fields = max_fields;
        schema->as.object.has_max = true;
    }
    return status;
}

cval_status_t cval_schema_object_field_count(cval_schema_t *schema, size_t exact_fields) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_OBJECT);
    if (status == CVAL_STATUS_OK) {
        schema->as.object.exact_fields = exact_fields;
        schema->as.object.has_exact = true;
    }
    return status;
}

cval_status_t cval_schema_object_unknown_fields(cval_schema_t *schema,
                                                cval_unknown_field_policy_t policy) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_OBJECT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (policy != CVAL_UNKNOWN_FIELD_REJECT && policy != CVAL_UNKNOWN_FIELD_ALLOW) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.object.unknown_policy = policy;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_object_duplicate_fields(cval_schema_t *schema,
                                                  cval_duplicate_field_policy_t policy) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_OBJECT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (policy != CVAL_DUPLICATE_FIELD_REJECT && policy != CVAL_DUPLICATE_FIELD_FIRST &&
        policy != CVAL_DUPLICATE_FIELD_LAST) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    schema->as.object.duplicate_policy = policy;
    return CVAL_STATUS_OK;
}

/* ------------------------------------------------------------------------- */
/* Custom validators and logical builders                                    */
/* ------------------------------------------------------------------------- */

cval_status_t cval_schema_add_custom_validator(cval_schema_t *schema, cval_validator_fn validator,
                                               void *user_data,
                                               cval_user_data_destroy_fn destroy_fn) {
    cval_status_t status = any_builder_check(schema);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (validator == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    if (schema->custom_count == schema->custom_capacity) {
        size_t new_capacity = schema->custom_capacity == 0 ? 2u : schema->custom_capacity * 2u;
        if (new_capacity < schema->custom_capacity) {
            return CVAL_STATUS_OUT_OF_MEMORY;
        }
        void *grown = schema->customs;
        status = cval__grow_array(&schema->allocator, &grown, schema->custom_capacity,
                                  new_capacity, sizeof(cval_custom_validator_t));
        if (status != CVAL_STATUS_OK) {
            return status;
        }
        schema->customs = grown;
        schema->custom_capacity = new_capacity;
    }
    cval_custom_validator_t *entry = &schema->customs[schema->custom_count];
    entry->function = validator;
    entry->user_data = user_data;
    entry->destroy = destroy_fn;
    schema->custom_count += 1u;
    return CVAL_STATUS_OK;
}

static cval_status_t branch_add(cval_schema_t *schema, cval_schema_type_t type,
                                const cval_schema_t *branch) {
    cval_status_t status = builder_check(schema, type);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (branch == NULL || branch == schema || schema_references(branch, schema, 0)) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    if (schema->as.branches.count == schema->as.branches.capacity) {
        size_t new_capacity = schema->as.branches.capacity == 0 ? 2u
                                                               : schema->as.branches.capacity * 2u;
        if (new_capacity < schema->as.branches.capacity) {
            return CVAL_STATUS_OUT_OF_MEMORY;
        }
        void *grown = schema->as.branches.branches;
        status = cval__grow_array(&schema->allocator, &grown, schema->as.branches.capacity,
                                  new_capacity, sizeof(cval_schema_t *));
        if (status != CVAL_STATUS_OK) {
            return status;
        }
        schema->as.branches.branches = grown;
        schema->as.branches.capacity = new_capacity;
    }
    schema->as.branches.branches[schema->as.branches.count] =
        cval_schema_retain((cval_schema_t *) branch);
    schema->as.branches.count += 1u;
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_all_of_add(cval_schema_t *schema, const cval_schema_t *branch) {
    return branch_add(schema, CVAL_SCHEMA_ALL_OF, branch);
}

cval_status_t cval_schema_any_of_add(cval_schema_t *schema, const cval_schema_t *branch) {
    return branch_add(schema, CVAL_SCHEMA_ANY_OF, branch);
}

cval_status_t cval_schema_not_set(cval_schema_t *schema, const cval_schema_t *inner) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_NOT);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (inner == schema || (inner != NULL && schema_references(inner, schema, 0))) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    cval_schema_t *new_inner = cval_schema_retain((cval_schema_t *) inner);
    cval_schema_t *old_inner = schema->as.inner;
    schema->as.inner = new_inner;
    schema_release(old_inner);
    return CVAL_STATUS_OK;
}

static cval_status_t conditional_set(cval_schema_t *schema, cval_schema_t **slot,
                                     const cval_schema_t *branch) {
    cval_status_t status = builder_check(schema, CVAL_SCHEMA_CONDITIONAL);
    if (status != CVAL_STATUS_OK) {
        return status;
    }
    if (branch == schema || (branch != NULL && schema_references(branch, schema, 0))) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    cval_schema_t *new_branch = cval_schema_retain((cval_schema_t *) branch);
    cval_schema_t *old_branch = *slot;
    *slot = new_branch;
    schema_release(old_branch);
    return CVAL_STATUS_OK;
}

cval_status_t cval_schema_conditional_set_if(cval_schema_t *schema,
                                             const cval_schema_t *condition) {
    if (schema == NULL || schema->type != CVAL_SCHEMA_CONDITIONAL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    return conditional_set(schema, &schema->as.conditional.condition, condition);
}

cval_status_t cval_schema_conditional_set_then(cval_schema_t *schema,
                                               const cval_schema_t *branch) {
    if (schema == NULL || schema->type != CVAL_SCHEMA_CONDITIONAL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    return conditional_set(schema, &schema->as.conditional.then_branch, branch);
}

cval_status_t cval_schema_conditional_set_else(cval_schema_t *schema,
                                               const cval_schema_t *branch) {
    if (schema == NULL || schema->type != CVAL_SCHEMA_CONDITIONAL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    return conditional_set(schema, &schema->as.conditional.else_branch, branch);
}

/* ------------------------------------------------------------------------- */
/* Finalization and definition validation                                    */
/* ------------------------------------------------------------------------- */

static bool string_length_constraints_allow(const cval_schema_t *schema, size_t length) {
    if (schema->as.string.has_min && length < schema->as.string.min_length) {
        return false;
    }
    if (schema->as.string.has_max && length > schema->as.string.max_length) {
        return false;
    }
    if (schema->as.string.has_exact && length != schema->as.string.exact_length) {
        return false;
    }
    return true;
}

static bool cval__int_divisible(int64_t value, uint64_t divisor) {
    if (divisor == (uint64_t) INT64_MAX + 1u) {
        return value == 0 || value == INT64_MIN;
    }
    return value % (int64_t) divisor == 0;
}

static bool sint_satisfies(const cval_schema_t *schema, int64_t value) {
    if (schema->as.sint.has_min &&
        (schema->as.sint.min_exclusive ? value <= schema->as.sint.min_value
                                       : value < schema->as.sint.min_value)) {
        return false;
    }
    if (schema->as.sint.has_max &&
        (schema->as.sint.max_exclusive ? value >= schema->as.sint.max_value
                                       : value > schema->as.sint.max_value)) {
        return false;
    }
    if (schema->as.sint.has_equals && value != schema->as.sint.equals_value) {
        return false;
    }
    if (schema->as.sint.has_not_equals && value == schema->as.sint.not_equals_value) {
        return false;
    }
    if (schema->as.sint.positive && value <= 0) {
        return false;
    }
    if (schema->as.sint.negative && value >= 0) {
        return false;
    }
    if (schema->as.sint.non_zero && value == 0) {
        return false;
    }
    if (schema->as.sint.has_multiple && !cval__int_divisible(value, schema->as.sint.multiple)) {
        return false;
    }
    return true;
}

static bool uint_satisfies(const cval_schema_t *schema, uint64_t value) {
    if (schema->as.uint.has_min &&
        (schema->as.uint.min_exclusive ? value <= schema->as.uint.min_value
                                       : value < schema->as.uint.min_value)) {
        return false;
    }
    if (schema->as.uint.has_max &&
        (schema->as.uint.max_exclusive ? value >= schema->as.uint.max_value
                                       : value > schema->as.uint.max_value)) {
        return false;
    }
    if (schema->as.uint.has_equals && value != schema->as.uint.equals_value) {
        return false;
    }
    if (schema->as.uint.has_not_equals && value == schema->as.uint.not_equals_value) {
        return false;
    }
    if (schema->as.uint.positive && value == 0) {
        return false;
    }
    if (schema->as.uint.non_zero && value == 0) {
        return false;
    }
    if (schema->as.uint.has_multiple && value % schema->as.uint.multiple != 0) {
        return false;
    }
    return true;
}

static bool string_equals_satisfies(const cval_schema_t *schema, const char *data, size_t length) {
    if (!string_length_constraints_allow(schema, length)) {
        return false;
    }
    if (schema->as.string.has_equals &&
        !cval__bytes_equal(data, length, schema->as.string.equals,
                           schema->as.string.equals_length)) {
        return false;
    }
    if (schema->as.string.has_prefix) {
        if (schema->as.string.prefix_length > length ||
            !cval__bytes_equal(data, schema->as.string.prefix_length, schema->as.string.prefix,
                               schema->as.string.prefix_length)) {
            return false;
        }
    }
    if (schema->as.string.has_suffix) {
        if (schema->as.string.suffix_length > length ||
            !cval__bytes_equal(data + (length - schema->as.string.suffix_length),
                               schema->as.string.suffix_length, schema->as.string.suffix,
                               schema->as.string.suffix_length)) {
            return false;
        }
    }
    if (schema->as.string.has_contains) {
        bool found = false;
        if (schema->as.string.contains_length == 0) {
            found = true;
        } else if (schema->as.string.contains_length <= length) {
            for (size_t i = 0; i + schema->as.string.contains_length <= length; ++i) {
                if (cval__bytes_equal(data + i, schema->as.string.contains_length,
                                      schema->as.string.contains,
                                      schema->as.string.contains_length)) {
                    found = true;
                    break;
                }
            }
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

static cval_status_t validate_string_definition(const cval_schema_t *schema) {
    if (schema->as.string.has_min && schema->as.string.has_max &&
        schema->as.string.min_length > schema->as.string.max_length) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.string.has_exact) {
        if ((schema->as.string.has_min &&
             schema->as.string.exact_length < schema->as.string.min_length) ||
            (schema->as.string.has_max &&
             schema->as.string.exact_length > schema->as.string.max_length)) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
    }
    if (schema->as.string.has_equals && schema->as.string.has_equals_ci) {
        if (schema->as.string.equals_length != schema->as.string.equals_ci_length ||
            !cval__ascii_equal_ci(schema->as.string.equals, schema->as.string.equals_ci,
                                  schema->as.string.equals_length)) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
    }
    if (schema->as.string.has_equals &&
        !string_equals_satisfies(schema, schema->as.string.equals,
                                 schema->as.string.equals_length)) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.string.has_equals_ci) {
        if (!string_length_constraints_allow(schema, schema->as.string.equals_ci_length)) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
        if (schema->as.string.has_prefix &&
            (schema->as.string.prefix_length > schema->as.string.equals_ci_length ||
             !cval__ascii_equal_ci(schema->as.string.equals_ci, schema->as.string.prefix,
                                   schema->as.string.prefix_length))) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
        if (schema->as.string.has_suffix &&
            (schema->as.string.suffix_length > schema->as.string.equals_ci_length ||
             !cval__ascii_equal_ci(
                 schema->as.string.equals_ci +
                     (schema->as.string.equals_ci_length - schema->as.string.suffix_length),
                 schema->as.string.suffix, schema->as.string.suffix_length))) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
    }
    if (schema->as.string.has_prefix && schema->as.string.has_max &&
        schema->as.string.prefix_length > schema->as.string.max_length) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.string.has_suffix && schema->as.string.has_max &&
        schema->as.string.suffix_length > schema->as.string.max_length) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.string.has_contains && schema->as.string.has_max &&
        schema->as.string.contains_length > schema->as.string.max_length) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    return CVAL_STATUS_OK;
}

static cval_status_t validate_int_definition(const cval_schema_t *schema) {
    if (schema->as.sint.has_min && schema->as.sint.has_max) {
        if (schema->as.sint.min_value > schema->as.sint.max_value) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
        if (schema->as.sint.min_value == schema->as.sint.max_value &&
            (schema->as.sint.min_exclusive || schema->as.sint.max_exclusive)) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
    }
    if (schema->as.sint.positive && schema->as.sint.negative) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.sint.positive && schema->as.sint.has_max &&
        schema->as.sint.max_value <= 0) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.sint.negative && schema->as.sint.has_min &&
        schema->as.sint.min_value >= 0) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.sint.non_zero && schema->as.sint.has_min && schema->as.sint.has_max &&
        schema->as.sint.min_value == 0 && schema->as.sint.max_value == 0) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.sint.has_equals &&
        !sint_satisfies(schema, schema->as.sint.equals_value)) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    return CVAL_STATUS_OK;
}

static cval_status_t validate_uint_definition(const cval_schema_t *schema) {
    if (schema->as.uint.has_min && schema->as.uint.has_max) {
        if (schema->as.uint.min_value > schema->as.uint.max_value) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
        if (schema->as.uint.min_value == schema->as.uint.max_value &&
            (schema->as.uint.min_exclusive || schema->as.uint.max_exclusive)) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
    }
    if ((schema->as.uint.positive || schema->as.uint.non_zero) && schema->as.uint.has_max &&
        schema->as.uint.max_value == 0) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.uint.has_equals && !uint_satisfies(schema, schema->as.uint.equals_value)) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    return CVAL_STATUS_OK;
}

static cval_status_t validate_float_definition(const cval_schema_t *schema) {
    if (schema->as.floating.has_min && isnan(schema->as.floating.min_value)) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.floating.has_max && isnan(schema->as.floating.max_value)) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.floating.has_min && schema->as.floating.has_max) {
        if (schema->as.floating.min_value > schema->as.floating.max_value) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
        if (schema->as.floating.min_value == schema->as.floating.max_value &&
            (schema->as.floating.min_exclusive || schema->as.floating.max_exclusive)) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
    }
    if (schema->as.floating.positive && schema->as.floating.negative) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.floating.positive && schema->as.floating.has_max &&
        schema->as.floating.max_value <= 0.0) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.floating.negative && schema->as.floating.has_min &&
        schema->as.floating.min_value >= 0.0) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.floating.non_zero && schema->as.floating.has_min &&
        schema->as.floating.has_max && schema->as.floating.min_value == 0.0 &&
        schema->as.floating.max_value == 0.0) {
        return CVAL_STATUS_INVALID_SCHEMA;
    }
    if (schema->as.floating.has_equals) {
        const double expected = schema->as.floating.equals_value;
        const double tolerance = schema->as.floating.tolerance;
        if (isnan(expected) || isnan(tolerance) || !isfinite(tolerance) || tolerance < 0.0) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
        if (schema->as.floating.finite && !isfinite(expected)) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
        if (isinf(expected) && tolerance > 0.0) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
        const double lower = expected - tolerance;
        const double upper = expected + tolerance;
        if (schema->as.floating.has_min) {
            bool no_intersection =
                schema->as.floating.min_exclusive ? !(upper > schema->as.floating.min_value)
                                                  : !(upper >= schema->as.floating.min_value);
            if (no_intersection) {
                return CVAL_STATUS_INVALID_SCHEMA;
            }
        }
        if (schema->as.floating.has_max) {
            bool no_intersection =
                schema->as.floating.max_exclusive ? !(lower < schema->as.floating.max_value)
                                                  : !(lower <= schema->as.floating.max_value);
            if (no_intersection) {
                return CVAL_STATUS_INVALID_SCHEMA;
            }
        }
        if (schema->as.floating.positive && !(upper > 0.0)) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
        if (schema->as.floating.negative && !(lower < 0.0)) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
        if (schema->as.floating.non_zero && tolerance == 0.0 && expected == 0.0) {
            return CVAL_STATUS_INVALID_SCHEMA;
        }
    }
    return CVAL_STATUS_OK;
}
static cval_status_t finalize_node(cval_schema_t *schema, size_t depth) {
    if (schema == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    if (schema->finalized) {
        return CVAL_STATUS_OK;
    }
    if (depth > CVAL_MAX_DEPTH_LIMIT) {
        return CVAL_STATUS_LIMIT_EXCEEDED;
    }

    cval_status_t status = CVAL_STATUS_OK;
    switch (schema->type) {
        case CVAL_SCHEMA_STRING:
            status = validate_string_definition(schema);
            break;
        case CVAL_SCHEMA_INT:
            status = validate_int_definition(schema);
            break;
        case CVAL_SCHEMA_UINT:
            status = validate_uint_definition(schema);
            break;
        case CVAL_SCHEMA_FLOAT:
            status = validate_float_definition(schema);
            break;
        case CVAL_SCHEMA_BOOLEAN:
        case CVAL_SCHEMA_NULL:
            break;
        case CVAL_SCHEMA_ENUM:
            if (schema->as.enumeration.count == 0) {
                status = CVAL_STATUS_INVALID_SCHEMA;
            }
            break;
        case CVAL_SCHEMA_ARRAY: {
            if (schema->as.array.items == NULL) {
                status = CVAL_STATUS_INVALID_SCHEMA;
                break;
            }
            if (schema->as.array.has_min && schema->as.array.has_max &&
                schema->as.array.min_items > schema->as.array.max_items) {
                status = CVAL_STATUS_INVALID_SCHEMA;
                break;
            }
            if (schema->as.array.has_exact &&
                ((schema->as.array.has_min &&
                  schema->as.array.exact_items < schema->as.array.min_items) ||
                 (schema->as.array.has_max &&
                  schema->as.array.exact_items > schema->as.array.max_items))) {
                status = CVAL_STATUS_INVALID_SCHEMA;
                break;
            }
            status = finalize_node(schema->as.array.items, depth + 1u);
            break;
        }
        case CVAL_SCHEMA_OBJECT: {
            if (schema->as.object.has_min && schema->as.object.has_max &&
                schema->as.object.min_fields > schema->as.object.max_fields) {
                status = CVAL_STATUS_INVALID_SCHEMA;
                break;
            }
            if (schema->as.object.has_exact &&
                ((schema->as.object.has_min &&
                  schema->as.object.exact_fields < schema->as.object.min_fields) ||
                 (schema->as.object.has_max &&
                  schema->as.object.exact_fields > schema->as.object.max_fields))) {
                status = CVAL_STATUS_INVALID_SCHEMA;
                break;
            }
            if (schema->as.object.unknown_policy != CVAL_UNKNOWN_FIELD_REJECT &&
                schema->as.object.unknown_policy != CVAL_UNKNOWN_FIELD_ALLOW) {
                status = CVAL_STATUS_INVALID_SCHEMA;
                break;
            }
            if (schema->as.object.duplicate_policy != CVAL_DUPLICATE_FIELD_REJECT &&
                schema->as.object.duplicate_policy != CVAL_DUPLICATE_FIELD_FIRST &&
                schema->as.object.duplicate_policy != CVAL_DUPLICATE_FIELD_LAST) {
                status = CVAL_STATUS_INVALID_SCHEMA;
                break;
            }
            for (size_t i = 0; i < schema->as.object.count; ++i) {
                cval_object_field_t *field = &schema->as.object.fields[i];
                if (field->required && field->has_default) {
                    status = CVAL_STATUS_INVALID_SCHEMA;
                    break;
                }
                status = finalize_node(field->schema, depth + 1u);
                if (status != CVAL_STATUS_OK) {
                    break;
                }
                if (field->has_default) {
                    cval_type_t expected = cval_schema_expected_type(field->schema);
                    if (expected != CVAL_TYPE_NONE &&
                        field->default_value.value.type != expected) {
                        status = CVAL_STATUS_INVALID_SCHEMA;
                        break;
                    }
                }
            }
            break;
        }
        case CVAL_SCHEMA_CUSTOM:
            if (schema->custom_count == 0) {
                status = CVAL_STATUS_INVALID_SCHEMA;
            }
            break;
        case CVAL_SCHEMA_ALL_OF:
        case CVAL_SCHEMA_ANY_OF:
            if (schema->as.branches.count == 0) {
                status = CVAL_STATUS_INVALID_SCHEMA;
                break;
            }
            for (size_t i = 0; i < schema->as.branches.count; ++i) {
                status = finalize_node(schema->as.branches.branches[i], depth + 1u);
                if (status != CVAL_STATUS_OK) {
                    break;
                }
            }
            break;
        case CVAL_SCHEMA_NOT:
            if (schema->as.inner == NULL) {
                status = CVAL_STATUS_INVALID_SCHEMA;
                break;
            }
            status = finalize_node(schema->as.inner, depth + 1u);
            break;
        case CVAL_SCHEMA_CONDITIONAL:
            if (schema->as.conditional.condition == NULL ||
                (schema->as.conditional.then_branch == NULL &&
                 schema->as.conditional.else_branch == NULL)) {
                status = CVAL_STATUS_INVALID_SCHEMA;
                break;
            }
            status = finalize_node(schema->as.conditional.condition, depth + 1u);
            if (status == CVAL_STATUS_OK && schema->as.conditional.then_branch != NULL) {
                status = finalize_node(schema->as.conditional.then_branch, depth + 1u);
            }
            if (status == CVAL_STATUS_OK && schema->as.conditional.else_branch != NULL) {
                status = finalize_node(schema->as.conditional.else_branch, depth + 1u);
            }
            break;
        default:
            status = CVAL_STATUS_INVALID_SCHEMA;
            break;
    }

    if (status == CVAL_STATUS_OK) {
        schema->finalized = true;
    }
    return status;
}

cval_status_t cval_schema_finalize(cval_schema_t *schema) {
    if (schema == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    return finalize_node(schema, 0);
}
