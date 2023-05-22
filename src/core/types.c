#include <cval/types.h>

#include "internal/util.h"
#include "internal/value_internal.h"

#include <stddef.h>

#define CVAL__VALUE_MAX_RECURSION 1024u

const char *cval_type_name(cval_type_t type) {
    switch (type) {
        case CVAL_TYPE_NONE:
            return "none";
        case CVAL_TYPE_NULL:
            return "null";
        case CVAL_TYPE_BOOLEAN:
            return "boolean";
        case CVAL_TYPE_INT:
            return "int";
        case CVAL_TYPE_UINT:
            return "uint";
        case CVAL_TYPE_FLOAT:
            return "float";
        case CVAL_TYPE_STRING:
            return "string";
        case CVAL_TYPE_ARRAY:
            return "array";
        case CVAL_TYPE_OBJECT:
            return "object";
        default:
            return "unknown";
    }
}

cval_status_t cval__value_check_structure(const cval_value_t *value, size_t depth) {
    if (value == NULL) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    if (depth > CVAL__VALUE_MAX_RECURSION) {
        return CVAL_STATUS_LIMIT_EXCEEDED;
    }
    if (value->flags != 0) {
        return CVAL_STATUS_INVALID_ARGUMENT;
    }
    switch (value->type) {
        case CVAL_TYPE_NULL:
        case CVAL_TYPE_BOOLEAN:
        case CVAL_TYPE_INT:
        case CVAL_TYPE_UINT:
        case CVAL_TYPE_FLOAT:
            return CVAL_STATUS_OK;
        case CVAL_TYPE_STRING:
            if (value->as.string.length != 0 && value->as.string.data == NULL) {
                return CVAL_STATUS_INVALID_ARGUMENT;
            }
            return CVAL_STATUS_OK;
        case CVAL_TYPE_ARRAY:
            if (value->as.array.count != 0 && value->as.array.items == NULL) {
                return CVAL_STATUS_INVALID_ARGUMENT;
            }
            for (size_t i = 0; i < value->as.array.count; ++i) {
                cval_status_t status =
                    cval__value_check_structure(&value->as.array.items[i], depth + 1u);
                if (status != CVAL_STATUS_OK) {
                    return status;
                }
            }
            return CVAL_STATUS_OK;
        case CVAL_TYPE_OBJECT:
            if (value->as.object.count != 0 && value->as.object.fields == NULL) {
                return CVAL_STATUS_INVALID_ARGUMENT;
            }
            for (size_t i = 0; i < value->as.object.count; ++i) {
                const cval_field_t *field = &value->as.object.fields[i];
                if (field->name.length != 0 && field->name.data == NULL) {
                    return CVAL_STATUS_INVALID_ARGUMENT;
                }
                if (field->value == NULL) {
                    return CVAL_STATUS_INVALID_ARGUMENT;
                }
                cval_status_t status = cval__value_check_structure(field->value, depth + 1u);
                if (status != CVAL_STATUS_OK) {
                    return status;
                }
            }
            return CVAL_STATUS_OK;
        default:
            return CVAL_STATUS_INVALID_ARGUMENT;
    }
}

static bool value_equals_scalar(const cval_value_t *lhs, const cval_value_t *rhs) {
    switch (lhs->type) {
        case CVAL_TYPE_NONE:
        case CVAL_TYPE_NULL:
            return true;
        case CVAL_TYPE_BOOLEAN:
            return lhs->as.boolean == rhs->as.boolean;
        case CVAL_TYPE_INT:
            return lhs->as.integer == rhs->as.integer;
        case CVAL_TYPE_UINT:
            return lhs->as.uinteger == rhs->as.uinteger;
        case CVAL_TYPE_FLOAT:
            return lhs->as.floating == rhs->as.floating;
        case CVAL_TYPE_STRING:
            return cval__bytes_equal(lhs->as.string.data, lhs->as.string.length, rhs->as.string.data,
                                     rhs->as.string.length);
        default:
            return false;
    }
}

static bool object_fields_unique(const cval_value_t *value) {
    const size_t count = value->as.object.count;
    const cval_field_t *fields = value->as.object.fields;
    for (size_t i = 0; i < count; ++i) {
        if (fields[i].value == NULL || (fields[i].name.length != 0 && fields[i].name.data == NULL)) {
            return false;
        }
        for (size_t j = i + 1u; j < count; ++j) {
            if (cval__bytes_equal(fields[i].name.data, fields[i].name.length, fields[j].name.data,
                                  fields[j].name.length)) {
                return false;
            }
        }
    }
    return true;
}

bool cval__value_equals(const cval_value_t *lhs, const cval_value_t *rhs, size_t depth) {
    if (lhs == NULL || rhs == NULL) {
        return lhs == rhs;
    }
    if (depth > CVAL__VALUE_MAX_RECURSION) {
        return false;
    }
    if (lhs->type != rhs->type) {
        return false;
    }
    switch (lhs->type) {
        case CVAL_TYPE_NONE:
        case CVAL_TYPE_NULL:
        case CVAL_TYPE_BOOLEAN:
        case CVAL_TYPE_INT:
        case CVAL_TYPE_UINT:
        case CVAL_TYPE_FLOAT:
        case CVAL_TYPE_STRING:
            return value_equals_scalar(lhs, rhs);
        case CVAL_TYPE_ARRAY: {
            const size_t count = lhs->as.array.count;
            if (count != rhs->as.array.count) {
                return false;
            }
            if (count != 0 && (lhs->as.array.items == NULL || rhs->as.array.items == NULL)) {
                return false;
            }
            for (size_t i = 0; i < count; ++i) {
                if (!cval__value_equals(&lhs->as.array.items[i], &rhs->as.array.items[i],
                                        depth + 1u)) {
                    return false;
                }
            }
            return true;
        }
        case CVAL_TYPE_OBJECT: {
            const size_t count = lhs->as.object.count;
            if (count != rhs->as.object.count) {
                return false;
            }
            if (count != 0 && (lhs->as.object.fields == NULL || rhs->as.object.fields == NULL)) {
                return false;
            }
            if (!object_fields_unique(lhs) || !object_fields_unique(rhs)) {
                return false;
            }
            for (size_t i = 0; i < count; ++i) {
                const cval_field_t *left = &lhs->as.object.fields[i];
                const cval_field_t *match = NULL;
                for (size_t j = 0; j < count; ++j) {
                    const cval_field_t *right = &rhs->as.object.fields[j];
                    if (cval__bytes_equal(left->name.data, left->name.length, right->name.data,
                                          right->name.length)) {
                        match = right;
                        break;
                    }
                }
                if (match == NULL ||
                    !cval__value_equals(left->value, match->value, depth + 1u)) {
                    return false;
                }
            }
            return true;
        }
        default:
            return false;
    }
}

bool cval_value_equals(const cval_value_t *lhs, const cval_value_t *rhs) {
    return cval__value_equals(lhs, rhs, 0);
}
