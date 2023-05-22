#ifndef CVAL_INTERNAL_VALUE_H
#define CVAL_INTERNAL_VALUE_H

#include <cval/status.h>
#include <cval/types.h>

#include <stddef.h>

/* Checks that a value tree has a valid representation (not schema validity). */
cval_status_t cval__value_check_structure(const cval_value_t *value, size_t depth);

/* Internal depth-limited deep equality used by the engine as well. */
bool cval__value_equals(const cval_value_t *lhs, const cval_value_t *rhs, size_t depth);

#endif /* CVAL_INTERNAL_VALUE_H */
