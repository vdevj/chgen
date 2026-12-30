# Runs chgen as part of a CMake build. See "Use it with CMake" in the README.

# Where chgen comes from: the chgen target if this is chgen's own source, or an installed one.
if(NOT TARGET chgen)
    find_program(CHGEN_PROGRAM chgen HINTS "${CMAKE_CURRENT_LIST_DIR}/../../../bin")
    if(NOT CHGEN_PROGRAM)
        message(FATAL_ERROR "chgen was not found. Set CHGEN_PROGRAM to its path.")
    endif()
endif()

# chgen_headers(<target>...)
#
# Runs chgen in the current source folder before the targets are compiled, and adds the
# generated headers to their include path. Call it once per folder, with every target that
# has .c files in chgen's source_dir. The targets must be compiled as C23.
function(chgen_headers first)
    set(source_dir "src/main")
    set(gen_dir "gen")
    set(public_dir "public")
    set(package_dir "package")
    set(private_dir "private")
    set(macros_header "chgen_macros.h")
    set(no_public "")
    # A glob, so that CMake also notices when the file is added or removed.
    file(GLOB config CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/chgen.toml")
    if(config)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${config}")
        file(STRINGS "${config}" lines REGEX "^[ \t]*([a-z]+_dir|macros_header)[ \t]*=")
        foreach(line IN LISTS lines)
            if(line MATCHES "^[ \t]*([a-z]+_dir|macros_header)[ \t]*=[ \t]*\"([^\"]*)\"")
                set(${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
            endif()
        endforeach()
        file(STRINGS "${config}" no_public REGEX "^[ \t]*allow_public[ \t]*=[ \t]*false")
    endif()
    set(dirs "${package_dir}" "${private_dir}")
    if(NOT no_public)
        list(APPEND dirs "${public_dir}")
    endif()
    set(gen "${CMAKE_CURRENT_SOURCE_DIR}/${gen_dir}")

    # Ninja has to know which headers can change, to rebuild what uses them.
    set(headers "${gen}/${macros_header}")
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS
        RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/${source_dir}"
        "${CMAKE_CURRENT_SOURCE_DIR}/${source_dir}/*.c")
    foreach(source IN LISTS sources)
        string(REGEX REPLACE "c$" "h" header "${source}")
        foreach(dir IN LISTS dirs)
            list(APPEND headers "${gen}/${dir}/${header}")
        endforeach()
    endforeach()

    if(TARGET chgen)
        set(command chgen)
    else()
        set(command "${CHGEN_PROGRAM}")
    endif()
    # This runs on every build. chgen is fast, and only writes headers that changed.
    add_custom_target(${first}_headers
        COMMAND ${command}
        BYPRODUCTS ${headers}
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Checking generated headers"
        VERBATIM)
    foreach(target IN LISTS first ARGN)
        add_dependencies(${target} ${first}_headers)
        target_include_directories(${target} PUBLIC "$<BUILD_INTERFACE:${gen}>")
    endforeach()
endfunction()
