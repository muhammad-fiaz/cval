# CVAL Architecture

CVAL is a single-language C23 core with an optional header-only C++20 wrapper.
The core has no runtime dependencies beyond the C standard library and does
not allocate unless the caller supplies a schema that needs dynamic storage or
validation produces more than one error.

## Layers

```
include/cval/        Public, ABI-stable C headers (only cval_/CVAL_ names)
include/cval/cval.hpp  Optional header-only C++20 wrapper (added later)
src/core/            Status, value model, errors, results, validation dispatcher
src/schema/          Opaque schema object, builders, finalization, refcounting
src/validators/      String, numeric, array, and object validation passes
src/formats/         Byte-oriented built-in format profiles
src/memory/          Default allocator and allocator validation
src/internal/        Private headers shared by the C implementation
tests/               Dependency-free C and C++ test executables
examples/            C and C++ usage examples
benchmarks/          Small reproducible micro-benchmarks
docs/                Architecture, API references, and guides
```

## Ownership model

- **Values are borrowed.** `cval_value_t` is a small tagged union. Strings,
  arrays, and object fields point at caller-owned memory and are never copied
  or freed by the library. Validation never mutates a value or its storage.
- **Schemas are owned references.** `cval_schema_t` is opaque and reference
  counted. Builders that attach a child schema retain it; the caller keeps its
  own reference and must release it separately. Finalization freezes the
  reachable graph and recursively finalizes children.
- **Results are caller-owned.** `cval_result_t` stores its first error inline
  and grows a dynamically allocated array only when more errors are collected.
  The array is retained across `cval_result_reset()` so repeated validation can
  reuse capacity. Results never own the strings referenced by their errors.
- **Errors are flat values.** `cval_error_t` contains fixed-size inline text
  buffers and scalar metadata. It can be copied by value and has no destructor.
- **Allocators are explicit.** A `cval_allocator_t` is a pair of function
  pointers plus `user_data`, copied by value into schemas and results. Every
  allocation is paired with a free of the same size and alignment.

## Validation pipeline

1. `cval_validate()` resets the result, normalizes options, and rejects NULL
   arguments, malformed options, unfinalized schemas, and malformed values
   before running any validator.
2. The dispatcher checks the expected type, then runs the node's validation
   logic. `ANY_OF`, `NOT`, and the condition of `CONDITIONAL` evaluate using
   private one-error results and traversal-state copies so trial failures do
   not leak into the caller's result. `ALL_OF` and the selected `CONDITIONAL`
   branch validate directly into the caller's result and consume its error
   budget. Every branch evaluation increments depth and remains subject to
   `max_depth`.
3. Collection validators push path segments and recurse with an incremented
   depth. Object fields are validated in schema declaration order so error
   output is deterministic. Duplicate and unknown fields are handled before
   declared fields according to the configured policies.
4. Each emitted error is offered to the result. `FIRST` mode and the
   `max_errors` limit stop collection without turning a completed validation
   into an operational failure. Allocation failure while growing error storage
   is propagated as `CVAL_STATUS_OUT_OF_MEMORY`.
5. Validation returns `CVAL_STATUS_OK` whenever it completes, regardless of
   whether the value is valid. Invalidity is reported by the result. Custom
   validator callbacks may abort the run by returning any status other than
   `CVAL_STATUS_OK` or `CVAL_STATUS_VALIDATION_FAILED`.

## Finalization

Finalization is the boundary between a mutable builder and an immutable
validation schema. It validates the definition (required children, non-empty
enums, consistent constraints, satisfiable defaults), finalizes children,
and marks the whole reachable graph as frozen. Builder functions reject
mutation of a finalized schema with `CVAL_STATUS_INVALID_STATE`. Cycle
prevention walks the child graph from every prospective child to the parent
before attaching, so direct and indirect cycles are rejected while shared DAG
nodes remain allowed.

## Concurrency

After finalization a schema is read-only. Metadata accessors and validation
may run concurrently as long as each thread uses its own result. Reference
count updates use compiler intrinsics or atomic builtins when available and a
plain fallback otherwise; callers must still synchronize building, finalizing,
and destroying shared schemas. Custom validator callbacks are responsible for
synchronizing their own `user_data`.

## ABI and portability

- Public identifiers use the `cval_` prefix and macros use `CVAL_`.
- Enumerations are append-only; status and error codes are never renumbered.
- Structures passed across the ABI carry a `struct_size` or documented layout.
- MSVC C mode lacks several C23 conveniences, so the implementation avoids
  `nullptr`, `constexpr`, and C atomics, and uses compiler intrinsics for
  reference counting.
- `CVAL_NODISCARD` expands to `[[nodiscard]]` only where the compiler supports
  it in the active language mode.
