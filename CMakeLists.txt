# Manhunt (original Xbox, Europe), statically recompiled

cmake_minimum_required(VERSION 3.25)
project(manhunt LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# the executables name their debug file by its file name only, so no folder of the PC that built them is inside
if(WIN32)
    add_link_options("LINKER:/PDBALTPATH:%_PDB%")
endif()

# the SDK: sdk/ here, two folders up inside the SDK's templates, a checkout beside this repository, else downloaded
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/sdk/cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/sdk)
elseif(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/../..)
elseif(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../XboxXBE-Recomp/cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/../XboxXBE-Recomp)
else()
    include(FetchContent)
    FetchContent_Declare(xbe_sdk GIT_REPOSITORY https://github.com/TGP482/XboxXBE-Recomp.git GIT_TAG 9fe39bb293423aafa47bce44c9ad68d9aadbde76)
    FetchContent_MakeAvailable(xbe_sdk)
    set(SDK ${xbe_sdk_SOURCE_DIR})
endif()
# fixes to the SDK this port needs (sdk-patches/), applied before anything of it is built
execute_process(COMMAND ${CMAKE_COMMAND} -DSDK=${SDK} -DPATCHES=${CMAKE_CURRENT_SOURCE_DIR}/sdk-patches
                        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/apply_sdk_patches.cmake
                RESULT_VARIABLE sdk_patch_failed)
if(sdk_patch_failed)
    message(FATAL_ERROR "the SDK patches did not apply")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/sdk-patches)
include(${SDK}/cmake/XbeRecomp.cmake)

file(GLOB XBE_HOST_SOURCES CONFIGURE_DEPENDS src/*/*.cpp)
list(FILTER XBE_HOST_SOURCES EXCLUDE REGEX "/src/game/")

# partitions as xbe_symbols wrote them into config/game.toml
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS config/game.toml)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/config/game.toml)
    file(STRINGS config/game.toml GAME_PARTITIONS REGEX "^partitions *=")
    string(REGEX MATCH "[0-9]+" GAME_PARTITIONS "${GAME_PARTITIONS}")
endif()
# no config yet: build.bat writes it with xbe_symbols, the change reconfigures
if(NOT GAME_PARTITIONS)
    set(GAME_PARTITIONS 8)
endif()

# target name = GAME_EXE in build.bat, xbe = GAME_XBE
add_xbe_image(Manhunt default.xbe game.toml ${GAME_PARTITIONS} game)

# Manhunt HD Pack.exe: ports a PC texture pack to this port's textures\replacement folder (tools/hdpack/hdpack.cpp)
add_executable(hdpack tools/hdpack/hdpack.cpp)
set_target_properties(hdpack PROPERTIES OUTPUT_NAME "Manhunt HD Pack")
target_compile_definitions(hdpack PRIVATE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
target_link_libraries(hdpack PRIVATE ole32 shell32)
