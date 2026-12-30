cmake_minimum_required(VERSION 3.21)
project(opaque C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Builds chgen from this repository. A real project can use an installed one.
add_subdirectory(../.. chgen EXCLUDE_FROM_ALL)

add_library(opaque STATIC src/main/arena.c)
chgen_headers(opaque)
