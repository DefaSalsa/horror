cmake_minimum_required(VERSION 3.18)
project(horror C CXX)
include(FetchContent)
FetchContent_Declare(raylib URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz)
FetchContent_GetProperties(raylib)
if(NOT raylib_POPULATED)
  FetchContent_Populate(raylib)
endif()
set(RL ${raylib_SOURCE_DIR}/src)
# external/dirent.h adalah shim Windows; di Android pakai dirent.h bawaan sistem
file(WRITE ${RL}/external/dirent.h "#include <dirent.h>\n")
set(GLUE ${ANDROID_NDK}/sources/android/native_app_glue)

add_library(main SHARED game.cpp
  ${RL}/rcore.c ${RL}/rshapes.c ${RL}/rtextures.c ${RL}/rtext.c
  ${RL}/rmodels.c ${RL}/raudio.c ${RL}/utils.c
  ${GLUE}/android_native_app_glue.c)
target_compile_definitions(main PRIVATE PLATFORM_ANDROID GRAPHICS_API_OPENGL_ES2 _GNU_SOURCE)
target_include_directories(main PRIVATE ${RL} ${GLUE})
target_compile_options(main PRIVATE -O2 -ffunction-sections -fPIC)
target_link_options(main PRIVATE -u ANativeActivity_onCreate)
target_link_libraries(main log android EGL GLESv2 OpenSLES m dl)
