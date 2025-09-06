function(cval_add_test name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE cval::cval)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    cval_apply_build_options(${name})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

cval_add_test(test_version unit/test_version.c)
cval_add_test(test_headers_c portability/test_headers.c)
cval_add_test(test_types unit/test_types.c)
cval_add_test(test_allocator unit/test_allocator.c)
cval_add_test(test_error unit/test_error.c)
cval_add_test(test_result unit/test_result.c)
cval_add_test(test_allocator_failures unit/test_allocator_failures.c)
cval_add_test(test_schema unit/test_schema.c)
cval_add_test(test_string unit/test_string.c)
cval_add_test(test_number unit/test_number.c)
cval_add_test(test_scalar unit/test_scalar.c)
cval_add_test(test_logical unit/test_logical.c)
cval_add_test(test_array unit/test_array.c)
cval_add_test(test_object unit/test_object.c)
cval_add_test(test_formats unit/test_formats.c)
cval_add_test(test_formats_extended unit/test_formats_extended.c)
cval_add_test(test_limits unit/test_limits.c)
cval_add_test(test_memory unit/test_memory.c)
cval_add_test(test_regressions unit/test_regressions.c)
cval_add_test(test_property unit/test_property.c)

if(CVAL_ENABLE_CPP)
    cval_add_test(test_headers_cpp portability/test_headers_cpp.cpp)
    cval_add_test(test_cpp_wrapper cpp/test_cpp_wrapper.cpp)
    cval_add_test(test_concurrency cpp/test_concurrency.cpp)
    cval_add_test(test_cpp23 cpp/test_cpp23.cpp)
    set_target_properties(test_cpp23 PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO
    )
    add_executable(test_cpp_noexcept cpp/test_cpp_noexcept.cpp)
    target_link_libraries(test_cpp_noexcept PRIVATE cval::cval)
    target_include_directories(test_cpp_noexcept PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    cval_apply_build_options(test_cpp_noexcept NO_EXCEPTIONS)
    add_test(NAME test_cpp_noexcept COMMAND test_cpp_noexcept)
endif()

# Installs into a staging prefix and builds a find_package() consumer.
add_test(NAME test_package_install
    COMMAND ${CMAKE_COMMAND}
        "-DCVAL_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DCVAL_BINARY_DIR=${CMAKE_BINARY_DIR}"
        "-DCVAL_STAGE_DIR=${CMAKE_CURRENT_BINARY_DIR}/package-stage"
        "-DCVAL_CONSUMER_BUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}/package-consumer"
        "-DCVAL_GENERATOR=${CMAKE_GENERATOR}"
        "-DCVAL_CONFIG=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/package/run_package_test.cmake"
)
set_tests_properties(test_package_install PROPERTIES TIMEOUT 300)
