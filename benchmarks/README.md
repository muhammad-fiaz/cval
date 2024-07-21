# CVAL Benchmarks

The benchmarks are small, dependency-free programs that measure relative
validation cost on one machine. They use `clock()` and a fixed iteration count,
so treat the numbers as a rough comparison rather than a rigorous performance
claim.

## Running

```sh
cmake --preset dev-release
cmake --build --preset dev-release
build/dev-release/bin/cval_bench_validation
```

`CVAL_BUILD_BENCHMARKS` is enabled by the `dev-release` preset and disabled by
the debug preset. Benchmarks link against the same `cval::cval` target as
consumers, so they exercise the public ABI rather than internal helpers.

## Current cases

| Benchmark | What it measures |
| --- | --- |
| string format (email) | `cval_schema_string_format` with a bounded email profile |
| object (3 fields, valid) | object field dispatch, string bounds, integer range, array items |
| object (2 errors collected) | error construction and result storage for invalid input |
| array (8 unique strings) | per-item validation plus uniqueness comparison |
| custom validator (even int) | callback dispatch overhead |

The `sink` printed at the end prevents the compiler from discarding the
validation results. Timings vary with compiler, optimization level, CPU, and
system load; rerun before drawing conclusions.
