#ifndef CVAL_CPP_HPP
#define CVAL_CPP_HPP

/*
 * Optional header-only C++20 wrapper for the CVAL C API.
 *
 * The wrapper is move-only RAII: cval::schema owns one schema reference and
 * cval::result owns its error storage. Builder methods throw std::runtime_error
 * on failure when exceptions are enabled (and abort otherwise). validate() is
 * noexcept and never throws; validate_or_throw() throws cval::validation_error
 * when validation fails or aborts operationally.
 *
 * The C ABI remains the source of truth; this header adds no new runtime
 * dependency and is safe to include from multiple translation units.
 */

#include <cval/cval.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
#    define CVAL_CPP_HAS_EXCEPTIONS 1
#else
#    define CVAL_CPP_HAS_EXCEPTIONS 0
#endif

namespace cval {

/* ------------------------------------------------------------------------- */
/* Convenience value factories                                               */
/* ------------------------------------------------------------------------- */

[[nodiscard]] inline cval_value_t make_null() noexcept { return cval_value_null(); }
[[nodiscard]] inline cval_value_t make_bool(bool value) noexcept { return cval_value_bool(value); }
[[nodiscard]] inline cval_value_t make_int(std::int64_t value) noexcept {
    return cval_value_int(value);
}
[[nodiscard]] inline cval_value_t make_uint(std::uint64_t value) noexcept {
    return cval_value_uint(value);
}
[[nodiscard]] inline cval_value_t make_float(double value) noexcept {
    return cval_value_float(value);
}
[[nodiscard]] inline cval_value_t make_string(std::string_view text) noexcept {
    return cval_value_string(text.data(), text.size());
}
[[nodiscard]] inline cval_value_t make_array(cval_value_t *items, std::size_t count) noexcept {
    return cval_value_array(items, count);
}
[[nodiscard]] inline cval_value_t make_object(cval_field_t *fields, std::size_t count) noexcept {
    return cval_value_object(fields, count);
}

namespace detail {

[[noreturn]] inline void fail(cval_status_t status) {
#if CVAL_CPP_HAS_EXCEPTIONS
    throw std::runtime_error(std::string("CVAL: ") + cval_status_string(status));
#else
    (void) status;
    std::abort();
#endif
}

inline void check(cval_status_t status) {
    if (status != CVAL_STATUS_OK) {
        fail(status);
    }
}

} /* namespace detail */

/* ------------------------------------------------------------------------- */
/* Result                                                                    */
/* ------------------------------------------------------------------------- */

class result {
public:
    result() noexcept {
        if (cval_result_init(&raw_, nullptr) != CVAL_STATUS_OK) {
            std::abort();
        }
    }

    explicit result(const cval_allocator_t *allocator) noexcept {
        if (cval_result_init(&raw_, allocator) != CVAL_STATUS_OK) {
            std::abort();
        }
    }

    result(const result &) = delete;
    result &operator=(const result &) = delete;

    result(result &&other) noexcept {
        raw_ = other.raw_;
        if (cval_result_move(&raw_, &other.raw_) != CVAL_STATUS_OK) {
            std::abort();
        }
    }

    result &operator=(result &&other) noexcept {
        if (this != &other) {
            cval_result_destroy(&raw_);
            if (cval_result_move(&raw_, &other.raw_) != CVAL_STATUS_OK) {
                std::abort();
            }
        }
        return *this;
    }

    ~result() { cval_result_destroy(&raw_); }

