# Headless host build of REDRIVER2: same sources for x86 (little-endian) and
# PowerPC (big-endian, run under qemu-ppc). Method and flags follow
# ctr360/tools/behost. Rendering, audio, input and video are stubbed.
cmake_minimum_required(VERSION 3.25)
project(redriver2_host C CXX)

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src_rebuild)
set(PSY ${SRC}/PsyCross)

file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS ${SRC}/Game/*.c)
set(SOURCES
  ${GAME_SOURCES}
  ${SRC}/redriver2_psxpc.cpp
  ${SRC}/utils/audio_source/snd_wav_cache.cpp ${SRC}/utils/audio_source/snd_wav_source.cpp
  ${SRC}/utils/DebugOverlay.cpp
  ${SRC}/utils/fs.cpp ${SRC}/utils/ini.c ${SRC}/utils/riff.cpp ${SRC}/utils/targa.cpp
  ${PSY}/src/gte/PsyX_GTE.cpp ${PSY}/src/gte/half_float.cpp
  ${PSY}/src/psx/ABS.C ${PSY}/src/psx/INLINE_C.C ${PSY}/src/psx/LIBAPI.C
  ${PSY}/src/psx/LIBCD.C ${PSY}/src/psx/LIBETC.C ${PSY}/src/psx/LIBGPU.C
  ${PSY}/src/psx/LIBGTE.C ${PSY}/src/psx/LIBMCRD.C ${PSY}/src/psx/LIBPAD.C
  ${PSY}/src/psx/LIBSN.C ${PSY}/src/psx/LIBSPU.C)
file(GLOB STUB_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/stubs/*.cpp)

# The game is C compiled as C++ (as in premake5.lua).
set_source_files_properties(${SOURCES} PROPERTIES LANGUAGE CXX)

add_executable(redriver2-host ${SOURCES} ${STUB_SOURCES})
target_include_directories(redriver2-host PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/compat ${SRC}/Game ${SRC} ${PSY}/include ${PSY}/include/psx ${PSY}/src/psx)
target_compile_definitions(redriver2-host PRIVATE
  PAL_VERSION DEBUG_OPTIONS NO_HIRES_FONTS BUILD_CONFIGURATION_STRING="Host" NDEBUG)
# -fsigned-char: PowerPC defaults to unsigned char, the PC game assumes signed.
target_compile_options(redriver2-host PRIVATE
  -x c++ -std=gnu++11 -O1 -g -fpermissive -w -include cstdarg
  -fno-strict-aliasing -fwrapv -fsigned-char -ffp-contract=off -fno-pie
  -funwind-tables -fasynchronous-unwind-tables)
target_link_options(redriver2-host PRIVATE -static -no-pie)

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
