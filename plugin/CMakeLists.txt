if(NOT WIN32)
    message(FATAL_ERROR "The MotionBuilder plugin can only be built on Windows (set CGMB_BUILD_PLUGIN=OFF).")
endif()

set(CGMB_MOBU_SDK_DIR "" CACHE PATH
    "OpenRealitySDK directory, e.g. C:/Program Files/Autodesk/MotionBuilder 2025/OpenRealitySDK")
if(NOT EXISTS "${CGMB_MOBU_SDK_DIR}/include/fbsdk/fbsdk.h")
    message(FATAL_ERROR
        "OpenRealitySDK not found. Set CGMB_MOBU_SDK_DIR to the OpenRealitySDK folder of the "
        "target MotionBuilder, or configure with -DCGMB_BUILD_PLUGIN=OFF.")
endif()
find_library(CGMB_FBSDK_LIBRARY fbsdk PATHS "${CGMB_MOBU_SDK_DIR}/lib/x64" NO_DEFAULT_PATH REQUIRED)

# fbsdk declares its API in the ORSDK<PRODUCT_VERSION> namespace, so the version must match
# the fbsdk.lib being linked.
set(CGMB_MOBU_VERSION "" CACHE STRING "MotionBuilder major version (read from OpenRealitySDK when empty)")
if(NOT CGMB_MOBU_VERSION)
    if(EXISTS "${CGMB_MOBU_SDK_DIR}/PRODUCT_VERSION.json")
        file(READ "${CGMB_MOBU_SDK_DIR}/PRODUCT_VERSION.json" _cgmb_product_version)
        string(JSON CGMB_MOBU_VERSION GET "${_cgmb_product_version}" "Major")
    elseif(CGMB_MOBU_SDK_DIR MATCHES "MotionBuilder ([0-9][0-9][0-9][0-9])")
        set(CGMB_MOBU_VERSION "${CMAKE_MATCH_1}")
    else()
        message(FATAL_ERROR "Could not determine the MotionBuilder version; set CGMB_MOBU_VERSION.")
    endif()
endif()
message(STATUS "Building the MotionBuilder ${CGMB_MOBU_VERSION} plugin")

set(CGMB_RESOURCE_DIR_NAME ContactGloveMotionBuilderV2)
configure_file(version.rc.in "${CMAKE_CURRENT_BINARY_DIR}/version.rc" @ONLY)

add_library(ContactGloveMotionBuilderV2 MODULE
    ContactGlovePlugin.cpp
    ContactGloveDevice.cpp
    ContactGloveDevice.h
    ContactGloveLayout.cpp
    ContactGloveLayout.h
    "${CMAKE_CURRENT_BINARY_DIR}/version.rc"
)
target_include_directories(ContactGloveMotionBuilderV2 PRIVATE "${CGMB_MOBU_SDK_DIR}/include")
target_link_libraries(ContactGloveMotionBuilderV2 PRIVATE cgmb_core "${CGMB_FBSDK_LIBRARY}")
# Same language level as the OpenRealitySDK samples.
target_compile_features(ContactGloveMotionBuilderV2 PRIVATE cxx_std_20)
target_compile_definitions(ContactGloveMotionBuilderV2 PRIVATE
    PRODUCT_VERSION=${CGMB_MOBU_VERSION}
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
    CGMB_RESOURCE_DIR_NAME="${CGMB_RESOURCE_DIR_NAME}"
)

# Layout of <MotionBuilder>/bin/x64/plugins.
install(TARGETS ContactGloveMotionBuilderV2 LIBRARY DESTINATION .)
install(FILES
    resources/ContactGloveIcon.png
    DESTINATION ${CGMB_RESOURCE_DIR_NAME})
install(FILES
    "${CGMB_SDK_SOURCE_DIR}/LICENSE.md"
    "${CGMB_SDK_SOURCE_DIR}/NOTICE.md"
    "${CGMB_SDK_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
    DESTINATION ${CGMB_RESOURCE_DIR_NAME}/licenses/ContactGloveSDKv2)
install(FILES
    "${PROJECT_SOURCE_DIR}/LICENSE.md"
    "${PROJECT_SOURCE_DIR}/NOTICE.md"
    "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
    DESTINATION ${CGMB_RESOURCE_DIR_NAME}/licenses)