    [[nodiscard]] bool valid() const noexcept { return cval_result_is_valid(&raw_); }
    [[nodiscard]] explicit operator bool() const noexcept { return valid(); }
    [[nodiscard]] cval_status_t status() const noexcept { return cval_result_status(&raw_); }
    [[nodiscard]] bool truncated() const noexcept { return cval_result_truncated(&raw_); }
    [[nodiscard]] std::size_t error_count() const noexcept {
        return cval_result_error_count(&raw_);
    }
    [[nodiscard]] const cval_error_t *error(std::size_t index) const noexcept {
        return cval_result_error(&raw_, index);
    }
    [[nodiscard]] std::size_t format(std::string &out) const {
        std::size_t required = cval_result_format(&raw_, nullptr, 0);
        out.resize(required);
        if (required > 0) {
            std::string buffer(required + 1, '\0');
            (void) cval_result_format(&raw_, buffer.data(), buffer.size());
            out.assign(buffer.c_str(), required);
        }
        return required;
    }
    [[nodiscard]] std::string format() const {
        std::string out;
        (void) format(out);
        return out;
    }
    void reset() noexcept { cval_result_reset(&raw_); }
    [[nodiscard]] cval_result_t *native() noexcept { return &raw_; }
    [[nodiscard]] const cval_result_t *native() const noexcept { return &raw_; }

private:
    cval_result_t raw_{};
};

/* ------------------------------------------------------------------------- */
/* Validation error                                                          */
/* ------------------------------------------------------------------------- */

class validation_error : public std::runtime_error {
public:
    explicit validation_error(result &&failed)
        : std::runtime_error(build_message(failed)),
          result_(std::make_shared<result>(std::move(failed))) {}

    [[nodiscard]] const result &errors() const noexcept { return *result_; }
    [[nodiscard]] cval_status_t status() const noexcept { return result_->status(); }

private:
    static std::string build_message(const result &failed) {
        std::string text = "CVAL validation failed (";
        text += cval_status_string(failed.status());
        text += ")";
        std::string formatted = failed.format();
        if (!formatted.empty()) {
            text += ":\n";
            text += formatted;
        }
        return text;
    }

    std::shared_ptr<result> result_;
};

/* ------------------------------------------------------------------------- */
/* Schema                                                                    */
/* ------------------------------------------------------------------------- */

class schema {
public:
    explicit schema(cval_schema_type_t type) {
        cval_status_t status = cval_schema_create(type, nullptr, &handle_);
        if (status != CVAL_STATUS_OK) {
            handle_ = nullptr;
            detail::fail(status);
        }
    }

    [[nodiscard]] static schema enumeration(cval_type_t base_type) {
        cval_schema_t *handle = nullptr;
        detail::check(cval_schema_create_enum(base_type, nullptr, &handle));
        return schema(handle);
    }

    template <typename Callable>
    [[nodiscard]] static schema custom(Callable &&callable) {
        schema result_schema(CVAL_SCHEMA_CUSTOM);
        result_schema.add_custom(std::forward<Callable>(callable));
        return result_schema;
    }

    schema(const schema &) = delete;
    schema &operator=(const schema &) = delete;

    schema(schema &&other) noexcept : handle_(other.handle_) { other.handle_ = nullptr; }

    schema &operator=(schema &&other) noexcept {
        if (this != &other) {
            cval_schema_destroy(handle_);
            handle_ = other.handle_;
            other.handle_ = nullptr;
        }
        return *this;
    }

    ~schema() { cval_schema_destroy(handle_); }

    [[nodiscard]] cval_schema_t *native() noexcept { return handle_; }
    [[nodiscard]] const cval_schema_t *native() const noexcept { return handle_; }

    [[nodiscard]] bool finalized() const noexcept { return cval_schema_is_finalized(handle_); }
    [[nodiscard]] cval_schema_type_t type() const noexcept {
        return cval_schema_get_type(handle_);
    }
    [[nodiscard]] cval_type_t expected_type() const noexcept {
        return cval_schema_expected_type(handle_);
    }

    schema &set_name(std::string_view name) {
        const std::string copy(name);
        detail::check(cval_schema_set_name(handle_, copy.c_str()));
        return *this;
    }
    schema &set_description(std::string_view description) {
        const std::string copy(description);
        detail::check(cval_schema_set_description(handle_, copy.c_str()));
        return *this;
    }
    schema &set_user_tag(std::uint64_t tag) {
        detail::check(cval_schema_set_user_tag(handle_, tag));
        return *this;
    }
    [[nodiscard]] std::string_view name() const noexcept { return cval_schema_name(handle_); }
    [[nodiscard]] std::string_view description() const noexcept {
        return cval_schema_description(handle_);
    }
    [[nodiscard]] std::uint64_t user_tag() const noexcept {
        return cval_schema_user_tag(handle_);
    }

