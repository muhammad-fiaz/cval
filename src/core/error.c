#include <cval/error.h>

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static void copy_truncated(char *destination, size_t capacity, const char *source) {
    if (capacity == 0) {
        return;
    }
    if (source == NULL) {
        destination[0] = '\0';
        return;
    }
    size_t length = strlen(source);
    if (length >= capacity) {
        length = capacity - 1u;
    }
    if (length > 0) {
        memcpy(destination, source, length);
    }
    destination[length] = '\0';
}

void cval_error_init(cval_error_t *error) {
    if (error == NULL) {
        return;
    }
    memset(error, 0, sizeof(*error));
    error->struct_size = (uint32_t) sizeof(*error);
}

void cval_error_set_code(cval_error_t *error, cval_error_code_t code) {
    if (error != NULL) {
        error->code = code;
    }
}

void cval_error_set_message(cval_error_t *error, const char *message) {
    if (error != NULL) {
        copy_truncated(error->message, sizeof(error->message), message);
    }
}

void cval_error_set_messagef(cval_error_t *error, const char *format, ...) {
    if (error == NULL) {
        return;
    }
    if (format == NULL) {
        error->message[0] = '\0';
        return;
    }
    va_list args;
    va_start(args, format);
    int written = vsnprintf(error->message, sizeof(error->message), format, args);
    va_end(args);
    if (written < 0) {
        error->message[0] = '\0';
    } else {
        error->message[sizeof(error->message) - 1u] = '\0';
    }
}

void cval_error_set_constraint(cval_error_t *error, const char *constraint) {
    if (error != NULL) {
        copy_truncated(error->constraint, sizeof(error->constraint), constraint);
    }
}

const char *cval_error_code_string(cval_error_code_t code) {
    switch (code) {
        case CVAL_ERROR_NONE:
            return "none";
        case CVAL_ERROR_INVALID_TYPE:
            return "invalid_type";
        case CVAL_ERROR_REQUIRED:
            return "required";
        case CVAL_ERROR_UNKNOWN_FIELD:
            return "unknown_field";
        case CVAL_ERROR_DUPLICATE_FIELD:
            return "duplicate_field";
        case CVAL_ERROR_STRING_TOO_SHORT:
            return "string_too_short";
        case CVAL_ERROR_STRING_TOO_LONG:
            return "string_too_long";
        case CVAL_ERROR_STRING_LENGTH:
            return "string_length";
        case CVAL_ERROR_STRING_NOT_EQUAL:
            return "string_not_equal";
        case CVAL_ERROR_STRING_PREFIX:
            return "string_prefix";
        case CVAL_ERROR_STRING_SUFFIX:
            return "string_suffix";
        case CVAL_ERROR_STRING_SUBSTRING:
            return "string_substring";
        case CVAL_ERROR_STRING_FORMAT:
            return "string_format";
        case CVAL_ERROR_INT_TOO_SMALL:
            return "int_too_small";
        case CVAL_ERROR_INT_TOO_LARGE:
            return "int_too_large";
        case CVAL_ERROR_INT_NOT_EQUAL:
            return "int_not_equal";
        case CVAL_ERROR_INT_MULTIPLE:
            return "int_multiple";
        case CVAL_ERROR_INT_NOT_POSITIVE:
            return "int_not_positive";
        case CVAL_ERROR_INT_NOT_NEGATIVE:
            return "int_not_negative";
        case CVAL_ERROR_INT_ZERO:
            return "int_zero";
        case CVAL_ERROR_FLOAT_TOO_SMALL:
            return "float_too_small";
        case CVAL_ERROR_FLOAT_TOO_LARGE:
            return "float_too_large";
        case CVAL_ERROR_FLOAT_NOT_EQUAL:
            return "float_not_equal";
        case CVAL_ERROR_FLOAT_NOT_FINITE:
            return "float_not_finite";
        case CVAL_ERROR_FLOAT_NAN:
            return "float_nan";
        case CVAL_ERROR_FLOAT_NOT_POSITIVE:
            return "float_not_positive";
        case CVAL_ERROR_FLOAT_NOT_NEGATIVE:
            return "float_not_negative";
        case CVAL_ERROR_FLOAT_ZERO:
            return "float_zero";
        case CVAL_ERROR_BOOL_NOT_EQUAL:
            return "bool_not_equal";
        case CVAL_ERROR_NULL_EXPECTED:
            return "null_expected";
        case CVAL_ERROR_ARRAY_TOO_SHORT:
            return "array_too_short";
        case CVAL_ERROR_ARRAY_TOO_LONG:
            return "array_too_long";
        case CVAL_ERROR_ARRAY_LENGTH:
            return "array_length";
        case CVAL_ERROR_ARRAY_NOT_UNIQUE:
            return "array_not_unique";
        case CVAL_ERROR_OBJECT_TOO_FEW_FIELDS:
            return "object_too_few_fields";
        case CVAL_ERROR_OBJECT_TOO_MANY_FIELDS:
            return "object_too_many_fields";
        case CVAL_ERROR_ENUM_MISMATCH:
            return "enum_mismatch";
        case CVAL_ERROR_ANY_OF:
            return "any_of";
        case CVAL_ERROR_NOT_MATCHED:
            return "not_matched";
        case CVAL_ERROR_CUSTOM:
            return "custom";
        case CVAL_ERROR_MAX_DEPTH:
            return "max_depth";
        default:
            return "unknown error";
    }
}

const char *cval_error_message(const cval_error_t *error) {
    return error != NULL ? error->message : "";
}

const char *cval_error_path(const cval_error_t *error) {
    return error != NULL ? error->path : "";
}

const char *cval_error_field(const cval_error_t *error) {
    return error != NULL ? error->field : "";
}

typedef struct format_sink {
    char *buffer;
    size_t capacity;
    size_t used;
    size_t required;
} format_sink_t;

static void sink_append(format_sink_t *sink, const char *text) {
    if (text == NULL) {
        return;
    }
    size_t length = strlen(text);
    if (sink->buffer != NULL && sink->capacity > 0) {
        size_t available = sink->capacity - 1u - sink->used;
        size_t copy = length < available ? length : available;
        if (copy > 0) {
            memcpy(sink->buffer + sink->used, text, copy);
            sink->used += copy;
            sink->buffer[sink->used] = '\0';
        }
    }
    if (length > SIZE_MAX - sink->required) {
        sink->required = SIZE_MAX;
    } else {
        sink->required += length;
    }
}

size_t cval_error_format(const cval_error_t *error, char *buffer, size_t buffer_size) {
    if (buffer != NULL && buffer_size > 0) {
        buffer[0] = '\0';
    }
    if (error == NULL) {
        return 0;
    }
    format_sink_t sink;
    sink.buffer = buffer;
    sink.capacity = buffer_size;
    sink.used = 0;
    sink.required = 0;

    sink_append(&sink, "[");
    sink_append(&sink, cval_error_code_string(error->code));
    sink_append(&sink, "]");
    if (error->path[0] != '\0') {
        sink_append(&sink, " ");
        sink_append(&sink, error->path);
        sink_append(&sink, ":");
    }
    if (error->message[0] != '\0') {
        sink_append(&sink, " ");
        sink_append(&sink, error->message);
    }
    return sink.required;
}
