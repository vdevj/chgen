cmake_minimum_required(VERSION 3.21)

# An app and a library it uses can each have a copy of chgen. The first one is used for both.
if(TARGET chgen)
    return()
endif()

project(chgen C)

# tree-sitter is C11, and its warnings aren't ours to fix.
add_library(chgen_tree_sitter OBJECT
        vendor/tree-sitter/src/lib.c
        vendor/tree-sitter-c/src/parser.c)
set_target_properties(chgen_tree_sitter PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
target_include_directories(chgen_tree_sitter
        PUBLIC vendor/tree-sitter/include
        PRIVATE vendor/tree-sitter/src)
target_compile_options(chgen_tree_sitter PRIVATE -w)

add_executable(chgen
        src/main/buf.c
        src/main/check.c
        src/main/config.c
        src/main/cycles.c
        src/main/decl.c
        src/main/files.c
        src/main/gen.c
        src/main/lex.c
        src/main/main.c
        src/main/mem.c
        src/main/problems.c
        src/main/render.c
        src/main/scan.c)
set_target_properties(chgen PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(chgen PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
target_link_libraries(chgen PRIVATE chgen_tree_sitter)

# Runs in every build, but only changes the file for a new version.
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_target(chgen_version
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/src/version.sh
                ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h
        BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h
        COMMENT "Checking the chgen version"
        VERBATIM)
add_dependencies(chgen chgen_version)
target_include_directories(chgen PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

# Defines chgen_headers() for projects that add this one with add_subdirectory().
include(cmake/chgen-config.cmake)

install(TARGETS chgen RUNTIME DESTINATION bin)
install(FILES cmake/chgen-config.cmake DESTINATION lib/cmake/chgen)
