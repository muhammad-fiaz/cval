function(cval_add_example name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE cval::cval)
    cval_apply_build_options(${name})
endfunction()

cval_add_example(cval_example_basic c/basic_validation.c)
cval_add_example(cval_example_object c/object_schema.c)
cval_add_example(cval_example_custom c/custom_validator.c)

if(CVAL_ENABLE_CPP)
    cval_add_example(cval_example_cpp cpp/person_example.cpp)
endif()
