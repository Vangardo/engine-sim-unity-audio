cmake_minimum_required(VERSION 3.20)
project(EngineSimUnityAudio LANGUAGES CXX)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ENGINE_SIM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/engine-sim-runtime")
set(PIRANHA_ROOT "${ENGINE_SIM_ROOT}/dependencies/submodules/piranha")
set(SCS_ROOT "${ENGINE_SIM_ROOT}/dependencies/submodules/simple-2d-constraint-solver")
if(WIN32)
    set(WINFLEXBISON_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/winflexbison-full")
    set(FLEX_EXECUTABLE "${WINFLEXBISON_ROOT}/win_flex.exe" CACHE FILEPATH "win_flex executable")
    set(BISON_EXECUTABLE "${WINFLEXBISON_ROOT}/win_bison.exe" CACHE FILEPATH "win_bison executable")
endif()
find_package(FLEX REQUIRED)
find_package(BISON REQUIRED)
find_package(Threads REQUIRED)

flex_target(
    piranha_lexer
    "${PIRANHA_ROOT}/flex-bison/scanner.l"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/scanner.auto.cpp"
    DEFINES_FILE "${CMAKE_CURRENT_BINARY_DIR}/generated/scanner.auto.h")
bison_target(
    piranha_parser
    "${PIRANHA_ROOT}/flex-bison/specification.y"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/parser.auto.cpp"
    DEFINES_FILE "${CMAKE_CURRENT_BINARY_DIR}/generated/parser.auto.h")
add_flex_bison_dependency(piranha_lexer piranha_parser)

file(GLOB SCS_SOURCES CONFIGURE_DEPENDS "${SCS_ROOT}/src/*.cpp")
add_library(engine_audio_scs STATIC ${SCS_SOURCES})
target_include_directories(engine_audio_scs PUBLIC "${SCS_ROOT}/include")

file(GLOB PIRANHA_SOURCES CONFIGURE_DEPENDS "${PIRANHA_ROOT}/src/*.cpp")
add_library(engine_audio_piranha STATIC
    ${PIRANHA_SOURCES}
    ${FLEX_piranha_lexer_OUTPUTS}
    ${BISON_piranha_parser_OUTPUTS})
target_include_directories(engine_audio_piranha PUBLIC
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
    "${PIRANHA_ROOT}/include")
if(WIN32)
    target_include_directories(engine_audio_piranha PUBLIC
        "${PIRANHA_ROOT}/dependencies/libraries/flex/include")
endif()

set(ENGINE_SIM_SOURCES
    audio_buffer.cpp camshaft.cpp crankshaft.cpp combustion_chamber.cpp
    connecting_rod.cpp convolution_filter.cpp cylinder_bank.cpp cylinder_head.cpp
    delay_filter.cpp derivative_filter.cpp direct_throttle_linkage.cpp dynamometer.cpp
    engine.cpp exhaust_system.cpp feedback_comb_filter.cpp filter.cpp fuel.cpp
    function.cpp gas_system.cpp gaussian_filter.cpp governor.cpp ignition_module.cpp
    impulse_response.cpp intake.cpp jitter_filter.cpp leveling_filter.cpp
    low_pass_filter.cpp part.cpp piston.cpp piston_engine_simulator.cpp simulator.cpp
    standard_valvetrain.cpp starter_motor.cpp synthesizer.cpp throttle.cpp
    transmission.cpp utilities.cpp valvetrain.cpp vehicle.cpp
    vehicle_drag_constraint.cpp vtec_valvetrain.cpp)
list(TRANSFORM ENGINE_SIM_SOURCES PREPEND "${ENGINE_SIM_ROOT}/src/")
add_library(engine_audio_core STATIC ${ENGINE_SIM_SOURCES})
target_include_directories(engine_audio_core PUBLIC "${ENGINE_SIM_ROOT}/include")
target_link_libraries(engine_audio_core PUBLIC engine_audio_scs Threads::Threads)

set(ENGINE_SCRIPT_SOURCES
    channel_types.cpp compiler.cpp engine_context.cpp language_rules.cpp)
list(TRANSFORM ENGINE_SCRIPT_SOURCES PREPEND "${ENGINE_SIM_ROOT}/scripting/src/")
add_library(engine_audio_script STATIC ${ENGINE_SCRIPT_SOURCES})
target_include_directories(engine_audio_script PUBLIC
    "${ENGINE_SIM_ROOT}/scripting/include"
    "${ENGINE_SIM_ROOT}"
    "${ENGINE_SIM_ROOT}/dependencies/submodules")
target_link_libraries(engine_audio_script PUBLIC engine_audio_core engine_audio_piranha)

add_executable(EngineAudioGenerator
    src/main.cpp
    src/engine_generator.cpp
    src/engine_generator.h
    src/loop_builder.cpp
    src/loop_builder.h
    src/wav_io.cpp
    src/wav_io.h)
target_link_libraries(EngineAudioGenerator PRIVATE engine_audio_script)
if(MSVC)
    set(PLATFORM_COMPILE_DEFS NOMINMAX _CRT_SECURE_NO_WARNINGS)
else()
    set(PLATFORM_COMPILE_DEFS __forceinline=inline)
endif()
target_compile_definitions(EngineAudioGenerator PRIVATE ${PLATFORM_COMPILE_DEFS})
target_compile_definitions(engine_audio_core PRIVATE ${PLATFORM_COMPILE_DEFS})
target_compile_definitions(engine_audio_script PRIVATE ${PLATFORM_COMPILE_DEFS})
target_compile_definitions(engine_audio_piranha PRIVATE ${PLATFORM_COMPILE_DEFS})
target_compile_definitions(engine_audio_scs PRIVATE ${PLATFORM_COMPILE_DEFS})

set_target_properties(EngineAudioGenerator PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin")
