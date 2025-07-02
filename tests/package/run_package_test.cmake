# Installs the built CVAL package into a staging prefix, configures a small
# consumer with find_package(cval), builds it, and runs it.
#
# Required variables:
#   CVAL_SOURCE_DIR          CVAL source tree
#   CVAL_BINARY_DIR          CVAL build tree containing the install rules
#   CVAL_STAGE_DIR           Fresh install prefix
#   CVAL_CONSUMER_BUILD_DIR  Fresh consumer build directory
#   CVAL_GENERATOR           Generator used by the parent build
#   CVAL_CONFIG              Configuration name (may be empty for single-config)

foreach(required CVAL_SOURCE_DIR CVAL_BINARY_DIR CVAL_STAGE_DIR CVAL_CONSUMER_BUILD_DIR
        CVAL_GENERATOR)
    if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
        message(FATAL_ERROR "package test: ${required} is required")
    endif()
endforeach()

function(run_checked description)
    execute_process(
        COMMAND ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR
            "package test: ${description} failed (${result})\n"
            "stdout:\n${output}\n"
            "stderr:\n${error}")
    endif()
    set(last_output "${output}" PARENT_SCOPE)
endfunction()

file(REMOVE_RECURSE "${CVAL_STAGE_DIR}" "${CVAL_CONSUMER_BUILD_DIR}")

set(install_command
    "${CMAKE_COMMAND}" --install "${CVAL_BINARY_DIR}" --prefix "${CVAL_STAGE_DIR}")
if(DEFINED CVAL_CONFIG AND NOT "${CVAL_CONFIG}" STREQUAL "")
    list(APPEND install_command --config "${CVAL_CONFIG}")
endif()
run_checked("install" ${install_command})

set(config_file "${CVAL_STAGE_DIR}/lib/cmake/cval/cvalConfig.cmake")
if(NOT EXISTS "${config_file}")
    message(FATAL_ERROR "package test: missing installed package config at ${config_file}")
endif()
if(NOT EXISTS "${CVAL_STAGE_DIR}/include/cval/cval.h")
    message(FATAL_ERROR "package test: missing installed public headers")
endif()

set(configure_command
    "${CMAKE_COMMAND}"
    -S "${CVAL_SOURCE_DIR}/tests/package"
    -B "${CVAL_CONSUMER_BUILD_DIR}"
    -G "${CVAL_GENERATOR}"
    "-DCMAKE_PREFIX_PATH=${CVAL_STAGE_DIR}")
run_checked("consumer configure" ${configure_command})

set(build_command "${CMAKE_COMMAND}" --build "${CVAL_CONSUMER_BUILD_DIR}")
if(DEFINED CVAL_CONFIG AND NOT "${CVAL_CONFIG}" STREQUAL "")
    list(APPEND build_command --config "${CVAL_CONFIG}")
endif()
run_checked("consumer build" ${build_command})

file(GLOB_RECURSE consumer_executables
    "${CVAL_CONSUMER_BUILD_DIR}/cval_package_consumer"
    "${CVAL_CONSUMER_BUILD_DIR}/cval_package_consumer.exe")
list(LENGTH consumer_executables executable_count)
if(executable_count EQUAL 0)
    message(FATAL_ERROR "package test: consumer executable was not produced")
endif()
list(GET consumer_executables 0 consumer_executable)

if(WIN32)
    set(path_separator ";")
else()
    set(path_separator ":")
endif()
set(ENV{PATH} "${CVAL_STAGE_DIR}/bin${path_separator}$ENV{PATH}")
set(ENV{LD_LIBRARY_PATH} "${CVAL_STAGE_DIR}/lib${path_separator}$ENV{LD_LIBRARY_PATH}")
set(ENV{DYLD_LIBRARY_PATH} "${CVAL_STAGE_DIR}/lib${path_separator}$ENV{DYLD_LIBRARY_PATH}")

execute_process(
    COMMAND "${consumer_executable}"
    RESULT_VARIABLE run_result
    OUTPUT_VARIABLE run_output
    ERROR_VARIABLE run_error
)
if(NOT run_result EQUAL 0)
    message(FATAL_ERROR
        "package test: consumer run failed (${run_result})\n"
        "stdout:\n${run_output}\n"
        "stderr:\n${run_error}")
endif()
if(NOT run_output MATCHES "package consumer: valid")
    message(FATAL_ERROR "package test: unexpected consumer output:\n${run_output}")
endif()

message(STATUS "package test: installed package consumed successfully")
