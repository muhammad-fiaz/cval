function(cval_add_benchmark name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE cval::cval)
    cval_apply_build_options(${name})
endfunction()

cval_add_benchmark(cval_bench_validation bench_validation.c)
