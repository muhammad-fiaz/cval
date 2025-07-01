cmake_minimum_required(VERSION 3.21)

project(
    cval
    VERSION 1.0.0
    DESCRIPTION "Lightweight C23 validation library with a stable C ABI"
    HOMEPAGE_URL "https://github.com/muhammad-fiaz/cval"
    LANGUAGES C
)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------

option(CVAL_BUILD_SHARED "Build the CVAL shared library" ON)
option(CVAL_BUILD_STATIC "Build the CVAL static library" ON)
option(CVAL_BUILD_TESTS "Build the CVAL test suite" ${PROJECT_IS_TOP_LEVEL})
option(CVAL_BUILD_EXAMPLES "Build the CVAL examples" OFF)
option(CVAL_BUILD_BENCHMARKS "Build the CVAL benchmarks" OFF)
option(CVAL_ENABLE_CPP "Enable C++ examples and tests for the optional wrapper" ON)
option(CVAL_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(CVAL_ENABLE_SANITIZERS "Enable address and undefined-behavior sanitizers" OFF)
option(CVAL_ENABLE_COVERAGE "Enable coverage instrumentation" OFF)

if(NOT CVAL_BUILD_SHARED AND NOT CVAL_BUILD_STATIC)
    message(FATAL_ERROR "At least one of CVAL_BUILD_SHARED or CVAL_BUILD_STATIC must be ON")
endif()

if(CVAL_ENABLE_CPP)
    enable_language(CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    if(MSVC)
        # cval_apply_build_options adds /EHsc per target. Remove CMake's
        # default so the no-exceptions test can disable unwinding cleanly.
        string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    endif()
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# Keep runtime artifacts together so Windows tests can load cval.dll without
# modifying the caller's PATH.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# ---------------------------------------------------------------------------
# Build configuration helpers
# ---------------------------------------------------------------------------

function(cval_apply_build_options target)
    set(cval_no_exceptions FALSE)
    if(ARGC GREATER 1 AND "${ARGV1}" STREQUAL "NO_EXCEPTIONS")
        set(cval_no_exceptions TRUE)
    endif()
    if(MSVC)
        if(cval_no_exceptions)
            target_compile_options(${target} PRIVATE
                $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /EHs-c->
            )
        else()
            target_compile_options(${target} PRIVATE
                $<$<COMPILE_LANGUAGE:C>:/W4>
                $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /EHsc>
            )
        endif()
    else()
        target_compile_options(${target} PRIVATE
            $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wstrict-prototypes -Wmissing-prototypes>
            $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow>
        )
        if(cval_no_exceptions)
            target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>)
        endif()
    endif()

    if(CVAL_WARNINGS_AS_ERRORS)
        if(MSVC)
            target_compile_options(${target} PRIVATE /WX)
        else()
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()

    if(CVAL_ENABLE_SANITIZERS)
        if(MSVC)
            target_compile_options(${target} PRIVATE /fsanitize=address)
            target_link_options(${target} PRIVATE /fsanitize=address)
        else()
            target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${target} PRIVATE -fsanitize=address,undefined)
        endif()
    endif()

    if(CVAL_ENABLE_COVERAGE)
        if(MSVC)
            message(WARNING "CVAL_ENABLE_COVERAGE is not supported with MSVC by this build")
        else()
            target_compile_options(${target} PRIVATE --coverage -O0 -g)
            target_link_options(${target} PRIVATE --coverage)
        endif()
    endif()
endfunction()

# ---------------------------------------------------------------------------
# Library targets
# ---------------------------------------------------------------------------

set(CVAL_SOURCES
    src/core/error.c
    src/core/result.c
    src/core/status.c
    src/core/types.c
    src/core/validate.c
    src/core/version.c
    src/formats/format.c
    src/memory/allocator.c
    src/schema/schema.c
    src/validators/array.c
    src/validators/number.c
    src/validators/object.c
    src/validators/string.c
)

set(CVAL_PUBLIC_HEADERS
    include/cval/allocator.h
    include/cval/config.h
    include/cval/cval.h
    include/cval/error.h
    include/cval/export.h
    include/cval/format.h
    include/cval/result.h
    include/cval/schema.h
    include/cval/status.h
    include/cval/types.h
    include/cval/validator.h
    include/cval/version.h
)

function(cval_configure_library target)
    target_include_directories(${target} PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
    target_include_directories(${target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    set_target_properties(${target} PROPERTIES
        C_STANDARD 23
        C_STANDARD_REQUIRED YES
        C_EXTENSIONS NO
        POSITION_INDEPENDENT_CODE YES
    )
    cval_apply_build_options(${target})
endfunction()

set(CVAL_INSTALL_TARGETS "")

if(CVAL_BUILD_SHARED)
    add_library(cval SHARED ${CVAL_SOURCES})
    add_library(cval::cval ALIAS cval)
    cval_configure_library(cval)
    target_compile_definitions(cval PRIVATE CVAL_BUILDING_LIBRARY)
    set_target_properties(cval PROPERTIES
        OUTPUT_NAME cval
        EXPORT_NAME cval
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
        C_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN YES
        WINDOWS_EXPORT_ALL_SYMBOLS NO
    )
    list(APPEND CVAL_INSTALL_TARGETS cval)
endif()

if(CVAL_BUILD_STATIC)
    add_library(cval_static STATIC ${CVAL_SOURCES})
    add_library(cval::cval_static ALIAS cval_static)
    cval_configure_library(cval_static)
    target_compile_definitions(cval_static PUBLIC CVAL_STATIC_DEFINE)
    if(CVAL_BUILD_SHARED)
        set_target_properties(cval_static PROPERTIES
            OUTPUT_NAME cval_static
            EXPORT_NAME cval_static
        )
    else()
        add_library(cval::cval ALIAS cval_static)
        set_target_properties(cval_static PROPERTIES
            OUTPUT_NAME cval
            EXPORT_NAME cval
        )
    endif()
    list(APPEND CVAL_INSTALL_TARGETS cval_static)
endif()

# ---------------------------------------------------------------------------
# Tests, examples, and benchmarks
# ---------------------------------------------------------------------------

if(CVAL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(CVAL_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(CVAL_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

# ---------------------------------------------------------------------------
# Installation and CMake package configuration
# ---------------------------------------------------------------------------

install(TARGETS ${CVAL_INSTALL_TARGETS}
    EXPORT cvalTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY include/cval DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT cvalTargets
    FILE cvalTargets.cmake
    NAMESPACE cval::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cval
)

configure_package_config_file(
    cmake/cvalConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/cvalConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cval
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/cvalConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/cvalConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/cvalConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cval
)

# Keep the public header list visible in IDEs and package tooling.
if(TARGET cval_static)
    target_sources(cval_static PRIVATE ${CVAL_PUBLIC_HEADERS})
endif()
if(TARGET cval)
    target_sources(cval PRIVATE ${CVAL_PUBLIC_HEADERS})
endif()
