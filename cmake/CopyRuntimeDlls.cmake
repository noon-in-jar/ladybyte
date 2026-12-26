cmake_minimum_required(VERSION 4.0...4.5)
set(CMAKE_GET_RUNTIME_DEPENDENCIES_PLATFORM windows+pe)
set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL dumpbin)
set(CMAKE_GET_RUNTIME_DEPENDENCIES_COMMAND "${dumpbin}")
file(GET_RUNTIME_DEPENDENCIES EXECUTABLES "${exe}"
    DIRECTORIES ${dirs}
    PRE_EXCLUDE_REGEXES "^(api|ext)-ms-"
    POST_EXCLUDE_REGEXES "[/\\\\][Ss][Yy][Ss][Tt][Ee][Mm]32[/\\\\]" "[/\\\\][Ss][Yy][Ss][Ww][Oo][Ww]64[/\\\\]"
    RESOLVED_DEPENDENCIES_VAR dlls)

# Only stage SDK files. On rebuild Windows may resolve the previous copy first.
get_filename_component(output "${exe}" DIRECTORY)
foreach(dll IN LISTS dlls)
    get_filename_component(name "${dll}" NAME)
    foreach(dir IN LISTS dirs)
        if(EXISTS "${dir}/${name}")
            file(COPY_FILE "${dir}/${name}" "${output}/${name}" ONLY_IF_DIFFERENT)
            if(staging)
                file(MAKE_DIRECTORY "${staging}")
                file(COPY_FILE "${dir}/${name}" "${staging}/${name}" ONLY_IF_DIFFERENT)
            endif()
            break()
        endif()
    endforeach()
endforeach()
