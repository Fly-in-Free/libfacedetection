# CMakeLists for libfacedetectcnn
cmake_minimum_required(VERSION 3.5.0)
project(facedetection)

option(ENABLE_OPENMP "use openmp" ON)
option(ENABLE_INT8 "use int8" ON)
option(ENABLE_AVX2 "use avx2" OFF)
option(ENABLE_AVX512 "use avx512" OFF)
option(ENABLE_NEON "whether use neon, if use arm please set it on" ON)
option(DEMO "build the demo" OFF)

add_definitions("-O3")

if (BUILD_SHARED_LIBS)
    add_definitions(-DBUILD_SHARED_LIBS)
    if (CMAKE_COMPILER_IS_GNUCXX AND NOT MINGW)
        # Just setting CMAKE_POSITION_INDEPENDENT_CODE should be enough to set
        # -fPIC for GCC but sometimes it still doesn't get set, so make sure it
        # does.
        add_definitions("-fPIC")
    endif()
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()

SET(fdt_base_dir   ${PROJECT_SOURCE_DIR})

# pwd: libfacedetection/mobile/OpenHarmony/facedetection/entry/src/main/cpp
# src: libfacedetection/src
SET(fdt_src_dir    ${fdt_base_dir}/../../../../../../../src/)
SET(fdt_inc_dir    ${fdt_base_dir}/../../../../../../../src/)

FILE(GLOB_RECURSE fdt_source_files ${fdt_src_dir}/*.cpp)
FILE(GLOB_RECURSE napi_source_files ${fdt_base_dir}/napi_init.cpp)

LIST(SORT         fdt_source_files)

SET(INSTALLHEADER_FILES ${fdt_inc_dir}/facedetectcnn.h)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(ENABLE_OPENMP)
    message("using openmp")
    add_definitions(-D_OPENMP)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${OpenMP_CXX_FLAGS}")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${OpenMP_EXE_LINKER_FLAGS}")
endif()

if(ENABLE_INT8)
	message("using int8")
	add_definitions(-D_ENABLE_INT8)
endif()

IF(CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
        OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    message("use -O3 to speedup")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3")
ENDIF()

if(ENABLE_AVX512)
    add_definitions(-D_ENABLE_AVX512)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mavx512bw")
endif()

if(ENABLE_AVX2)
    add_definitions(-D_ENABLE_AVX2)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mavx2 -mfma")
endif()

if(ENABLE_NEON)
    message("Using NEON")
    add_definitions(-D_ENABLE_NEON)
endif()

INCLUDE_DIRECTORIES(${fdt_inc_dir})
INCLUDE_DIRECTORIES(${fdt_base_dir})

INCLUDE_DIRECTORIES(${fdt_base_dir}/libopencv/include/opencv4)
LINK_DIRECTORIES(${fdt_base_dir}/libopencv/lib)

# Create a static library (.a)
# add_library(entry STATIC ${fdt_source_files} ${napi_source_files})

# Create a shared library (.so)
add_library(entry SHARED ${fdt_source_files} ${napi_source_files})

target_link_libraries(
    # libfacedetection
    entry
    # OpenCV
    libopencv_core.a
    libopencv_imgproc.a
    # NAPI
    libpixelmap_ndk.z.so
    libace_napi.z.so
    libhilog_ndk.z.so
)