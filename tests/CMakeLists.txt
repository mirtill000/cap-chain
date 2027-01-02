# Tests of the code without hardware or display. They need nothing but a compiler:
#   cmake -S tests -B tests/build && cmake --build tests/build -j && ctest --test-dir tests/build --output-on-failure
cmake_minimum_required(VERSION 3.14)
project(capitano_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
add_compile_options(-Wall -Wextra -Wshadow -fsanitize=address,undefined -fno-sanitize-recover=undefined)
add_link_options(-fsanitize=address,undefined)

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
enable_testing()

function(capitano_test name)
    add_executable(${name} ${name}.cpp ${ARGN})
    target_include_directories(${name} PRIVATE "${ROOT}/main" "${ROOT}/simu/hal" "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME ${name} COMMAND ${name})
endfunction()

capitano_test(motion_test
    "${ROOT}/main/apps/common/motion/motion_input.cpp"
    "${ROOT}/main/apps/common/motion/axis_check.cpp"
    "${ROOT}/simu/hal/simulated_motion.cpp"
)
capitano_test(flight_test
    "${ROOT}/main/apps/common/flight/flight_model.cpp"
    "${ROOT}/main/apps/common/flight/camera.cpp"
)
capitano_test(ghost_track_test
    "${ROOT}/main/apps/common/flight/ghost_track.cpp"
)
capitano_test(particles_test)
capitano_test(ir_protocol_test
    "${ROOT}/main/apps/app_remotes/ir_protocol.cpp"
)
target_include_directories(ir_protocol_test BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/stub")
capitano_test(pet_test
    "${ROOT}/main/apps/app_pet/pet.cpp"
    "${ROOT}/main/apps/app_pet/pet_body.cpp"
    "${ROOT}/main/apps/app_pet/pet_games.cpp"
    "${ROOT}/main/apps/app_pet/pet_home.cpp"
)
capitano_test(sound_meter_test)
capitano_test(image_reader_test)
capitano_test(idle_timer_test)
capitano_test(standby_test)
capitano_test(alarm_rules_test
    "${ROOT}/main/apps/app_alarms/alarm_rules.cpp"
    "${ROOT}/main/apps/app_alarms/stop_task.cpp"
)
capitano_test(alarm_service_test
    "${ROOT}/main/apps/app_alarms/alarm_rules.cpp"
    "${ROOT}/main/apps/app_alarms/alarm_service.cpp"
)
# The clock and the page that rings are those of the test.
target_include_directories(alarm_service_test BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/alarm_stub")
capitano_test(battery_gauge_test)
capitano_test(clock_test)
capitano_test(clock_check_test
    "${ROOT}/main/apps/app_launcher/clock_check.cpp"
    "${ROOT}/main/apps/common/connection/connection.cpp"
)
target_include_directories(clock_check_test BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/clock_stub")
capitano_test(held_key_test)
capitano_test(lighthouse_rules_test
    "${ROOT}/main/apps/app_lighthouse/lighthouse_rules.cpp"
)
capitano_test(tea_rules_test
    "${ROOT}/main/apps/app_tea_time/tea_rules.cpp"
)
capitano_test(pong_rules_test
    "${ROOT}/main/apps/app_gyro_pong/pong_rules.cpp"
)
capitano_test(rotated_picture_test
    "${ROOT}/main/apps/common/rotated_picture/rotated_picture.cpp"
)
capitano_test(safe_rules_test
    "${ROOT}/main/apps/app_safe_cracker/safe_rules.cpp"
)
capitano_test(tiles_board_test
    "${ROOT}/main/apps/app_tiles/tiles_board.cpp"
)
capitano_test(known_devices_test
    "${ROOT}/main/apps/app_lan_devices/known_devices.cpp"
)
capitano_test(ir_analysis_test
    "${ROOT}/main/apps/app_ir_analyzer/ir_analysis.cpp"
    "${ROOT}/main/apps/app_remotes/clean_signal.cpp"
    "${ROOT}/main/apps/app_remotes/ir_protocol.cpp"
)
target_include_directories(ir_analysis_test BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/stub")
capitano_test(planet_rules_test
    "${ROOT}/main/apps/app_tiny_planet/planet_rules.cpp"
)
capitano_test(marble_rules_test
    "${ROOT}/main/apps/app_marble_maze/marble_rules.cpp"
)
capitano_test(hole_rules_test
    "${ROOT}/main/apps/app_black_hole/hole_rules.cpp"
)
capitano_test(dive_rules_test
    "${ROOT}/main/apps/app_deep_dive/dive_rules.cpp"
)
capitano_test(fishing_rules_test
    "${ROOT}/main/apps/app_gone_fishing/fish.cpp"
    "${ROOT}/main/apps/app_gone_fishing/fishing_rules.cpp"
)
capitano_test(lander_rules_test
    "${ROOT}/main/apps/app_moon_lander/lander_rules.cpp"
)
capitano_test(approach_rules_test
    "${ROOT}/main/apps/app_final_approach/approach_rules.cpp"
    "${ROOT}/main/apps/common/flight/flight_model.cpp"
)
capitano_test(paper_rules_test
    "${ROOT}/main/apps/app_paper_pilot/paper_rules.cpp"
    "${ROOT}/main/apps/common/flight/flight_model.cpp"
)
capitano_test(glider_rules_test
    "${ROOT}/main/apps/app_sky_glider/glider_rules.cpp"
    "${ROOT}/main/apps/common/flight/flight_model.cpp"
)
capitano_test(aquarium_test
    "${ROOT}/main/apps/common/screensaver/effects/aquarium.cpp"
    "${ROOT}/main/apps/common/screensaver/effects/water.cpp"
)
capitano_test(mail_rules_test
    "${ROOT}/main/apps/app_mail_plane/mail_rules.cpp"
)
capitano_test(scores_test
    "${ROOT}/main/apps/common/scores/scores.cpp"
)
capitano_test(tools_test)
capitano_test(sound_test
    "${ROOT}/main/apps/app_spectrum/spectrum.cpp"
    "${ROOT}/main/apps/app_tuner/pitch.cpp"
)
capitano_test(polygon_test
    "${ROOT}/main/apps/common/gfx/polygon.cpp"
)
capitano_test(night_test)
capitano_test(snow_globe_test
    "${ROOT}/main/apps/common/screensaver/effects/snow_globe.cpp"
)
capitano_test(beacon_test
    "${ROOT}/main/apps/common/ble/beacon.cpp"
)
capitano_test(guard_rules_test
    "${ROOT}/main/apps/app_motion_guard/guard_rules.cpp"
)
capitano_test(slalom_rules_test
    "${ROOT}/main/apps/app_ski_slalom/slalom_rules.cpp"
)
capitano_test(lists_test
    "${ROOT}/main/apps/app_lists/list_data.cpp"
    "${ROOT}/main/apps/common/text_view/plain_text.cpp"
    "${ROOT}/main/apps/common/web/web_page.cpp"
)
# ArduinoJson comes with fetch_repos.py, here or in simu.
find_path(ARDUINOJSON ArduinoJson.h
    PATHS "${ROOT}/simu/dependencies/ArduinoJson/src" "${ROOT}/components/ArduinoJson/src" NO_DEFAULT_PATH)
if(ARDUINOJSON)
    capitano_test(assistant_test
        "${ROOT}/main/apps/app_assistant/assistant_data.cpp"
        "${ROOT}/main/apps/app_assistant/spoken_request.cpp"
        "${ROOT}/main/apps/app_alarms/alarm_rules.cpp"
        "${ROOT}/main/apps/app_lists/list_data.cpp"
        "${ROOT}/main/apps/common/audio/adpcm_clip.cpp"
        "${ROOT}/main/apps/common/text_view/plain_text.cpp"
        "${ROOT}/main/apps/common/web/web_page.cpp"
    )
    target_include_directories(assistant_test SYSTEM PRIVATE "${ARDUINOJSON}")
    # The test reads a whole recording again.
    target_compile_definitions(assistant_test PRIVATE ARDUINOJSON_STRING_LENGTH_SIZE=4)
endif()
capitano_test(service_clues_test
    "${ROOT}/main/apps/app_lan_ports/service_clues.cpp"
    "${ROOT}/main/apps/common/text_view/plain_text.cpp"
)
capitano_test(turn_rules_test
    "${ROOT}/main/apps/app_your_turn/turn_rules.cpp"
)
capitano_test(key_sets_test
    "${ROOT}/main/apps/app_quick_keys/key_sets.cpp"
)
capitano_test(meteor_rules_test
    "${ROOT}/main/apps/app_meteor_field/meteor_rules.cpp"
)
capitano_test(synth_test
    "${ROOT}/main/apps/app_sound_maker/synth.cpp"
)
capitano_test(wake_guard_test)
capitano_test(link_session_test
    "${ROOT}/main/apps/common/link/link_session.cpp"
)
capitano_test(pilot_rules_test
    "${ROOT}/main/apps/app_blind_pilot/pilot_rules.cpp"
)
capitano_test(duo_games_test
    "${ROOT}/main/apps/app_duel/duel_rules.cpp"
    "${ROOT}/main/apps/app_sea_battle/sea_rules.cpp"
    "${ROOT}/main/apps/app_ring_pong/ring_rules.cpp"
    "${ROOT}/main/apps/app_pet_visit/visit_rules.cpp"
    "${ROOT}/main/apps/app_sumo/sumo_rules.cpp"
    "${ROOT}/main/apps/app_defuse/defuse_rules.cpp"
    "${ROOT}/main/apps/app_liars_dice/liars_rules.cpp"
    "${ROOT}/main/apps/app_spy_code/spy_rules.cpp"
    "${ROOT}/main/apps/app_tug_of_worlds/tug_rules.cpp"
    "${ROOT}/main/apps/app_pet/pet.cpp"
)
capitano_test(sector_test
    "${ROOT}/main/apps/common/gfx/sector.cpp"
)
capitano_test(frame_log_test)
