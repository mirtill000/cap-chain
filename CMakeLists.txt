# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly.
cmake_minimum_required(VERSION 3.16)

# Capitano version, compared by the updater: always MAJOR.MINOR.PATCH.
set(PROJECT_VER "0.31.0")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Without this the logs bring in all the languages of the C++ library, about 150 KB.
# 44 is the comma: PlatformIO loses the quotes of a character.
idf_build_set_property(COMPILE_DEFINITIONS "FMT_STATIC_THOUSANDS_SEPARATOR=44" APPEND)

project(ChainCaptain-UserDemo)

# Everything is built for size, except what draws each frame.
idf_component_get_property(m5gfx_library M5GFX COMPONENT_LIB)
target_compile_options(${m5gfx_library} PRIVATE -O2)
