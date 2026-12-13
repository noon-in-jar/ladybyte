cmake_minimum_required(VERSION 3.24)

set(prefix "${consumer_work}/prefix")
set(consumer_build "${consumer_work}/build")
set(configuration)
set(ctest_configuration)
set(configure_options)
if(generator_platform)
    list(APPEND configure_options -A "${generator_platform}")
endif()
if(generator_toolset)
    list(APPEND configure_options -T "${generator_toolset}")
endif()
if(config)
    list(APPEND configuration --config "${config}")
    list(APPEND ctest_configuration -C "${config}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" --install "${root_build}" --prefix "${prefix}"
    ${configuration} COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" -S "${consumer_source}" -B "${consumer_build}"
    -G "${generator}" ${configure_options} "-DCMAKE_CXX_COMPILER=${compiler}"
    "-DCMAKE_BUILD_TYPE=${config}" "-DCMAKE_OSX_ARCHITECTURES=${osx_architectures}"
    "-Dladybyte_DIR=${prefix}/${package_path}" "-Dsanitizers=${sanitizers}"
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" --build "${consumer_build}" ${configuration}
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" -E env
    "--modify" "PATH=path_list_prepend:${prefix}/${install_bindir}"
    "${ctest}" --test-dir "${consumer_build}" ${ctest_configuration} --output-on-failure
    COMMAND_ERROR_IS_FATAL ANY)
