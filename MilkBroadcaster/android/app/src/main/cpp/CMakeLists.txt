cmake_minimum_required(VERSION 3.22)
project(milkprobe C CXX)

# Отдельная .so: projectM под LGPL-2.1.
set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ENABLE_PLAYLIST OFF CACHE BOOL "" FORCE)
set(ENABLE_SDL_UI OFF CACHE BOOL "" FORCE)
set(ENABLE_SYSTEM_PROJECTM_EVAL OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../../extern/projectM projectM)

add_library(milkprobe SHARED milk_jni.cpp)
target_compile_features(milkprobe PRIVATE cxx_std_17)
target_compile_options(milkprobe PRIVATE -Wall -Wextra)
target_link_libraries(milkprobe PRIVATE libprojectM::projectM log)
