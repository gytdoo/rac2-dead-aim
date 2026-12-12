# Dead Aim, a native OpenRAC mod for Ratchet & Clank: Going Commando.
#
#   python3 tools/fetch_sdk.py                     # the SDK sdk.lock pins, into .sdk/
#   python3 tools/fetch_sdl.py                     # the SDL sdl.lock pins, there too
#   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build && ctest --test-dir build
#   python3 .sdk/openrac-mod-sdk-*/tools/package_mod.py build/package/rac2_dead_aim -o dist
#
# Push a tag v<version> and the workflow (.github/workflows/build.yml) publishes the release the
# launcher installs from.
cmake_minimum_required(VERSION 3.20)
project(rac2_dead_aim LANGUAGES C CXX)

# The SDK: the release sdk.lock pins (tools/fetch_sdk.py puts it in .sdk/); OPENRAC_SDK=<dir> (an
# unpacked SDK) or OpenRACMod_DIR=<dir>/cmake for another.
if(NOT OpenRACMod_DIR)
  if(DEFINED OPENRAC_SDK)
    set(OpenRACMod_DIR "${OPENRAC_SDK}/cmake")
  elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sdk.lock")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/sdk.lock" lock)
    string(JSON sdk_version GET "${lock}" version)
    set(OpenRACMod_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.sdk/openrac-mod-sdk-${sdk_version}/cmake")
    if(NOT EXISTS "${OpenRACMod_DIR}/OpenRACModConfig.cmake")
      message(FATAL_ERROR "No OpenRAC mod SDK ${sdk_version}: run python3 tools/fetch_sdk.py first "
                          "(or pass -DOPENRAC_SDK=<an unpacked SDK>)")
    endif()
  endif()
endif()
find_package(OpenRACMod 1.20 REQUIRED)

# The version is written twice (the manifest's, and the one the menu shows): the two kept the same.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/openrac-mod.json" manifest)
string(JSON manifest_version GET "${manifest}" version)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/src/mod.cpp" shown_version REGEX "^#define DEAD_AIM_VERSION ")
if(NOT shown_version MATCHES "\"${manifest_version}\"")
  message(FATAL_ERROR "openrac-mod.json says version ${manifest_version}, src/mod.cpp says: ${shown_version}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS openrac-mod.json src/mod.cpp)

openrac_add_mod(rac2_dead_aim MANIFEST openrac-mod.json SOURCES src/mod.cpp src/stb_image_impl.cpp)
# The sources are UTF-8 (the menu's languages); Visual Studio's compiler takes them for Windows-1252.
if(MSVC)
  target_compile_options(rac2_dead_aim PRIVATE /utf-8)
endif()
# The NDK builds with debug info in every configuration: the Android library stripped (about 13
# times smaller). Linux's release library too (its symbol table, a tenth of it, is no use to the game).
if(ANDROID)
  target_link_options(rac2_dead_aim PRIVATE -s)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_options(rac2_dead_aim PRIVATE "$<$<CONFIG:Release>:-s>")
endif()

# The gyro reader (src/gyro_sdl.cpp) has an SDL of its own, the version OpenRAC is built with: only its
# controllers, linked in and hidden. Not on Android, whose SDL needs the app's own Java side.
if(NOT ANDROID)
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/sdl.lock" lock)
  string(JSON sdl_version GET "${lock}" version)
  set(sdl "${CMAKE_CURRENT_SOURCE_DIR}/.sdk/SDL3-${sdl_version}")
  if(NOT EXISTS "${sdl}/CMakeLists.txt")
    message(FATAL_ERROR "No SDL ${sdl_version}: run python3 tools/fetch_sdl.py first")
  endif()
  foreach(off SDL_SHARED SDL_TEST_LIBRARY SDL_TESTS SDL_EXAMPLES SDL_INSTALL SDL_AUDIO SDL_VIDEO SDL_GPU SDL_RENDER
              SDL_CAMERA SDL_DIALOG SDL_TRAY SDL_HAPTIC SDL_POWER SDL_DBUS SDL_IBUS SDL_LIBURING
              SDL_VIRTUAL_JOYSTICK
              SDL_SENSOR  # (a controller's gyro comes with its HIDAPI driver, not through this)
              SDL_XINPUT  # (no gyro: with it SDL starts a thread and a message window of its own)
              SDL_HIDAPI_LIBUSB)  # (libusb takes a controller for itself, from OpenRAC)
    set(${off} OFF CACHE BOOL "" FORCE)
  endforeach()
  foreach(on SDL_STATIC SDL_JOYSTICK SDL_HIDAPI SDL_UNIX_CONSOLE_BUILD)
    set(${on} ON CACHE BOOL "" FORCE)
  endforeach()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")  # (without it SDL builds all the same, and finds no gyro)
    find_path(LIBUDEV_INCLUDE libudev.h)
    if(NOT LIBUDEV_INCLUDE)
      message(FATAL_ERROR "libudev.h is missing: install libudev-dev (systemd-libs on Arch)")
    endif()
  endif()
  add_subdirectory("${sdl}" "${CMAKE_BINARY_DIR}/sdl" EXCLUDE_FROM_ALL)
  set(beside "${CMAKE_CURRENT_SOURCE_DIR}/src/sdl")
  set_target_properties(SDL3-static PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden
                        DISABLE_PRECOMPILE_HEADERS ON)
  target_compile_definitions(SDL3-static PRIVATE SDL_DECLSPEC=)  # (else its functions are marked to be exported)
  target_compile_options(SDL3-static PRIVATE
    "$<IF:$<C_COMPILER_ID:MSVC>,/FI${beside}/beside.h,SHELL:-include ${beside}/beside.h>")
  set_source_files_properties("${sdl}/src/joystick/hidapi/SDL_hidapi_ps4.c" "${sdl}/src/joystick/hidapi/SDL_hidapi_ps5.c"
    TARGET_DIRECTORY SDL3-static PROPERTIES COMPILE_DEFINITIONS "SDL_HIDAPI_SendRumbleAndUnlock=DeadAim_QuietSend;SDL_HIDAPI_SendRumble=DeadAim_QuietRumble")
  # SDL's assertion prompt is the one thing that held its video side in the library (beside.c).
  set_source_files_properties("${sdl}/src/SDL_assert.c"
    TARGET_DIRECTORY SDL3-static PROPERTIES COMPILE_DEFINITIONS "SDL_ShowMessageBox=DeadAim_NoMessageBox")
  target_sources(rac2_dead_aim PRIVATE src/gyro_sdl.cpp src/sdl/beside.c)
  target_link_libraries(rac2_dead_aim PRIVATE SDL3-static)
  # Only what the reader uses of it is kept.
  if(MSVC)
    target_compile_options(SDL3-static PRIVATE /O1 /Gy /Gw)
    target_link_options(rac2_dead_aim PRIVATE /OPT:REF)
  else()
    target_compile_options(SDL3-static PRIVATE -Os -ffunction-sections -fdata-sections)
    target_link_options(rac2_dead_aim PRIVATE "$<IF:$<PLATFORM_ID:Darwin>,LINKER:-dead_strip,LINKER:--gc-sections>")
  endif()
endif()

# The controller logic, the gyro filter, the texture packs' names and the sharp font on their own,
# without the game.
enable_testing()
foreach(test controls_test gyro_test texture_pack_test sharp_font_test)
  add_executable(${test} tests/${test}.cpp)
  target_include_directories(${test} PRIVATE src)
  target_compile_features(${test} PRIVATE cxx_std_17)
  add_test(NAME ${test} COMMAND ${test})
endforeach()
# Every text the menu shows has its line in each language (tools/check_words.py).
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME menu_words COMMAND "${Python3_EXECUTABLE}" -X utf8 tools/check_words.py
           WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
