# Headless host build of REDRIVER2: same sources for x86 (little-endian) and
# PowerPC (big-endian, run under qemu-ppc). Method and flags follow
# ctr360/tools/behost. Rendering, input and video are stubbed; sound is
# mixed as on the console and goes into the trace (HOST_WAV, stubs/trace.cpp).
cmake_minimum_required(VERSION 3.25)
project(redriver2_host C CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../sources.cmake)
file(GLOB STUB_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/stubs/*.cpp)
# HOST_VK: the console's renderer on a software Vulkan, to save pictures (port/render/shot.sh).
option(HOST_VK "Draw with port/render on Vulkan" OFF)
if(HOST_VK)
  list(FILTER STUB_SOURCES EXCLUDE REGEX "video_stub")
  list(APPEND STUB_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../render/render_vk.cpp ${SHADER_DIR}/psx_shaders.c)
endif()
# HOST_GPU: PsyCross's primitive parser, its draws hashed in the trace (port/tests/gpu.sh).
option(HOST_GPU "Trace what PsyX_GPU.cpp draws" OFF)
if(HOST_VK OR HOST_GPU)
  list(APPEND SOURCES ${PSY}/src/gpu/PsyX_GPU.cpp)
endif()

set_source_files_properties(${SOURCES} PROPERTIES LANGUAGE CXX)

add_executable(redriver2-host ${SOURCES} ${PORT_SOURCES} ${STUB_SOURCES})
target_include_directories(redriver2-host PRIVATE ${GAME_INCLUDES})
target_compile_definitions(redriver2-host PRIVATE ${GAME_DEFINITIONS} BUILD_CONFIGURATION_STRING="Host")
target_compile_options(redriver2-host PRIVATE ${GAME_OPTIONS} -O1 -fno-pie
  -funwind-tables -fasynchronous-unwind-tables)
if(HOST_GPU)
  target_compile_definitions(redriver2-host PRIVATE HOST_GPU)
endif()
if(HOST_VK)
  target_compile_definitions(redriver2-host PRIVATE HOST_VK RENDERER_VK)
  target_include_directories(redriver2-host PRIVATE ${SHADER_DIR} ${DEPS}/vulkan4xenon/include
    ${DEPS}/vulkan4xenon/third_party/vulkan-headers/include)
  set(LP ${DEPS}/lavapipe/root/usr/lib/i386-linux-gnu)
  target_link_libraries(redriver2-host PRIVATE ${LP}/libvulkan.so.1)
  target_link_options(redriver2-host PRIVATE -no-pie -Wl,--dynamic-linker=${LP}/ld-linux.so.2
    -Wl,--disable-new-dtags,-rpath,${LP} -Wl,--allow-shlib-undefined)
else()
  target_link_options(redriver2-host PRIVATE -static -no-pie)
endif()

# GTE unit test, run on both targets by port/tests/run_tests.sh.
add_executable(gte-test ${CMAKE_CURRENT_SOURCE_DIR}/../tests/gte_test.cpp
  ${PSY}/src/gte/PsyX_GTE.cpp ${PSY}/src/gte/half_float.cpp
  ${PSY}/src/psx/INLINE_C.C ${PSY}/src/psx/LIBGTE.C)
set_source_files_properties(${PSY}/src/psx/INLINE_C.C ${PSY}/src/psx/LIBGTE.C
  PROPERTIES LANGUAGE CXX)
target_include_directories(gte-test PRIVATE ${PSY}/include ${PSY}/include/psx ${PSY}/src/psx)
target_compile_options(gte-test PRIVATE
  -x c++ -std=gnu++11 -O1 -g -fpermissive -w -fno-strict-aliasing -fwrapv
  -fsigned-char -ffp-contract=off -fno-pie)
target_link_options(gte-test PRIVATE -static -no-pie)

# Sound mixer test, run on both too.
add_executable(spu-test ${CMAKE_CURRENT_SOURCE_DIR}/../tests/spu_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../audio/spu.cpp)
target_include_directories(spu-test PRIVATE ${GAME_INCLUDES} ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_definitions(spu-test PRIVATE ${GAME_DEFINITIONS})
target_compile_options(spu-test PRIVATE ${GAME_OPTIONS} -O1 -fno-pie)
target_link_options(spu-test PRIVATE -static -no-pie)

# The options' controller pages, run on both by port/tests/pages.sh.
add_executable(page-test ${CMAKE_CURRENT_SOURCE_DIR}/../tests/page_test.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/../pad/page.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../pad/pad.cpp)
target_include_directories(page-test PRIVATE ${GAME_INCLUDES})
target_compile_definitions(page-test PRIVATE ${GAME_DEFINITIONS})
target_compile_options(page-test PRIVATE ${GAME_OPTIONS} -O1 -fno-pie)
target_link_options(page-test PRIVATE -static -no-pie)

# The full-screen map's buttons, run on both by port/tests/map.sh.
add_executable(map-test ${CMAKE_CURRENT_SOURCE_DIR}/../tests/map_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../pad/map_buttons.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/../pad/page.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../pad/pad.cpp)
target_include_directories(map-test PRIVATE ${GAME_INCLUDES})
target_compile_definitions(map-test PRIVATE ${GAME_DEFINITIONS})
target_compile_options(map-test PRIVATE ${GAME_OPTIONS} -O1 -fno-pie)
target_link_options(map-test PRIVATE -static -no-pie)

# Movie decoder, run on both by port/tests/video.sh.
add_executable(str-test ${CMAKE_CURRENT_SOURCE_DIR}/../tests/str_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../video/str.cpp)
target_include_directories(str-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_options(str-test PRIVATE -O2 -fno-pie -fsigned-char)
target_link_options(str-test PRIVATE -static -no-pie)

# First start's preparation of the game's files, run on both by port/tests/prepare.sh.
# prepare-test-full doesn't look at the free space first.
foreach(t prepare-test prepare-test-full)
  add_executable(${t} ${CMAKE_CURRENT_SOURCE_DIR}/../tests/prepare_test.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../prepare/prepare.cpp)
  target_compile_definitions(${t} PRIVATE _FILE_OFFSET_BITS=64)
  target_compile_options(${t} PRIVATE -std=gnu++11 -O2 -Wall -Wextra -fno-pie -fsigned-char)
  target_link_options(${t} PRIVATE -static -no-pie)
endforeach()
target_compile_definitions(prepare-test-full PRIVATE PREPARE_NO_CHECK=1)
