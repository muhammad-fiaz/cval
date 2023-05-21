#ifndef CVAL_EXPORT_H
#define CVAL_EXPORT_H

/*
 * CVAL_API controls symbol visibility for shared libraries and import/export
 * declarations on Windows.
 *
 * Consumers of a static CVAL library must define CVAL_STATIC_DEFINE. The
 * exported CMake target cval::cval_static provides this definition
 * automatically.
 */
#if defined(CVAL_STATIC_DEFINE)
#    define CVAL_API
#elif defined(_WIN32) || defined(__CYGWIN__)
#    if defined(CVAL_BUILDING_LIBRARY)
#        define CVAL_API __declspec(dllexport)
#    else
#        define CVAL_API __declspec(dllimport)
#    endif
#elif defined(__GNUC__) || defined(__clang__)
#    define CVAL_API __attribute__((visibility("default")))
#else
#    define CVAL_API
#endif

/* Portable source-level annotations. They do not affect the ABI. */
#if defined(__cplusplus) && __cplusplus >= 201703L
#    define CVAL_NODISCARD [[nodiscard]]
#elif !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L && \
    !defined(_MSC_VER)
#    define CVAL_NODISCARD [[nodiscard]]
#elif defined(__GNUC__) || defined(__clang__)
#    define CVAL_NODISCARD __attribute__((warn_unused_result))
#else
/* MSVC C does not accept standard attributes after __declspec(dllimport). */
#    define CVAL_NODISCARD
#endif

#if defined(__cplusplus) && __cplusplus >= 201402L
#    define CVAL_DEPRECATED [[deprecated]]
#elif !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
#    define CVAL_DEPRECATED [[deprecated]]
#elif defined(_MSC_VER)
#    define CVAL_DEPRECATED __declspec(deprecated)
#elif defined(__GNUC__) || defined(__clang__)
#    define CVAL_DEPRECATED __attribute__((deprecated))
#else
#    define CVAL_DEPRECATED
#endif

#endif /* CVAL_EXPORT_H */
