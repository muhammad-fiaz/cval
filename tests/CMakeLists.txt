function(cval_add_test name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE cval::cval)
    cval_apply_build_options(${name})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

cval_add_test(test_version unit/test_version.c)
cval_add_test(test_headers_c portability/test_headers.c)

if(CVAL_ENABLE_CPP)
    cval_add_test(test_headers_cpp portability/test_headers_cpp.cpp)
endif()
