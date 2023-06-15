function(cval_add_example name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE cval::cval)
    cval_apply_build_options(${name})
endfunction()

cval_add_example(cval_example_basic c/basic_validation.c)
