# Xbox 360 build with the free xSDK kit; see build.sh.
cmake_minimum_required(VERSION 3.25)
project(redriver2_xbox360 C CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/../sources.cmake)
list(APPEND SOURCES ${PSY}/src/gpu/PsyX_GPU.cpp)
set_source_files_properties(${SOURCES} PROPERTIES LANGUAGE CXX)

# The .xex and its log take the target's name: default.xex, default.log.
add_executable(default ${SOURCES} ${PORT_SOURCES} system_xenon.cpp prepare_xenon.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/../prepare/prepare.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/../render/render_vk.cpp ${SHADER_DIR}/psx_shaders.c)
target_include_directories(default PRIVATE ${GAME_INCLUDES} ${SHADER_DIR} ${VULKAN}/include
  ${VULKAN}/third_party/vulkan-headers/include)
target_compile_definitions(default PRIVATE ${GAME_DEFINITIONS} RENDERER_VK PROFILE_FOLDER="/Save" DEFAULT_VIBRATION=1
  BUILD_CONFIGURATION_STRING="Xbox 360")
target_compile_options(default PRIVATE ${GAME_OPTIONS} -O2)
target_link_libraries(default PRIVATE ${VULKAN}/build/libvulkan4xenon.a)
set_target_properties(default PROPERTIES LINK_DEPENDS ${VULKAN}/build/libvulkan4xenon.a)
xsdk_add_xex(default TITLE_ID 0x52443201 NAME "REDRIVER2")
