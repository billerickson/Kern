cmake_minimum_required(VERSION 3.16)
project(kern_u1_host_fixture C)
include(../../../crypto/sources.cmake)
add_executable(u1_fixture fixture.c ../u1.c ${LAB_CRYPTO_SOURCES})
target_include_directories(u1_fixture PRIVATE ${LAB_CRYPTO_INCLUDES})
target_compile_features(u1_fixture PRIVATE c_std_11)
target_compile_options(u1_fixture PRIVATE -Wall -Wextra -Werror -Wvla)

# The independent check is mandatory here. Refuse a different node snapshot.
enable_language(CXX)
if(NOT IS_ABSOLUTE "${NODE_SRC}")
    message(FATAL_ERROR "Set NODE_SRC to the pinned bitcoin-dev src directory")
endif()
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/node.sha256" hashes)
foreach(line IN LISTS hashes)
    string(SUBSTRING "${line}" 0 64 pinned)
    string(SUBSTRING "${line}" 66 -1 path)
    file(SHA256 "${NODE_SRC}/${path}" actual)
    if(NOT actual STREQUAL pinned)
        message(FATAL_ERROR "Wrong node file: ${path}")
    endif()
endforeach()
add_executable(u1_node node.cpp
    "${NODE_SRC}/crypto/shrincs.cpp"
    "${NODE_SRC}/crypto/sha256.cpp")
target_include_directories(u1_node PRIVATE "${NODE_SRC}")
target_compile_definitions(u1_node PRIVATE DISABLE_OPTIMIZED_SHA256)
target_compile_features(u1_node PRIVATE cxx_std_20)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
if(NOT IS_ABSOLUTE "${R1}")
    message(FATAL_ERROR "Set R1 to the pinned impl/shrincs.py")
endif()
enable_testing()
add_test(NAME u1_cross_check COMMAND ${Python3_EXECUTABLE} -BS
    "${CMAKE_CURRENT_SOURCE_DIR}/check.py"
    $<TARGET_FILE:u1_fixture> "${R1}" $<TARGET_FILE:u1_node> "${CMAKE_C_COMPILER}")
