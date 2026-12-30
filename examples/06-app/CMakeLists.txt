cmake_minimum_required(VERSION 3.21)
project(app C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Builds chgen from this repository. A real project can use an installed one.
add_subdirectory(../.. chgen EXCLUDE_FROM_ALL)

add_executable(app
        src/main/counter.c
        src/main/main.c)
chgen_headers(app)
