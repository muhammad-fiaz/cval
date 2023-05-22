#ifndef CVAL_INTERNAL_SCHEMA_H
#define CVAL_INTERNAL_SCHEMA_H

#include <cval/allocator.h>
#include <cval/error.h>
#include <cval/format.h>
#include <cval/result.h>
#include <cval/schema.h>
#include <cval/status.h>
#include <cval/types.h>
#include <cval/validator.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Single-allocation block header used for deep-copied default values. */
typedef union cval_owned_block {
    struct {
        union cval_owned_block *next;
        size_t total_size;
    } link;
    long double alignment;
} cval_owned_block_t;

typedef struct cval_owned_value {
    cval_value_t value;
    cval_owned_block_t *blocks;
} cval_owned_value_t;

typedef struct cval_custom_validator {
    cval_validator_fn function;
    void *user_data;
    cval_user_data_destroy_fn destroy;
} cval_custom_validator_t;

typedef struct cval_enum_value {
    union {
        struct {
            char *data;
            size_t length;
        } string;
        int64_t integer;
        uint64_t uinteger;
    } as;
} cval_enum_value_t;

typedef struct cval_object_field {
    char *name;
    size_t name_length;
    cval_schema_t *schema;
    bool required;
    bool has_default;
    cval_owned_value_t default_value;
} cval_object_field_t;

struct cval_schema {
    uint32_t refcount;
    cval_allocator_t allocator;
    cval_schema_type_t type;
    bool finalized;
    char *name;
    char *description;
    uint64_t user_tag;

    cval_custom_validator_t *customs;
    size_t custom_count;
    size_t custom_capacity;

    union {
        struct {
            bool has_min;
            bool has_max;
            bool has_exact;
            bool has_equals;
            bool has_equals_ci;
            bool has_prefix;
            bool has_suffix;
            bool has_contains;
            bool has_format;
            size_t min_length;
            size_t max_length;
            size_t exact_length;
            char *equals;
            size_t equals_length;
            char *equals_ci;
            size_t equals_ci_length;
            char *prefix;
            size_t prefix_length;
            char *suffix;
            size_t suffix_length;
            char *contains;
            size_t contains_length;
            cval_format_t format;
        } string;

        struct {
            bool has_min;
            bool min_exclusive;
            bool has_max;
            bool max_exclusive;
            bool has_equals;
            bool has_not_equals;
            bool positive;
            bool negative;
            bool non_zero;
            bool has_multiple;
            int64_t min_value;
            int64_t max_value;
            int64_t equals_value;
            int64_t not_equals_value;
            uint64_t multiple;
        } sint;

        struct {
            bool has_min;
            bool min_exclusive;
            bool has_max;
            bool max_exclusive;
            bool has_equals;
            bool has_not_equals;
            bool positive;
            bool non_zero;
            bool has_multiple;
            uint64_t min_value;
            uint64_t max_value;
            uint64_t equals_value;
            uint64_t not_equals_value;
            uint64_t multiple;
        } uint;

        struct {
            bool has_min;
            bool min_exclusive;
            bool has_max;
            bool max_exclusive;
            bool has_equals;
            bool positive;
            bool negative;
            bool non_zero;
            bool finite;
            bool allow_nan;
            double min_value;
            double max_value;
            double equals_value;
            double tolerance;
        } floating;

        struct {
            bool has_expected;
            bool expected;
        } boolean;

        struct {
            cval_type_t base_type;
            cval_enum_value_t *values;
            size_t count;
            size_t capacity;
        } enumeration;

        struct {
            bool has_min;
            bool has_max;
            bool has_exact;
            bool unique;
            size_t min_items;
            size_t max_items;
            size_t exact_items;
            cval_schema_t *items;
        } array;

        struct {
            bool has_min;
            bool has_max;
            bool has_exact;
            size_t min_fields;
            size_t max_fields;
            size_t exact_fields;
            cval_unknown_field_policy_t unknown_policy;
            cval_duplicate_field_policy_t duplicate_policy;
            cval_object_field_t *fields;
            size_t count;
            size_t capacity;
        } object;

        struct {
            cval_schema_t **branches;
            size_t count;
            size_t capacity;
        } branches;

        cval_schema_t *inner;

        struct {
            cval_schema_t *condition;
            cval_schema_t *then_branch;
            cval_schema_t *else_branch;
        } conditional;
    } as;
};

typedef struct cval_validation_state {
    cval_result_t *result;
    const cval_validation_options_t *options;
    const cval_value_t *root;
    size_t max_depth;
    size_t depth;
    bool stop;
    char path[CVAL_ERROR_PATH_CAPACITY];
    size_t path_length;
    char field[CVAL_ERROR_FIELD_CAPACITY];
    size_t field_length;
    bool has_index;
    size_t index;
} cval_validation_state_t;

typedef struct cval_path_mark {
    size_t path_length;
    size_t field_length;
    char field[CVAL_ERROR_FIELD_CAPACITY];
    bool has_index;
    size_t index;
} cval_path_mark_t;

void cval__state_mark(const cval_validation_state_t *state, cval_path_mark_t *mark);
void cval__state_restore(cval_validation_state_t *state, const cval_path_mark_t *mark);
void cval__state_push_field(cval_validation_state_t *state, const char *name, size_t length);
void cval__state_push_index(cval_validation_state_t *state, size_t index);

/* Emits an error using the state's current path/field/index and applies stop rules. */
cval_status_t cval__state_emit(cval_validation_state_t *state, cval_error_t *error);

/* Central recursive dispatcher; modules and logical handlers call this. */
cval_status_t cval__validate_node(cval_validation_state_t *state, const cval_schema_t *schema,
                                  const cval_value_t *value, const cval_value_t *parent,
                                  size_t depth);

/* Primitive/collection validators. Each assumes the value type already matches. */
cval_status_t cval__validate_string(cval_validation_state_t *state, const cval_schema_t *schema,
                                    const cval_value_t *value);
cval_status_t cval__validate_int(cval_validation_state_t *state, const cval_schema_t *schema,
                                 const cval_value_t *value);
cval_status_t cval__validate_uint(cval_validation_state_t *state, const cval_schema_t *schema,
                                  const cval_value_t *value);
cval_status_t cval__validate_float(cval_validation_state_t *state, const cval_schema_t *schema,
                                   const cval_value_t *value);
cval_status_t cval__validate_boolean(cval_validation_state_t *state, const cval_schema_t *schema,
                                     const cval_value_t *value);
cval_status_t cval__validate_enum(cval_validation_state_t *state, const cval_schema_t *schema,
                                  const cval_value_t *value);
cval_status_t cval__validate_array(cval_validation_state_t *state, const cval_schema_t *schema,
                                   const cval_value_t *value);
cval_status_t cval__validate_object(cval_validation_state_t *state, const cval_schema_t *schema,
                                    const cval_value_t *value);

#endif /* CVAL_INTERNAL_SCHEMA_H */