    /* String builders. */
    schema &string_min_length(std::size_t value) {
        detail::check(cval_schema_string_min_length(handle_, value));
        return *this;
    }
    schema &string_max_length(std::size_t value) {
        detail::check(cval_schema_string_max_length(handle_, value));
        return *this;
    }
    schema &string_length(std::size_t value) {
        detail::check(cval_schema_string_length(handle_, value));
        return *this;
    }
    schema &string_equals(std::string_view value) {
        detail::check(cval_schema_string_equals(handle_, value.data(), value.size()));
        return *this;
    }
    schema &string_equals_ignore_case(std::string_view value) {
        detail::check(cval_schema_string_equals_ignore_case(handle_, value.data(), value.size()));
        return *this;
    }
    schema &string_starts_with(std::string_view value) {
        detail::check(cval_schema_string_starts_with(handle_, value.data(), value.size()));
        return *this;
    }
    schema &string_ends_with(std::string_view value) {
        detail::check(cval_schema_string_ends_with(handle_, value.data(), value.size()));
        return *this;
    }
    schema &string_contains(std::string_view value) {
        detail::check(cval_schema_string_contains(handle_, value.data(), value.size()));
        return *this;
    }
    schema &string_format(cval_format_t format) {
        detail::check(cval_schema_string_format(handle_, format));
        return *this;
    }

    /* Signed integer builders. */
    schema &int_min(std::int64_t value) {
        detail::check(cval_schema_int_min(handle_, value));
        return *this;
    }
    schema &int_max(std::int64_t value) {
        detail::check(cval_schema_int_max(handle_, value));
        return *this;
    }
    schema &int_exclusive_min(std::int64_t value) {
        detail::check(cval_schema_int_exclusive_min(handle_, value));
        return *this;
    }
    schema &int_exclusive_max(std::int64_t value) {
        detail::check(cval_schema_int_exclusive_max(handle_, value));
        return *this;
    }
    schema &int_range(std::int64_t minimum, std::int64_t maximum) {
        detail::check(cval_schema_int_range(handle_, minimum, maximum));
        return *this;
    }
    schema &int_equals(std::int64_t value) {
        detail::check(cval_schema_int_equals(handle_, value));
        return *this;
    }
    schema &int_not_equals(std::int64_t value) {
        detail::check(cval_schema_int_not_equals(handle_, value));
        return *this;
    }
    schema &int_positive() {
        detail::check(cval_schema_int_positive(handle_));
        return *this;
    }
    schema &int_negative() {
        detail::check(cval_schema_int_negative(handle_));
        return *this;
    }
    schema &int_non_zero() {
        detail::check(cval_schema_int_non_zero(handle_));
        return *this;
    }
    schema &int_multiple_of(std::uint64_t divisor) {
        detail::check(cval_schema_int_multiple_of(handle_, divisor));
        return *this;
    }

    /* Unsigned integer builders. */
    schema &uint_min(std::uint64_t value) {
        detail::check(cval_schema_uint_min(handle_, value));
        return *this;
    }
    schema &uint_max(std::uint64_t value) {
        detail::check(cval_schema_uint_max(handle_, value));
        return *this;
    }
    schema &uint_exclusive_min(std::uint64_t value) {
        detail::check(cval_schema_uint_exclusive_min(handle_, value));
        return *this;
    }
    schema &uint_exclusive_max(std::uint64_t value) {
        detail::check(cval_schema_uint_exclusive_max(handle_, value));
        return *this;
    }
    schema &uint_range(std::uint64_t minimum, std::uint64_t maximum) {
        detail::check(cval_schema_uint_range(handle_, minimum, maximum));
        return *this;
    }
    schema &uint_equals(std::uint64_t value) {
        detail::check(cval_schema_uint_equals(handle_, value));
        return *this;
    }
    schema &uint_not_equals(std::uint64_t value) {
        detail::check(cval_schema_uint_not_equals(handle_, value));
        return *this;
    }
    schema &uint_positive() {
        detail::check(cval_schema_uint_positive(handle_));
        return *this;
    }
    schema &uint_non_zero() {
        detail::check(cval_schema_uint_non_zero(handle_));
        return *this;
    }
    schema &uint_multiple_of(std::uint64_t divisor) {
        detail::check(cval_schema_uint_multiple_of(handle_, divisor));
        return *this;
    }

