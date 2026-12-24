# Xbox 360 build with the free xSDK kit; see build.sh.
cmake_minimum_required(VERSION 3.25)
project(redriver2_xbox360 CXX)

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src_rebuild)

# The .xex and its log take the target's name: default.xex, default.log.
add_executable(default main.cpp)
target_include_directories(default PRIVATE ${SRC}/Game)
# -fsigned-char: PowerPC defaults to unsigned char, the PC game assumes signed.
target_compile_options(default PRIVATE -std=gnu++17 -O2 -g -fsigned-char -Wall -Wextra)
xsdk_add_xex(default TITLE_ID 0x52443201 NAME "REDRIVER2")
