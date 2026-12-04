add_library(cgmb_core STATIC
    src/HandPose.cpp
    src/GloveSelection.cpp
    src/GloveSource.cpp
)
target_include_directories(cgmb_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(cgmb_core PUBLIC ContactGloveSDKv2::ContactGloveSDKv2)
if(MSVC)
    target_compile_options(cgmb_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(cgmb_core PRIVATE -Wall -Wextra -Wpedantic)
endif()