    /* Floating-point builders. */
    schema &float_min(double value) {
        detail::check(cval_schema_float_min(handle_, value));
        return *this;
    }
    schema &float_max(double value) {
        detail::check(cval_schema_float_max(handle_, value));
        return *this;
    }
    schema &float_exclusive_min(double value) {
        detail::check(cval_schema_float_exclusive_min(handle_, value));
        return *this;
    }
    schema &float_exclusive_max(double value) {
        detail::check(cval_schema_float_exclusive_max(handle_, value));
        return *this;
    }
    schema &float_range(double minimum, double maximum) {
        detail::check(cval_schema_float_range(handle_, minimum, maximum));
        return *this;
    }
    schema &float_equals(double expected, double tolerance) {
        detail::check(cval_schema_float_equals(handle_, expected, tolerance));
        return *this;
    }
    schema &float_positive() {
        detail::check(cval_schema_float_positive(handle_));
        return *this;
    }
    schema &float_negative() {
        detail::check(cval_schema_float_negative(handle_));
        return *this;
    }
    schema &float_non_zero() {
        detail::check(cval_schema_float_non_zero(handle_));
        return *this;
    }
    schema &float_finite(bool enabled = true) {
        detail::check(cval_schema_float_finite(handle_, enabled));
        return *this;
    }
    schema &float_allow_nan(bool allow = true) {
        detail::check(cval_schema_float_allow_nan(handle_, allow));
        return *this;
    }

    /* Boolean and enum builders. */
    schema &boolean_equals(bool expected) {
        detail::check(cval_schema_boolean_equals(handle_, expected));
        return *this;
    }
    schema &enum_add_string(std::string_view value) {
        detail::check(cval_schema_enum_add_string(handle_, value.data(), value.size()));
        return *this;
    }
    schema &enum_add_int(std::int64_t value) {
        detail::check(cval_schema_enum_add_int(handle_, value));
        return *this;
    }
    schema &enum_add_uint(std::uint64_t value) {
        detail::check(cval_schema_enum_add_uint(handle_, value));
        return *this;
    }

    /* Array builders. */
    schema &array_min_items(std::size_t value) {
        detail::check(cval_schema_array_min_items(handle_, value));
        return *this;
    }
    schema &array_max_items(std::size_t value) {
        detail::check(cval_schema_array_max_items(handle_, value));
        return *this;
    }
    schema &array_length(std::size_t value) {
        detail::check(cval_schema_array_length(handle_, value));
        return *this;
    }
    schema &array_set_items(const schema &child) {
        detail::check(cval_schema_array_set_items(handle_, child.native()));
        return *this;
    }
    schema &array_unique(bool enabled = true) {
        detail::check(cval_schema_array_unique(handle_, enabled));
        return *this;
    }

    /* Object builders. */
    schema &object_add_field(const char *field_name, const schema &field_schema,
                             bool required = false, const cval_value_t *default_value = nullptr) {
        detail::check(
            cval_schema_object_add_field(handle_, field_name, field_schema.native(), required,
                                         default_value));
        return *this;
    }
    schema &object_min_fields(std::size_t value) {
        detail::check(cval_schema_object_min_fields(handle_, value));
        return *this;
    }
    schema &object_max_fields(std::size_t value) {
        detail::check(cval_schema_object_max_fields(handle_, value));
        return *this;
    }
    schema &object_field_count(std::size_t value) {
        detail::check(cval_schema_object_field_count(handle_, value));
        return *this;
    }
    schema &object_unknown_fields(cval_unknown_field_policy_t policy) {
        detail::check(cval_schema_object_unknown_fields(handle_, policy));
        return *this;
    }
    schema &object_duplicate_fields(cval_duplicate_field_policy_t policy) {
        detail::check(cval_schema_object_duplicate_fields(handle_, policy));
        return *this;
    }

