cmake_minimum_required(VERSION 3.21)
project(basic C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Builds chgen from this repository. A real project can use an installed one.
add_subdirectory(../.. chgen EXCLUDE_FROM_ALL)

add_library(basic STATIC src/main/vec.c)
chgen_headers(basic)

# A user of the library. It only needs the public headers, so older C is fine.
add_executable(app app.c)
set_target_properties(app PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
target_link_libraries(app PRIVATE basic)
