cmake_minimum_required(VERSION 3.22)
project(DSEngine LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
if(NOT EMSCRIPTEN)
  find_package(Threads REQUIRED)
endif()

if(ANDROID)
  # Android memuat engine sebagai library .so oleh SDLActivity, jadi SDL dibuat shared
  set(CMAKE_POSITION_INDEPENDENT_CODE ON)
  set(SDL_SHARED ON CACHE BOOL "" FORCE)
  set(SDL_STATIC OFF CACHE BOOL "" FORCE)
else()
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
endif()
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.2.10)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.91.9-docking)
FetchContent_MakeAvailable(SDL3 imgui)

add_library(imgui_lib STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp)
target_include_directories(imgui_lib PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui_lib PUBLIC SDL3::SDL3)

# Inti engine (tanpa SDL/ImGui) dipisah agar bisa di-test
set(DS_CORE_SOURCES src/core/log.cpp src/core/scene.cpp src/core/script.cpp src/core/physics.cpp src/core/image.cpp src/core/obj.cpp src/core/assets.cpp src/core/render.cpp src/core/sim.cpp src/core/touch.cpp src/core/keys.cpp src/core/terrain.cpp src/core/ui.cpp src/core/save.cpp src/core/fonts.cpp src/core/fx.cpp src/core/audio3d.cpp src/core/skeleton.cpp)
set(DS_SOURCES src/main.cpp ${DS_CORE_SOURCES})

if(ANDROID)
  add_library(DSEngine SHARED ${DS_SOURCES})
else()
  add_executable(DSEngine ${DS_SOURCES})
endif()
target_link_libraries(DSEngine PRIVATE imgui_lib)
if(NOT EMSCRIPTEN)
  target_link_libraries(DSEngine PRIVATE Threads::Threads)
endif()

# Package ID aplikasi engine (untuk app bundle macOS / Android nanti)
set(DS_ENGINE_PACKAGE "id.dstech.dsengine" CACHE STRING "Package ID engine")
target_compile_definitions(DSEngine PRIVATE "DS_ENGINE_PACKAGE=\"${DS_ENGINE_PACKAGE}\"")

# Renderer bawaan: vulkan | opengl | direct3d12 | metal | software (bisa diganti saat jalan: --gfx=opengl)
# Desktop dan Android (lewat -Pgfx di Gradle); iOS/Web memakai renderer bawaan SDL.
set(DS_DEFAULT_GFX "" CACHE STRING "Renderer bawaan")
if(DS_DEFAULT_GFX)
  target_compile_definitions(DSEngine PRIVATE "DS_DEFAULT_GFX=\"${DS_DEFAULT_GFX}\"")
endif()

