cmake_minimum_required(VERSION 3.22.1)
project(flycad LANGUAGES C CXX)

set(LIBREDWG_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/prebuilt/${ANDROID_ABI}")

add_library(flycad SHARED flycad_jni.cpp)

target_include_directories(flycad PRIVATE
    "${LIBREDWG_PREFIX}/include"
)

add_library(redwg STATIC IMPORTED)
set_target_properties(redwg PROPERTIES
    IMPORTED_LOCATION "${LIBREDWG_PREFIX}/lib/libredwg.a"
)

find_library(log-lib log)

target_link_options(flycad PRIVATE -Wl,--gc-sections)

target_link_libraries(flycad
    redwg
    ${log-lib}
    m
)