    /* Logical builders. */
    schema &all_of_add(const schema &branch) {
        detail::check(cval_schema_all_of_add(handle_, branch.native()));
        return *this;
    }
    schema &any_of_add(const schema &branch) {
        detail::check(cval_schema_any_of_add(handle_, branch.native()));
        return *this;
    }
    schema &not_set(const schema &inner) {
        detail::check(cval_schema_not_set(handle_, inner.native()));
        return *this;
    }
    schema &conditional_set_if(const schema &condition) {
        detail::check(cval_schema_conditional_set_if(handle_, condition.native()));
        return *this;
    }
    schema &conditional_set_then(const schema &branch) {
        detail::check(cval_schema_conditional_set_then(handle_, branch.native()));
        return *this;
    }
    schema &conditional_set_else(const schema &branch) {
        detail::check(cval_schema_conditional_set_else(handle_, branch.native()));
        return *this;
    }

    /* Custom callable adapter. The callable is copied or moved into the schema. */
    template <typename Callable>
    schema &add_custom(Callable &&callable) {
        using function_type =
            std::function<cval_status_t(const cval_value_t &, const cval_validation_context_t &,
                                        cval_error_t &)>;
        static_assert(std::is_invocable_r_v<cval_status_t, Callable &, const cval_value_t &,
                                            const cval_validation_context_t &, cval_error_t &>,
                      "custom validator must be callable as "
                      "cval_status_t(const cval_value_t&, const cval_validation_context_t&, "
                      "cval_error_t&)");
        auto *function = new function_type(std::forward<Callable>(callable));
        cval_status_t status =
            cval_schema_add_custom_validator(handle_, &schema::custom_trampoline, function,
                                             &schema::custom_destroy);
        if (status != CVAL_STATUS_OK) {
            delete function;
            detail::fail(status);
        }
        return *this;
    }

    schema &finalize() {
        detail::check(cval_schema_finalize(handle_));
        return *this;
    }

    /* Non-throwing validation. */
    [[nodiscard]] result validate(const cval_value_t &value,
                                  const cval_validation_options_t *options = nullptr) const
        noexcept {
        result outcome;
        (void) cval_validate(handle_, &value, options, outcome.native());
        return outcome;
    }

    /* Throws validation_error when validation fails or aborts. */
    [[nodiscard]] result validate_or_throw(
        const cval_value_t &value, const cval_validation_options_t *options = nullptr) const {
        result outcome = validate(value, options);
        if (!outcome.valid()) {
#if CVAL_CPP_HAS_EXCEPTIONS
            throw validation_error(std::move(outcome));
#else
            std::abort();
#endif
        }
        return outcome;
    }

private:
    explicit schema(cval_schema_t *handle) noexcept : handle_(handle) {}

    static cval_status_t custom_trampoline(const cval_value_t *value,
                                           const cval_validation_context_t *context,
                                           cval_error_t *error) noexcept {
        using function_type =
            std::function<cval_status_t(const cval_value_t &, const cval_validation_context_t &,
                                        cval_error_t &)>;
#if CVAL_CPP_HAS_EXCEPTIONS
        try {
#endif
            auto *function = static_cast<function_type *>(context->user_data);
            return (*function)(*value, *context, *error);
#if CVAL_CPP_HAS_EXCEPTIONS
        } catch (...) {
            return CVAL_STATUS_INTERNAL;
        }
#endif
    }

    static void custom_destroy(void *user_data) {
        delete static_cast<std::function<cval_status_t(
            const cval_value_t &, const cval_validation_context_t &, cval_error_t &)> *>(user_data);
    }

    cval_schema_t *handle_ = nullptr;
};

} /* namespace cval */

#endif /* CVAL_CPP_HPP */
