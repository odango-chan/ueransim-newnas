cmake_minimum_required(VERSION 3.17)
project(ueransim_newnas_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT DEFINED UERANSIM_SOURCE_DIR)
    message(FATAL_ERROR "Pass -DUERANSIM_SOURCE_DIR=<pristine UERANSIM v3.3.0 checkout>")
endif()

if(NOT EXISTS "${UERANSIM_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "UERANSIM_SOURCE_DIR does not contain the upstream CMakeLists.txt")
endif()

add_subdirectory("${UERANSIM_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/ueransim")

add_executable(newnas-codec-test unit/newnas_codec_test.cpp)
target_include_directories(newnas-codec-test PRIVATE "${UERANSIM_SOURCE_DIR}/src")
target_link_libraries(newnas-codec-test PRIVATE common-lib)

enable_testing()
add_test(NAME newnas-codec-test COMMAND newnas-codec-test)
