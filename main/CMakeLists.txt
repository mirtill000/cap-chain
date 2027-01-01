file(GLOB_RECURSE APP_SRCS
    "apps/*.c"
    "apps/*.cc"
    "apps/*.cpp"
    "hal/*.c"
    "hal/*.cc"
    "hal/*.cpp"
)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(CHAIN_CAPTAIN_ASSET_PYTHON
    "${Python3_EXECUTABLE}"
    CACHE FILEPATH
    "Python interpreter used by the Chain Captain asset targets"
)

include("${CMAKE_CURRENT_LIST_DIR}/assets/assets.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/assets/cat_screensaver.cmake")

option(CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG "Log display FPS once per second" OFF)

idf_component_register(
    SRCS
        "main.cpp"
        ${APP_SRCS}
        ${CHAIN_CAPTAIN_ASSET_SOURCES}
    INCLUDE_DIRS
        "."
    REQUIRES
        ArduinoJson
        fatfs
        M5GFX
        esp_codec_dev
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_i2s
        esp_driver_rmt
        esp_driver_spi
        app_update
        bt
        esp_http_server
        esp_http_client
        esp_netif
        esp_partition
        spi_flash
        mbedtls
        esp-wifi-connect
        espressif2022__bmi270
        lvgl
        m5stack__m5ioe1
        m5stack__m5pm1
        mooncake
        mooncake_log
        nvs_flash
        smooth_ui_toolkit
        wear_levelling
)

# Loops over many pixels or samples, faster than the rest that is built for size.
set_source_files_properties(
    "apps/app_sound_maker/synth.cpp"
    "apps/app_spectrum/spectrum.cpp"
    "apps/app_tuner/pitch.cpp"
    "apps/common/gfx/disc_ground.cpp"
    "apps/common/gfx/fill_polygon.cpp"
    "apps/common/gfx/image.cpp"
    "apps/common/gfx/polygon.cpp"
    "apps/common/gfx/smooth_shapes.cpp"
    "apps/common/rotated_picture/rotated_picture.cpp"
    "apps/common/screensaver/effects/fish_picture.cpp"
    "apps/common/screensaver/effects/water.cpp"
    "apps/common/screensaver/effects/water_picture.cpp"
    PROPERTIES COMPILE_OPTIONS "-O2"
)

chain_captain_configure_cat_screensaver(${COMPONENT_LIB})

if(CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG=1)
endif()

add_custom_target(generate_assets
    COMMAND "${CHAIN_CAPTAIN_ASSET_PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/assets/generate_assets.py"
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/.."
    COMMENT "Generating Chain Captain LVGL assets"
    USES_TERMINAL
)

add_custom_target(check_assets
    COMMAND "${CHAIN_CAPTAIN_ASSET_PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/assets/generate_assets.py" --check
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/.."
    COMMENT "Checking Chain Captain LVGL assets"
    USES_TERMINAL
)
