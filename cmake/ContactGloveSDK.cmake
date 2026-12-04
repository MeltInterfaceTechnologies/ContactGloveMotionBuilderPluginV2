# Provides the imported target ContactGloveSDKv2::ContactGloveSDKv2 as a static library.
#
# By default the SDK is built from the external/ContactGloveSDKv2Cpp submodule with
# CONTACTGLOVE_BUILD_STATIC=ON and installed into the build tree. Set
# CGMB_SDK_FROM_SOURCE=OFF to use an already installed static SDK instead
# (ContactGloveSDKv2_DIR or CMAKE_PREFIX_PATH).

# The SDK is installed as Release and Debug only; keep optimized plugin builds on the
# Release CRT instead of falling back to the Debug library. Must precede find_package so the
# imported targets pick up the mapping.
set(CMAKE_MAP_IMPORTED_CONFIG_RELWITHDEBINFO RelWithDebInfo Release)
set(CMAKE_MAP_IMPORTED_CONFIG_MINSIZEREL MinSizeRel Release)

option(CGMB_SDK_FROM_SOURCE
    "Build the static ContactGloveSDKv2 from CGMB_SDK_SOURCE_DIR at configure time" ON)
set(CGMB_SDK_SOURCE_DIR "${PROJECT_SOURCE_DIR}/external/ContactGloveSDKv2Cpp"
    CACHE PATH "ContactGloveSDKv2 C++ source tree")

function(_cgmb_run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE _result)
    if(NOT _result EQUAL 0)
        list(JOIN ARGN " " _command)
        message(FATAL_ERROR "ContactGloveSDKv2 build step failed (${_result}): ${_command}")
    endif()
endfunction()

if(CGMB_SDK_FROM_SOURCE)
    if(NOT EXISTS "${CGMB_SDK_SOURCE_DIR}/CMakeLists.txt")
        message(FATAL_ERROR
            "ContactGloveSDKv2 sources not found in ${CGMB_SDK_SOURCE_DIR}. "
            "Run 'git submodule update --init' or set CGMB_SDK_FROM_SOURCE=OFF.")
    endif()

    set(_sdk_build "${CMAKE_BINARY_DIR}/sdk/b")
    set(_sdk_install "${CMAKE_BINARY_DIR}/sdk/i")

    set(_sdk_configure
        "${CMAKE_COMMAND}" -S "${CGMB_SDK_SOURCE_DIR}" -B "${_sdk_build}"
        -G "${CMAKE_GENERATOR}"
        -DCONTACTGLOVE_BUILD_STATIC=ON
        "-DCMAKE_INSTALL_PREFIX=${_sdk_install}")
    if(CMAKE_GENERATOR_PLATFORM)
        list(APPEND _sdk_configure -A "${CMAKE_GENERATOR_PLATFORM}")
    endif()
    if(CMAKE_GENERATOR_TOOLSET)
        list(APPEND _sdk_configure -T "${CMAKE_GENERATOR_TOOLSET}")
    endif()
    foreach(_var CMAKE_C_COMPILER CMAKE_CXX_COMPILER CMAKE_MAKE_PROGRAM CMAKE_OSX_ARCHITECTURES)
        if(${_var})
            list(APPEND _sdk_configure "-D${_var}=${${_var}}")
        endif()
    endforeach()

    get_property(_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(_multi_config)
        set(_sdk_configs Release Debug)
    else()
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            set(_sdk_configs Debug)
        else()
            set(_sdk_configs Release)
        endif()
        list(APPEND _sdk_configure "-DCMAKE_BUILD_TYPE=${_sdk_configs}")
    endif()

    message(STATUS "Building static ContactGloveSDKv2 from ${CGMB_SDK_SOURCE_DIR}")
    _cgmb_run(${_sdk_configure})
    foreach(_config IN LISTS _sdk_configs)
        _cgmb_run("${CMAKE_COMMAND}" --build "${_sdk_build}" --config ${_config} --parallel)
        _cgmb_run("${CMAKE_COMMAND}" --install "${_sdk_build}" --config ${_config})
    endforeach()

    find_package(ContactGloveSDKv2 CONFIG REQUIRED PATHS "${_sdk_install}" NO_DEFAULT_PATH)
else()
    find_package(ContactGloveSDKv2 CONFIG REQUIRED)
endif()

get_target_property(_sdk_type ContactGloveSDKv2::ContactGloveSDKv2 TYPE)
if(NOT _sdk_type STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR
        "ContactGloveSDKv2 must be built with CONTACTGLOVE_BUILD_STATIC=ON (found ${_sdk_type}).")
endif()

