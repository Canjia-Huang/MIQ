cmake_minimum_required(VERSION 3.30)
project(MIQ LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

if(NOT TARGET Geolio::geolio)
    set(GEOLIO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../geolio" CACHE PATH "Geolio source tree")
    set(GEOLIO_ENABLE_COMISO ON)
    set(LIBIGL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../libigl" CACHE PATH "libigl source tree")
    add_subdirectory(cmake/geolio)
endif()

if(NOT TARGET Geolio::MIQ)
    message(FATAL_ERROR "MIQ requires Geolio built with GEOLIO_ENABLE_COMISO=ON")
endif()

add_executable(MIQ src/main.cpp)
if(MSVC)
    target_compile_options(MIQ PRIVATE /utf-8)
endif()
target_link_libraries(MIQ PRIVATE Geolio::geolio)

include(CTest)
if(BUILD_TESTING)
    add_test(NAME help COMMAND MIQ --help)
    add_test(NAME invalid_scale COMMAND MIQ --in-mesh "${CMAKE_CURRENT_SOURCE_DIR}/data/fandisk.geogram" -s 0)
    set_tests_properties(invalid_scale PROPERTIES WILL_FAIL TRUE)
    add_test(NAME parameterization COMMAND "${CMAKE_COMMAND}"
        "-DCLI=$<TARGET_FILE:MIQ>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke.cmake")
endif()
