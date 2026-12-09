cmake_minimum_required(VERSION 3.20)
project(ScriptHttpTest LANGUAGES CXX)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_executable(script_http script_http.cpp ../CelestiaComponent/ScriptHttpRequest.cpp)
target_compile_features(script_http PRIVATE cxx_std_20)
target_compile_definitions(script_http PRIVATE NOMINMAX SCRIPT_HTTP_TEST_API)
target_include_directories(script_http PRIVATE . ../CelestiaComponent ../../Celestia/src)
target_link_libraries(script_http PRIVATE winhttp shlwapi)

enable_testing()
add_executable(resource_paths resource_paths.cpp)
target_compile_features(resource_paths PRIVATE cxx_std_20)
target_compile_definitions(resource_paths PRIVATE NOMINMAX)
target_include_directories(resource_paths PRIVATE ../CelestiaAppComponent)
add_test(NAME resource_paths COMMAND resource_paths)

add_test(NAME script_http COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/script_http.py" $<TARGET_FILE:script_http>)
