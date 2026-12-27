# The game's and PsyCross's sources, and how they are compiled, for every build
# of the port (port/host, port/xbox360).
set(SRC ${CMAKE_CURRENT_LIST_DIR}/../src_rebuild)
set(PSY ${SRC}/PsyCross)

file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS ${SRC}/Game/*.c)
set(SOURCES
  ${GAME_SOURCES}
  ${SRC}/redriver2_psxpc.cpp
  ${SRC}/utils/audio_source/snd_wav_cache.cpp ${SRC}/utils/audio_source/snd_wav_source.cpp
  ${SRC}/utils/DebugOverlay.cpp ${SRC}/utils/video_source/VideoText.cpp
  ${SRC}/utils/fs.cpp ${SRC}/utils/ini.c ${SRC}/utils/riff.cpp ${SRC}/utils/targa.cpp ${SRC}/utils/hqtext.cpp
  ${PSY}/src/gte/PsyX_GTE.cpp ${PSY}/src/gte/half_float.cpp
  ${PSY}/src/psx/ABS.C ${PSY}/src/psx/INLINE_C.C ${PSY}/src/psx/LIBAPI.C
  ${PSY}/src/psx/LIBCD.C ${PSY}/src/psx/LIBETC.C ${PSY}/src/psx/LIBGPU.C
  ${PSY}/src/psx/LIBGTE.C ${PSY}/src/psx/LIBMCRD.C ${PSY}/src/psx/LIBPAD.C
  ${PSY}/src/psx/LIBSN.C ${PSY}/src/psx/LIBSPU.C)

# Software sound, needing pthreads; the output is each build's own. Movies. Pad.
set(PORT_SOURCES ${CMAKE_CURRENT_LIST_DIR}/audio/spu.cpp
  ${CMAKE_CURRENT_LIST_DIR}/video/str.cpp ${CMAKE_CURRENT_LIST_DIR}/video/movie.cpp
  ${CMAKE_CURRENT_LIST_DIR}/pad/pad.cpp ${CMAKE_CURRENT_LIST_DIR}/pad/page.cpp
  ${CMAKE_CURRENT_LIST_DIR}/pad/map_buttons.cpp)

set(GAME_INCLUDES ${CMAKE_CURRENT_LIST_DIR}/host/compat ${SRC}/Game ${SRC}
  ${PSY}/include ${PSY}/include/psx ${PSY}/src/psx)
set(GAME_DEFINITIONS REGION_AUTO DEBUG_OPTIONS PAD_TEXT_INPUT PAD_ONLY PAD_PAGES NDEBUG)
# The game is C compiled as C++ (as in premake5.lua).
# -fsigned-char: PowerPC defaults to unsigned char, the PC game assumes signed.
set(GAME_OPTIONS -x c++ -std=gnu++11 -g -fpermissive -w -include cstdarg
  -fno-strict-aliasing -fwrapv -fsigned-char -ffp-contract=off)
