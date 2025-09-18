# Schema Composition Guide

CVAL schemas can combine other schemas with `ALL_OF`, `ANY_OF`, `NOT`, and
`CONDITIONAL`. Composition is useful for expressing alternatives, exclusions,
and rules that depend on another constraint without duplicating primitives.

Child schemas may be attached while still mutable, and builders retain every
attached child. Builders reject direct and indirect cycles, and finalizing a
parent recursively finalizes every reachable child and freezes the whole graph.
Composition nodes require their children before finalization.

## ALL_OF

`ALL_OF` validates every branch in declaration order against the same value.
A failure in any branch makes the value invalid, and the failing branch's
errors are recorded normally.

```c
cval_schema_t *all = NULL;
cval_schema_create(CVAL_SCHEMA_ALL_OF, NULL, &all);
cval_schema_all_of_add(all, has_min_length);
cval_schema_all_of_add(all, matches_prefix);
cval_schema_finalize(all);
```

Use `ALL_OF` when you have separately built schemas that must all hold. A
single primitive schema can already express multiple constraints, so `ALL_OF`
is mainly for reuse across independently constructed schemas.

Branch order is preserved, so error order is deterministic. If you need one
error for the whole group instead of per-branch errors, use `ANY_OF` or a
custom validator.

## ANY_OF

`ANY_OF` succeeds when at least one branch succeeds. Each branch is tested in
isolation: errors from failing branches are discarded. If every branch fails,
one `CVAL_ERROR_ANY_OF` error is recorded with the constraint
`any_of=<branch count>`.

```c
cval_schema_t *contact = NULL;
cval_schema_create(CVAL_SCHEMA_ANY_OF, NULL, &contact);
cval_schema_any_of_add(contact, email_schema);
cval_schema_any_of_add(contact, phone_schema);
cval_schema_finalize(contact);
```

The first matching branch stops evaluation, so put the most common or cheapest
branch first. Because branch errors are suppressed, `ANY_OF` is a poor fit when
callers need to know why each alternative failed. Prefer explicit primitive
checks or a custom validator in that case.

## NOT

`NOT` succeeds only when its inner schema fails. If the inner schema matches,
one `CVAL_ERROR_NOT_MATCHED` error is recorded with the constraint `not`.

```c
cval_schema_t *forbidden = NULL;
cval_schema_create(CVAL_SCHEMA_NOT, NULL, &forbidden);
cval_schema_not_set(forbidden, reserved_name_schema);
cval_schema_finalize(forbidden);
```

Use `NOT` for exclusions such as reserved words, forbidden combinations, or
values that must not satisfy a reusable schema.

## CONDITIONAL

`CONDITIONAL` evaluates a condition schema in isolation, then validates the
value against `then` when the condition matches or `else` otherwise. The
selected branch validates normally, so its errors appear in the caller's
result. `then` is required at finalization; `else` is optional, and when it is
absent a false condition simply succeeds.

```c
cval_schema_t *conditional = NULL;
cval_schema_create(CVAL_SCHEMA_CONDITIONAL, NULL, &conditional);
cval_schema_conditional_set_if(conditional, is_admin);
cval_schema_conditional_set_then(conditional, requires_mfa);
cval_schema_conditional_set_else(conditional, allows_password_only);
cval_schema_finalize(conditional);
```

Conditions are full schemas, not predicates. A condition that matches means
"the condition schema considered this value valid". Conditions can therefore
be reused across rules, but they must be finalized before the conditional is
finalized.

## Custom validators

Custom validators are the escape hatch for rules that composition cannot
express, especially rules that need several constraints or external state.

```c
typedef struct limits {
    int64_t minimum;
    int64_t maximum;
} limits_t;

static cval_status_t validate_limits(const cval_value_t *value,
                                     const cval_validation_context_t *context,
                                     cval_error_t *error) {
    const limits_t *limits = (const limits_t *) context->user_data;
    if (value->type != CVAL_TYPE_INT) {
        cval_error_set_message(error, "expected an integer");
        return CVAL_STATUS_VALIDATION_FAILED;
    }
    if (value->as.integer < limits->minimum || value->as.integer > limits->maximum) {
        cval_error_set_message(error, "value is outside the allowed range");
        cval_error_set_constraint(error, "limits");
        return CVAL_STATUS_VALIDATION_FAILED;
    }
    return CVAL_STATUS_OK;
}
```

Register the callback with `cval_schema_add_custom_validator`. The callback
receives a borrowed value, a context with `root`, `parent`, `path`, and
`depth`, and a pre-populated error. Return `CVAL_STATUS_OK` for a valid value,
`CVAL_STATUS_VALIDATION_FAILED` for an invalid value, and any other status to
abort validation operationally.

Ownership rules:

- `user_data` is borrowed during callbacks and owned by the schema when a
  `destroy_fn` is supplied. `destroy_fn` runs when the owning schema is
  destroyed.
- Do not retain the value, context, or error after the callback returns.
- Custom validators on logical schemas run only after the logical branches
  produce no errors.

The C++ wrapper adapts callables with the same contract; see
[cpp-api.md](../cpp-api.md#custom-callables).

## Composition and error limits

`FIRST` mode and `max_errors` apply to the caller's result across branches.
`ANY_OF`, `NOT`, and condition evaluation use private result copies, so
branch-level errors never consume the caller's error budget. A single
`ANY_OF` failure consumes one error slot.

Depth accounting increments for every branch, including private test
evaluations. Deeply nested composition is therefore still subject to
`max_depth`.

## Choosing a construct

| Need | Use |
| --- | --- |
| Every reusable constraint must hold | `ALL_OF` |
| At least one alternative must hold | `ANY_OF` |
| A reusable schema must not match | `NOT` |
| Rule depends on another schema matching | `CONDITIONAL` |
| Rule needs loops, state, or custom messages | custom validator |
| Rule is a simple bound, format, or enum | primitive schema |
