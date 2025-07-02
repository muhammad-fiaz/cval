cmake_minimum_required(VERSION 3.21)

project(cval_package_consumer LANGUAGES C)

find_package(cval 1.0 REQUIRED)

add_executable(cval_package_consumer main.c)
target_link_libraries(cval_package_consumer PRIVATE cval::cval)
