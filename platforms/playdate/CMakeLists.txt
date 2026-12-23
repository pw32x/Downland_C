cmake_minimum_required(VERSION 3.14)
set(CMAKE_C_STANDARD 11)

# Get SDK path from environment or config
set(ENVSDK $ENV{PLAYDATE_SDK_PATH})

if (NOT ${ENVSDK} STREQUAL "")
    file(TO_CMAKE_PATH ${ENVSDK} SDK)
else()
    execute_process(
        COMMAND bash -c "egrep '^\\s*SDKRoot' $HOME/.Playdate/config"
        COMMAND head -n 1
        COMMAND cut -c9-
        OUTPUT_VARIABLE SDK
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
endif()

if (NOT EXISTS ${SDK})
    message(FATAL_ERROR "SDK Path not found; set ENV value PLAYDATE_SDK_PATH")
    return()
endif()

set(CMAKE_CONFIGURATION_TYPES "Debug;Release")
set(CMAKE_XCODE_GENERATE_SCHEME TRUE)

# Game name customization
set(PLAYDATE_GAME_NAME Downland)
set(PLAYDATE_GAME_DEVICE Downland_DEVICE)

project(${PLAYDATE_GAME_NAME} C ASM)

# Collect source and header files
file(GLOB_RECURSE SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
)
file(GLOB_RECURSE GAME_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/../../game/*.c"
)
file(GLOB_RECURSE ROOMS_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/../../game/rooms/*.c"
)

file(GLOB_RECURSE SRC_HEADERS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
)
file(GLOB_RECURSE GAME_HEADERS
    "${CMAKE_CURRENT_SOURCE_DIR}/../../game/*.h"
)
file(GLOB_RECURSE ROOMS_HEADERS
    "${CMAKE_CURRENT_SOURCE_DIR}/../../game/rooms/*.h"
)

set(ALL_SOURCES
    ${SRC_FILES}
    ${GAME_FILES}
    ${ROOMS_FILES}
    ${SRC_HEADERS}
    ${GAME_HEADERS}
    ${ROOMS_HEADERS}
)

# Group files in Visual Studio
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/src" PREFIX "src" FILES ${SRC_FILES} ${SRC_HEADERS})
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/../../game" PREFIX "game" FILES ${GAME_FILES} ${GAME_HEADERS})
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/../../game/rooms" PREFIX "game/rooms" FILES ${ROOMS_FILES} ${ROOMS_HEADERS})

# Build target based on toolchain
if (TOOLCHAIN STREQUAL "armgcc")
    set(CURRENT_TARGET ${PLAYDATE_GAME_DEVICE})
    add_executable(${CURRENT_TARGET} ${ALL_SOURCES})
else()
    set(CURRENT_TARGET ${PLAYDATE_GAME_NAME})
    add_library(${CURRENT_TARGET} SHARED ${ALL_SOURCES})
endif()

# Set include directories on the correct target
target_include_directories(${CURRENT_TARGET} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../game"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../game/rooms"
)

# Playdate SDK compiler and linker settings
include(${SDK}/C_API/buildsupport/playdate.cmake)

# The device and the simulator builds each get their own .pdx folder, out/device and out/simulator.
# pdc packs a copy of the Source assets that holds only that build's binary, so the two never mix.
# This replaces the SDK's playdate_game.cmake, which puts both builds in Source and Downland.pdx.
if (TOOLCHAIN STREQUAL "armgcc")
    set(PDX_KIND device)
else()
    set(PDX_KIND simulator)
endif()
set(PDX_OUTPUT_FOLDER ${CMAKE_CURRENT_SOURCE_DIR}/out/${PDX_KIND})
set(PDX_FOLDER ${PDX_OUTPUT_FOLDER}/${PLAYDATE_GAME_NAME}.pdx)
set(PDX_SOURCE_FOLDER ${CMAKE_CURRENT_BINARY_DIR}/pdx_source)

set(SOUNDS_FOLDER ${CMAKE_CURRENT_SOURCE_DIR}/generated/sounds)
set(ROM_FILE ${CMAKE_CURRENT_SOURCE_DIR}/../../downland.rom)
file(GLOB SOUND_FILES ${SOUNDS_FOLDER}/*.wav)
if (NOT SOUND_FILES)
    message(FATAL_ERROR "${SOUNDS_FOLDER} is missing: run build\\generate.bat first")
endif()
if (NOT EXISTS ${ROM_FILE})
    message(FATAL_ERROR "downland.rom is missing from the root folder")
endif()

file(GLOB GAME_ASSET_FILES ${CMAKE_CURRENT_SOURCE_DIR}/Source/*)
list(FILTER GAME_ASSET_FILES EXCLUDE REGEX "/pdex\\.[^/]*$")
list(APPEND GAME_ASSET_FILES ${SOUND_FILES} ${ROM_FILE})

add_custom_command(
    TARGET ${CURRENT_TARGET} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${PDX_SOURCE_FOLDER}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${PDX_SOURCE_FOLDER} ${PDX_OUTPUT_FOLDER}
    COMMAND ${CMAKE_COMMAND} -E copy ${GAME_ASSET_FILES} ${PDX_SOURCE_FOLDER}
    VERBATIM
)

if (TOOLCHAIN STREQUAL "armgcc")
    set_property(TARGET ${CURRENT_TARGET} PROPERTY OUTPUT_NAME "${PLAYDATE_GAME_DEVICE}.elf")

    add_custom_command(
        TARGET ${CURRENT_TARGET} POST_BUILD
        COMMAND ${CMAKE_STRIP} --strip-unneeded -R .comment -g ${PLAYDATE_GAME_DEVICE}.elf -o ${PDX_SOURCE_FOLDER}/pdex.elf
        VERBATIM
    )
else()
    add_custom_command(
        TARGET ${CURRENT_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${CURRENT_TARGET}> ${PDX_SOURCE_FOLDER}/pdex.dll
        VERBATIM
    )

    # running the project from Visual Studio starts the simulator with this build
    file(TO_NATIVE_PATH ${SDK}/bin/PlaydateSimulator.exe SIMULATOR_PATH)
    file(TO_NATIVE_PATH ${PDX_FOLDER} SIMULATOR_GAME_PATH)
    set_property(TARGET ${CURRENT_TARGET} PROPERTY VS_DEBUGGER_COMMAND ${SIMULATOR_PATH})
    set_property(TARGET ${CURRENT_TARGET} PROPERTY VS_DEBUGGER_COMMAND_ARGUMENTS "\"${SIMULATOR_GAME_PATH}\"")
endif()

add_custom_command(
    TARGET ${CURRENT_TARGET} POST_BUILD
    COMMAND ${PDC} ${PDX_SOURCE_FOLDER} ${PDX_FOLDER}
    VERBATIM
)

set_property(TARGET ${CURRENT_TARGET} APPEND PROPERTY ADDITIONAL_CLEAN_FILES ${PDX_FOLDER})
