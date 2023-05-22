#include <cval/schema.h>

#include "internal/schema_internal.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>

static cval_status_t emit_numeric_error(cval_validation_state_t *state, cval_error_code_t code,
                                        cval_type_t type, const char *message,
                                        const char *constraint) {
    cval_error_t error;
    cval_error_init(&error);
    error.code = code;
    error.expected_type = type;
    error.actual_type = type;
    cval_error_set_message(&error, message);
    cval_error_set_constraint(&error, constraint);
    return cval__state_emit(state, &error);
}

static bool int_divisible(int64_t value, uint64_t divisor) {
    if (divisor == (uint64_t) INT64_MAX + 1u) {
        return value == 0 || value == INT64_MIN;
    }
    return value % (int64_t) divisor == 0;
}

cval_status_t cval__validate_int(cval_validation_state_t *state, const cval_schema_t *schema,
                                 const cval_value_t *value) {
    const int64_t actual = value->as.integer;
    char constraint[CVAL_ERROR_CONSTRAINT_CAPACITY];
    cval_status_t status = CVAL_STATUS_OK;

    if (schema->as.sint.has_min) {
        bool violated = schema->as.sint.min_exclusive ? actual <= schema->as.sint.min_value
                                                      : actual < schema->as.sint.min_value;
        if (violated) {
            (void) snprintf(constraint, sizeof(constraint),
                            schema->as.sint.min_exclusive ? "exclusive_min=%" PRId64
                                                          : "min=%" PRId64,
                            schema->as.sint.min_value);
            status = emit_numeric_error(state, CVAL_ERROR_INT_TOO_SMALL, CVAL_TYPE_INT,
                                        "integer is below the minimum", constraint);
            if (status != CVAL_STATUS_OK || state->stop) {
                return status;
            }
        }
    }
    if (schema->as.sint.has_max) {
        bool violated = schema->as.sint.max_exclusive ? actual >= schema->as.sint.max_value
                                                      : actual > schema->as.sint.max_value;
        if (violated) {
            (void) snprintf(constraint, sizeof(constraint),
                            schema->as.sint.max_exclusive ? "exclusive_max=%" PRId64
                                                          : "max=%" PRId64,
                            schema->as.sint.max_value);
            status = emit_numeric_error(state, CVAL_ERROR_INT_TOO_LARGE, CVAL_TYPE_INT,
                                        "integer is above the maximum", constraint);
            if (status != CVAL_STATUS_OK || state->stop) {
                return status;
            }
        }
    }
    if (schema->as.sint.has_equals && actual != schema->as.sint.equals_value) {
        (void) snprintf(constraint, sizeof(constraint), "equals=%" PRId64,
                        schema->as.sint.equals_value);
        status = emit_numeric_error(state, CVAL_ERROR_INT_NOT_EQUAL, CVAL_TYPE_INT,
                                    "integer does not equal the required value", constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.sint.has_not_equals && actual == schema->as.sint.not_equals_value) {
        (void) snprintf(constraint, sizeof(constraint), "not_equals=%" PRId64,
                        schema->as.sint.not_equals_value);
        status = emit_numeric_error(state, CVAL_ERROR_INT_NOT_EQUAL, CVAL_TYPE_INT,
                                    "integer equals a forbidden value", constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.sint.positive && actual <= 0) {
        status = emit_numeric_error(state, CVAL_ERROR_INT_NOT_POSITIVE, CVAL_TYPE_INT,
                                    "integer must be greater than zero", "positive");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.sint.negative && actual >= 0) {
        status = emit_numeric_error(state, CVAL_ERROR_INT_NOT_NEGATIVE, CVAL_TYPE_INT,
                                    "integer must be less than zero", "negative");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.sint.non_zero && actual == 0) {
        status = emit_numeric_error(state, CVAL_ERROR_INT_ZERO, CVAL_TYPE_INT,
                                    "integer must not be zero", "non_zero");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.sint.has_multiple && !int_divisible(actual, schema->as.sint.multiple)) {
        (void) snprintf(constraint, sizeof(constraint), "multiple_of=%" PRIu64,
                        schema->as.sint.multiple);
        status = emit_numeric_error(state, CVAL_ERROR_INT_MULTIPLE, CVAL_TYPE_INT,
                                    "integer is not a multiple of the required divisor",
                                    constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    return CVAL_STATUS_OK;
}

cval_status_t cval__validate_uint(cval_validation_state_t *state, const cval_schema_t *schema,
                                  const cval_value_t *value) {
    const uint64_t actual = value->as.uinteger;
    char constraint[CVAL_ERROR_CONSTRAINT_CAPACITY];
    cval_status_t status = CVAL_STATUS_OK;

    if (schema->as.uint.has_min) {
        bool violated = schema->as.uint.min_exclusive ? actual <= schema->as.uint.min_value
                                                      : actual < schema->as.uint.min_value;
        if (violated) {
            (void) snprintf(constraint, sizeof(constraint),
                            schema->as.uint.min_exclusive ? "exclusive_min=%" PRIu64
                                                          : "min=%" PRIu64,
                            schema->as.uint.min_value);
            status = emit_numeric_error(state, CVAL_ERROR_INT_TOO_SMALL, CVAL_TYPE_UINT,
                                        "unsigned integer is below the minimum", constraint);
            if (status != CVAL_STATUS_OK || state->stop) {
                return status;
            }
        }
    }
    if (schema->as.uint.has_max) {
        bool violated = schema->as.uint.max_exclusive ? actual >= schema->as.uint.max_value
                                                      : actual > schema->as.uint.max_value;
        if (violated) {
            (void) snprintf(constraint, sizeof(constraint),
                            schema->as.uint.max_exclusive ? "exclusive_max=%" PRIu64
                                                          : "max=%" PRIu64,
                            schema->as.uint.max_value);
            status = emit_numeric_error(state, CVAL_ERROR_INT_TOO_LARGE, CVAL_TYPE_UINT,
                                        "unsigned integer is above the maximum", constraint);
            if (status != CVAL_STATUS_OK || state->stop) {
                return status;
            }
        }
    }
    if (schema->as.uint.has_equals && actual != schema->as.uint.equals_value) {
        (void) snprintf(constraint, sizeof(constraint), "equals=%" PRIu64,
                        schema->as.uint.equals_value);
        status = emit_numeric_error(state, CVAL_ERROR_INT_NOT_EQUAL, CVAL_TYPE_UINT,
                                    "unsigned integer does not equal the required value",
                                    constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.uint.has_not_equals && actual == schema->as.uint.not_equals_value) {
        (void) snprintf(constraint, sizeof(constraint), "not_equals=%" PRIu64,
                        schema->as.uint.not_equals_value);
        status = emit_numeric_error(state, CVAL_ERROR_INT_NOT_EQUAL, CVAL_TYPE_UINT,
                                    "unsigned integer equals a forbidden value", constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.uint.positive && actual == 0) {
        status = emit_numeric_error(state, CVAL_ERROR_INT_NOT_POSITIVE, CVAL_TYPE_UINT,
                                    "unsigned integer must be greater than zero", "positive");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.uint.non_zero && actual == 0) {
        status = emit_numeric_error(state, CVAL_ERROR_INT_ZERO, CVAL_TYPE_UINT,
                                    "unsigned integer must not be zero", "non_zero");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.uint.has_multiple && actual % schema->as.uint.multiple != 0) {
        (void) snprintf(constraint, sizeof(constraint), "multiple_of=%" PRIu64,
                        schema->as.uint.multiple);
        status = emit_numeric_error(state, CVAL_ERROR_INT_MULTIPLE, CVAL_TYPE_UINT,
                                    "unsigned integer is not a multiple of the required divisor",
                                    constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    return CVAL_STATUS_OK;
}

static bool float_equals(double actual, double expected, double tolerance) {
    if (isinf(expected)) {
        return tolerance == 0.0 && actual == expected;
    }
    if (isnan(actual)) {
        return false;
    }
    return fabs(actual - expected) <= tolerance;
}

cval_status_t cval__validate_float(cval_validation_state_t *state, const cval_schema_t *schema,
                                   const cval_value_t *value) {
    const double actual = value->as.floating;
    char constraint[CVAL_ERROR_CONSTRAINT_CAPACITY];
    cval_status_t status = CVAL_STATUS_OK;

    if (isnan(actual)) {
        if (!schema->as.floating.allow_nan) {
            return emit_numeric_error(state, CVAL_ERROR_FLOAT_NAN, CVAL_TYPE_FLOAT,
                                      "NaN is not allowed", "allow_nan=false");
        }
        if (schema->as.floating.finite) {
            return emit_numeric_error(state, CVAL_ERROR_FLOAT_NOT_FINITE, CVAL_TYPE_FLOAT,
                                      "number must be finite", "finite");
        }
        bool ordered = schema->as.floating.has_min || schema->as.floating.has_max ||
                       schema->as.floating.has_equals || schema->as.floating.positive ||
                       schema->as.floating.negative || schema->as.floating.non_zero;
        if (ordered) {
            return emit_numeric_error(state, CVAL_ERROR_FLOAT_NAN, CVAL_TYPE_FLOAT,
                                      "NaN cannot satisfy ordered or equality constraints",
                                      "allow_nan");
        }
        return CVAL_STATUS_OK;
    }
    if (schema->as.floating.finite && !isfinite(actual)) {
        return emit_numeric_error(state, CVAL_ERROR_FLOAT_NOT_FINITE, CVAL_TYPE_FLOAT,
                                  "number must be finite", "finite");
    }
    if (schema->as.floating.has_min) {
        bool violated = schema->as.floating.min_exclusive ? actual <= schema->as.floating.min_value
                                                          : actual < schema->as.floating.min_value;
        if (violated) {
            (void) snprintf(constraint, sizeof(constraint),
                            schema->as.floating.min_exclusive ? "exclusive_min=%g" : "min=%g",
                            schema->as.floating.min_value);
            status = emit_numeric_error(state, CVAL_ERROR_FLOAT_TOO_SMALL, CVAL_TYPE_FLOAT,
                                        "number is below the minimum", constraint);
            if (status != CVAL_STATUS_OK || state->stop) {
                return status;
            }
        }
    }
    if (schema->as.floating.has_max) {
        bool violated = schema->as.floating.max_exclusive ? actual >= schema->as.floating.max_value
                                                          : actual > schema->as.floating.max_value;
        if (violated) {
            (void) snprintf(constraint, sizeof(constraint),
                            schema->as.floating.max_exclusive ? "exclusive_max=%g" : "max=%g",
                            schema->as.floating.max_value);
            status = emit_numeric_error(state, CVAL_ERROR_FLOAT_TOO_LARGE, CVAL_TYPE_FLOAT,
                                        "number is above the maximum", constraint);
            if (status != CVAL_STATUS_OK || state->stop) {
                return status;
            }
        }
    }
    if (schema->as.floating.has_equals &&
        !float_equals(actual, schema->as.floating.equals_value, schema->as.floating.tolerance)) {
        (void) snprintf(constraint, sizeof(constraint), "equals=%g,tolerance=%g",
                        schema->as.floating.equals_value, schema->as.floating.tolerance);
        status = emit_numeric_error(state, CVAL_ERROR_FLOAT_NOT_EQUAL, CVAL_TYPE_FLOAT,
                                    "number does not equal the required value within tolerance",
                                    constraint);
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.floating.positive && !(actual > 0.0)) {
        status = emit_numeric_error(state, CVAL_ERROR_FLOAT_NOT_POSITIVE, CVAL_TYPE_FLOAT,
                                    "number must be greater than zero", "positive");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.floating.negative && !(actual < 0.0)) {
        status = emit_numeric_error(state, CVAL_ERROR_FLOAT_NOT_NEGATIVE, CVAL_TYPE_FLOAT,
                                    "number must be less than zero", "negative");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    if (schema->as.floating.non_zero && actual == 0.0) {
        status = emit_numeric_error(state, CVAL_ERROR_FLOAT_ZERO, CVAL_TYPE_FLOAT,
                                    "number must not be zero", "non_zero");
        if (status != CVAL_STATUS_OK || state->stop) {
            return status;
        }
    }
    return CVAL_STATUS_OK;
}