# Pembungkus per platform untuk target aplikasi (editor DSEngine dan DSPlayer): Web = .html + Assets terbundel, iOS = app bundle (tanpa tanda tangan).
set(DS_APP_ID "${DS_ENGINE_PACKAGE}" CACHE STRING "Bundle identifier (iOS)")
set(DS_APP_NAME "DS Engine" CACHE STRING "Nama aplikasi (iOS)")
set(DS_APP_VERSION "0.1.0" CACHE STRING "Versi aplikasi (iOS)")
function(ds_configure_app tgt bundle_suffix)
  if(EMSCRIPTEN)
    set_target_properties(${tgt} PROPERTIES SUFFIX ".html")
    target_link_options(${tgt} PRIVATE -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sMAX_WEBGL_VERSION=2 -sNO_EXIT_RUNTIME=1)
    # Bundel folder Assets (dan project.dsproj bila ada) ke filesystem virtual supaya sprite/mesh/suara ikut terbawa
    if(EXISTS "${CMAKE_SOURCE_DIR}/Assets")
      target_link_options(${tgt} PRIVATE "--preload-file" "${CMAKE_SOURCE_DIR}/Assets@/Assets")
    endif()
    if(bundle_suffix STREQUAL ".player" AND EXISTS "${CMAKE_SOURCE_DIR}/project.dsproj")
      target_link_options(${tgt} PRIVATE "--preload-file" "${CMAKE_SOURCE_DIR}/project.dsproj@/project.dsproj")
    endif()
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set_target_properties(${tgt} PROPERTIES
      MACOSX_BUNDLE TRUE
      MACOSX_BUNDLE_GUI_IDENTIFIER "${DS_APP_ID}${bundle_suffix}"
      MACOSX_BUNDLE_BUNDLE_NAME "${DS_APP_NAME}"
      MACOSX_BUNDLE_BUNDLE_VERSION "${DS_APP_VERSION}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${DS_APP_VERSION}"
      XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2")
    # Aset (dan project.dsproj) ikut masuk ke app bundle
    if(EXISTS "${CMAKE_SOURCE_DIR}/Assets")
      file(GLOB_RECURSE ASSETS "${CMAKE_SOURCE_DIR}/Assets/*")
      set(IDX "${CMAKE_BINARY_DIR}/Assets_index.txt")
      set(LST "")
      foreach(f ${ASSETS})
        file(RELATIVE_PATH r "${CMAKE_SOURCE_DIR}/Assets" "${f}")
        string(APPEND LST "${r}\n")
      endforeach()
      file(WRITE "${IDX}" "${LST}")
      set_source_files_properties("${IDX}" PROPERTIES MACOSX_PACKAGE_LOCATION "Assets")
      target_sources(${tgt} PRIVATE ${ASSETS} "${IDX}")
      foreach(f ${ASSETS})
        file(RELATIVE_PATH rel "${CMAKE_SOURCE_DIR}" "${f}")
        get_filename_component(d "${rel}" DIRECTORY)
        set_source_files_properties("${f}" PROPERTIES MACOSX_PACKAGE_LOCATION "${d}")
      endforeach()
    endif()
    if(bundle_suffix STREQUAL ".player" AND EXISTS "${CMAKE_SOURCE_DIR}/project.dsproj")
      set_source_files_properties("${CMAKE_SOURCE_DIR}/project.dsproj" PROPERTIES MACOSX_PACKAGE_LOCATION ".")
      target_sources(${tgt} PRIVATE "${CMAKE_SOURCE_DIR}/project.dsproj")
    endif()
  endif()
endfunction()
ds_configure_app(DSEngine "")

# Desktop: salin Assets di samping binary supaya hasil build bisa dijalankan mandiri
if(NOT ANDROID AND NOT EMSCRIPTEN AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND EXISTS "${CMAKE_SOURCE_DIR}/Assets")
  add_custom_command(TARGET DSEngine POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/Assets" "$<TARGET_FILE_DIR:DSEngine>/Assets")
endif()

# DSPlayer: runtime tanpa editor (hanya SDL3 + inti engine), untuk desktop. Membaca project.dsproj + Assets di samping program.
option(DS_BUILD_PLAYER "Bangun DSPlayer (runtime tanpa editor)" ON)
if(DS_BUILD_PLAYER)
  if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    add_executable(DSPlayer src/player.cpp src/ttf_text.cpp src/mobile_assets.cpp ${DS_CORE_SOURCES})
  elseif(EMSCRIPTEN)
    add_executable(DSPlayer src/player.cpp src/ttf_text.cpp ${DS_CORE_SOURCES})
  elseif(ANDROID)
    # Android: DSPlayer jadi library .so yang dimuat DSActivity (lihat android/app/build.gradle: -PmainLib). Aset + project.dsproj dibaca dari APK
    # lalu disalin ke penyimpanan app oleh src/mobile_assets.cpp.
    add_library(DSPlayer SHARED src/player.cpp src/ttf_text.cpp src/mobile_assets.cpp ${DS_CORE_SOURCES})
  else()
    add_executable(DSPlayer src/player.cpp src/ttf_text.cpp ${DS_CORE_SOURCES})
  endif()
  target_include_directories(DSPlayer PRIVATE ${imgui_SOURCE_DIR}) # imstb_truetype.h (stb_truetype milik ImGui) untuk teks TTF
  target_link_libraries(DSPlayer PRIVATE SDL3::SDL3)
  if(NOT EMSCRIPTEN)
    target_link_libraries(DSPlayer PRIVATE Threads::Threads)
  endif()
  if(DS_DEFAULT_GFX)
    target_compile_definitions(DSPlayer PRIVATE "DS_DEFAULT_GFX=\"${DS_DEFAULT_GFX}\"")
  endif()
  ds_configure_app(DSPlayer ".player")
  if(NOT ANDROID AND NOT EMSCRIPTEN AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND EXISTS "${CMAKE_SOURCE_DIR}/Assets")
    add_custom_command(TARGET DSPlayer POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/Assets" "$<TARGET_FILE_DIR:DSPlayer>/Assets")
  endif()
  if(NOT ANDROID AND NOT EMSCRIPTEN AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND EXISTS "${CMAKE_SOURCE_DIR}/project.dsproj")
    add_custom_command(TARGET DSPlayer POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/project.dsproj" "$<TARGET_FILE_DIR:DSPlayer>/project.dsproj")
  endif()
endif()

# Test unit untuk inti engine (tanpa SDL/ImGui): cmake -B build -DDS_BUILD_TESTS=ON && cmake --build build && ctest --test-dir build
option(DS_BUILD_TESTS "Bangun test unit" OFF)
if(DS_BUILD_TESTS)
  enable_testing()
  add_executable(ds_tests tests/test_core.cpp ${DS_CORE_SOURCES})
  target_include_directories(ds_tests PRIVATE src)
  add_test(NAME core COMMAND ds_tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()
