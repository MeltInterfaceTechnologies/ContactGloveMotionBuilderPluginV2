add_executable(cgmb_core_tests core_tests.cpp)
target_link_libraries(cgmb_core_tests PRIVATE cgmb_core)
add_test(NAME cgmb_core_tests COMMAND cgmb_core_tests)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME cgmb_probe_integration
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_probe.py
                $<TARGET_FILE:cgmb_probe>)
    set_tests_properties(cgmb_probe_integration PROPERTIES TIMEOUT 60)
endif()
