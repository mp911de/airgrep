# What runs on a computer: the airgrep Utility application and the C++ tools that talk to a device.
# Uses ESP-IDF's Component Manager for LVGL and the native macOS toolchain for the application.
#
#   cmake --workflow --preset utility-macos
cmake_minimum_required(VERSION 3.27)
# Homebrew builds its libraries for the macOS they are installed on, so the application runs on nothing
# older.
if (NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    execute_process(COMMAND sw_vers -productVersion OUTPUT_VARIABLE macos OUTPUT_STRIP_TRAILING_WHITESPACE)
    string(REGEX REPLACE "^([0-9]+).*" "\\1.0" macos "${macos}")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "${macos}" CACHE STRING "The oldest macOS the build runs on" FORCE)
endif ()
set(version_file "${CMAKE_CURRENT_SOURCE_DIR}/../version.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${version_file}")
file(STRINGS "${version_file}" release)
project(airgrep-utility VERSION "${release}" LANGUAGES C CXX OBJCXX Swift)

# The user interface is drawn in software, so it is built for speed unless asked otherwise.
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif ()
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# For clangd, see ../.clangd.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(libusb REQUIRED IMPORTED_TARGET libusb-1.0)

get_filename_component(FIRMWARE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(DISPLAY_DIR "${FIRMWARE_DIR}/components/display")
set(AIRGREP_DIR "${FIRMWARE_DIR}/components/airgrep")
set(warnings -Wall -Wextra -Wshadow -Wshorten-64-to-32 -Werror)
# The LVGL Editor's templates declare what a file may not use, and carry a number through a pointer. Its
# files are held to every other warning.
set(generated_warnings -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-parameter -Wno-unused-function
        -Wno-shorten-64-to-32)
# What the LVGL Editor and the font tool write. Neither the format check nor clang-tidy reads it.
set(not_hand_written "_gen\\.[ch]$|/(fonts|images)/([^/]+/)?[^/]+_data\\.c$")
set(APP "airgrep Utility")
set(APP_DIR "${CMAKE_CURRENT_BINARY_DIR}")
set(APP_LIBRARIES "${CMAKE_CURRENT_BINARY_DIR}/${APP}.app/Contents/Frameworks")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${DISPLAY_DIR}/idf_component.yml"
        "${FIRMWARE_DIR}/dependencies.lock.esp32s3" "${CMAKE_CURRENT_SOURCE_DIR}/lvgl_source.py")
file(STRINGS "${DISPLAY_DIR}/idf_component.yml" lvgl_version REGEX "version:")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" lvgl_version "${lvgl_version}")
set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h" CACHE STRING "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG OFF CACHE BOOL "" FORCE)
set(lvgl_SOURCE_DIR "${FETCHCONTENT_SOURCE_DIR_LVGL}")
if (NOT lvgl_SOURCE_DIR)
    find_program(IDF_PYTHON NAMES python3 HINTS "$ENV{IDF_PYTHON_ENV_PATH}/bin"
            "$ENV{HOME}/.espressif/tools/python/v6.1/venv/bin" NO_DEFAULT_PATH REQUIRED)
    set(offline)
    if (FETCHCONTENT_FULLY_DISCONNECTED)
        set(offline --offline)
    endif ()
    execute_process(COMMAND "${IDF_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/lvgl_source.py"
            "${FIRMWARE_DIR}/dependencies.lock.esp32s3" "${lvgl_version}" ${offline}
            OUTPUT_VARIABLE lvgl_SOURCE_DIR OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
endif ()
message(STATUS "LVGL sources: ${lvgl_SOURCE_DIR}")
add_subdirectory("${lvgl_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/_deps/lvgl-build")
if (NOT "$ENV{LVGL_VERSION}" STREQUAL "${lvgl_version}")
    message(FATAL_ERROR "components/display/idf_component.yml requires LVGL ${lvgl_version}, "
            "but ${lvgl_SOURCE_DIR} provides $ENV{LVGL_VERSION}.")
endif ()
include("${FIRMWARE_DIR}/tools/lvgl-glyphs.cmake")
airgrep_lvgl_glyphs(lvgl "${lvgl_SOURCE_DIR}")

# The conflict engine of the display: NASA's DAIDALUS, the firmware component, as the firmware builds it without files.
add_subdirectory("${FIRMWARE_DIR}/components/daidalus" daidalus EXCLUDE_FROM_ALL)
enable_testing()
add_subdirectory("${FIRMWARE_DIR}/tests/host" host)

# Every target from here on is linted: clang-tidy runs with ../.clang-tidy beside each compilation, and
# a finding stops the build. LVGL, DAIDALUS and the tests of tests/host are defined above and are not
# linted. Swift has no clang-tidy. Homebrew's llvm comes first: the clang-tidy of the IDF does not know macOS.
find_program(CLANG_TIDY_EXECUTABLE NAMES clang-tidy HINTS /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin)
if (NOT CLANG_TIDY_EXECUTABLE)
    message(FATAL_ERROR "clang-tidy not found. Install it with: brew install llvm")
endif ()
# With -p it reads each command from the compilation database, and so the headers of the compiler that
# builds. Without, it takes the C++ library of its own llvm.
set(CMAKE_C_CLANG_TIDY "${CLANG_TIDY_EXECUTABLE}" -p "${CMAKE_BINARY_DIR}")
set(CMAKE_CXX_CLANG_TIDY "${CLANG_TIDY_EXECUTABLE}" -p "${CMAKE_BINARY_DIR}")
set(CMAKE_OBJCXX_CLANG_TIDY "${CLANG_TIDY_EXECUTABLE}" -p "${CMAKE_BINARY_DIR}")

add_subdirectory("${FIRMWARE_DIR}/components/earth" earth)
target_compile_options(earth PRIVATE ${warnings})

add_library(conflict STATIC "${FIRMWARE_DIR}/components/daidalus/conflicts/engine.cpp"
        "${FIRMWARE_DIR}/components/daidalus/conflicts/traffic_filter.cpp")
target_include_directories(conflict PUBLIC "${FIRMWARE_DIR}/components/daidalus" PRIVATE "${AIRGREP_DIR}")
target_link_libraries(conflict PUBLIC earth PRIVATE daidalus)
# NASA's headers are not held to the project's warnings.
set_target_properties(daidalus PROPERTIES SYSTEM TRUE)
target_compile_options(conflict PRIVATE ${warnings})

# The hardware free part of the firmware a host shares with it: the States as the device holds them,
# the protocol that carries them and the ViewState a display shows of them.
add_library(firmware STATIC
        "${FIRMWARE_DIR}/main/daidalus/detection.cpp" "${FIRMWARE_DIR}/main/display/display_model.cpp"
        "${FIRMWARE_DIR}/main/daidalus/monitor.cpp"
        "${FIRMWARE_DIR}/main/usb/usb_protocol.cpp"
        "${FIRMWARE_DIR}/main/usb/usb_commands.cpp"
        "${AIRGREP_DIR}/settings/settings_model.cpp"
        "${AIRGREP_DIR}/system/health.cpp"
        "${AIRGREP_DIR}/system/power_mode.c"
        "${AIRGREP_DIR}/buzzer/buzzer_pattern.c"
        "${AIRGREP_DIR}/traffic/traffic_protocol.cpp"
        "${AIRGREP_DIR}/traffic/traffic_table.cpp"
        "${AIRGREP_DIR}/tz/tz_lookup.c"
        "${AIRGREP_DIR}/tz/tz_rule.cpp")
target_include_directories(firmware PUBLIC
        "${FIRMWARE_DIR}/main" "${DISPLAY_DIR}/include" "${DISPLAY_DIR}/variants" "${AIRGREP_DIR}"
        "${AIRGREP_DIR}/adsbee" "${AIRGREP_DIR}/baro" "${AIRGREP_DIR}/battery" "${AIRGREP_DIR}/charger"
        "${AIRGREP_DIR}/i2c_expander" "${AIRGREP_DIR}/system" "${AIRGREP_DIR}/traffic" "${AIRGREP_DIR}/usb"
        "${AIRGREP_DIR}/wifi")
target_compile_options(firmware PRIVATE ${warnings})
target_link_libraries(firmware PUBLIC conflict earth)

# Everything that talks to a device, over USB or to an emulated one that the firmware's protocol code
# serves. One library, so the application and the displays it loads share one conversation.
add_library(core SHARED
        device/session.cpp
        device/usb.cpp
        device/device_state.cpp
        device/emulator.cpp
        device/maneuvers.cpp
        device/inspect.cpp
        device/dump.cpp
        device/fixtures.cpp
        remote/connection.cpp
        remote/conversation.cpp
        remote/loop.cpp
        remote/conflicts.cpp
        remote/zones.cpp
        app/airgrep.cpp)
target_include_directories(core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(core PUBLIC firmware PRIVATE PkgConfig::libusb)
target_compile_options(core PRIVATE ${warnings})
set_target_properties(core PROPERTIES
        OUTPUT_NAME airgrep-core
        LIBRARY_OUTPUT_DIRECTORY "${APP_LIBRARIES}")

include("${FIRMWARE_DIR}/tools/licenses.cmake")
airgrep_licenses("${CMAKE_CURRENT_BINARY_DIR}" "${lvgl_SOURCE_DIR}")

file(GLOB variants RELATIVE "${DISPLAY_DIR}/variants" CONFIGURE_DEPENDS "${DISPLAY_DIR}/variants/*/variant.hpp")
list(TRANSFORM variants REPLACE "/variant\\.hpp$" "")
# One LVGL pool for every display: the largest one that the firmware of a display configures.
set(lvgl_pool_bytes 0)
foreach (variant ${variants})
    set(variant_config "${DISPLAY_DIR}/variants/${variant}/sdkconfig")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${variant_config}")
    file(STRINGS "${variant_config}" pool_bytes REGEX "^CONFIG_LV_MEM_SIZE=[0-9]+$")
    string(REGEX REPLACE "^CONFIG_LV_MEM_SIZE=" "" pool_bytes "${pool_bytes}")
    if (pool_bytes GREATER lvgl_pool_bytes)
        set(lvgl_pool_bytes "${pool_bytes}")
    endif ()
endforeach ()
target_compile_definitions(lvgl PRIVATE LV_MEM_SIZE=${lvgl_pool_bytes})
set(displays)
set(ui_variants)
foreach (variant ${variants})
    set(variant_sources)
    set(variant_includes)
    set(variant_definitions)
    set(variant_screen "${DISPLAY_DIR}/variants/${variant}/screen.cpp")
    include("${DISPLAY_DIR}/variants/${variant}/sources.cmake" OPTIONAL)
    add_library(${variant}-objects OBJECT
            remote/view.cpp
            "${variant_screen}"
            ${variant_sources})
    target_include_directories(${variant}-objects PUBLIC
            "${DISPLAY_DIR}/include" "${DISPLAY_DIR}/variants/${variant}" "${AIRGREP_DIR}"
            "${FIRMWARE_DIR}/components/daidalus" ${variant_includes})
    target_include_directories(${variant}-objects PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_definitions(${variant}-objects PUBLIC AIRGREP_DISPLAY="${variant}" LV_LVGL_H_INCLUDE_SIMPLE
            ${variant_definitions})
    target_compile_options(${variant}-objects PRIVATE ${warnings})
    set(generated ${variant_sources})
    list(FILTER generated INCLUDE REGEX "_gen\\.c$")
    set_source_files_properties(${generated} PROPERTIES COMPILE_OPTIONS "${generated_warnings}")
    set(generated ${variant_sources})
    list(FILTER generated INCLUDE REGEX "${not_hand_written}")
    set_source_files_properties(${generated} PROPERTIES SKIP_LINTING ON)
    target_link_libraries(${variant}-objects PUBLIC core lvgl)

    add_library(display-${variant} MODULE app/display.cpp)
    target_compile_options(display-${variant} PRIVATE ${warnings})
    target_link_libraries(display-${variant} PRIVATE ${variant}-objects)
    target_link_options(display-${variant} PRIVATE LINKER:-exported_symbol,_airgrep_display_get_api)
    set_target_properties(display-${variant} PROPERTIES
            PREFIX "" SUFFIX ".dylib"
            LIBRARY_OUTPUT_DIRECTORY "${APP_LIBRARIES}")
    list(APPEND displays display-${variant})
    if (variant_definitions)
        list(APPEND ui_variants ${variant})
    endif ()
endforeach ()

# The application: SwiftUI around the libraries above. It carries its icon, its credits and the
# partition table of the firmware it was built with, which says where an image is written.
# CMake copies no resources into the bundle of a Swift executable, so each has its own rule.
set(contents_dir "${CMAKE_CURRENT_BINARY_DIR}/${APP}.app/Contents")
set(resources_dir "${contents_dir}/Resources")
set(utility_bundle_id biz.paluch.airgrep.utility)
configure_file(app/Info.plist.in Info.plist)
set(icon "${resources_dir}/AppIcon.icns")
set(logo "${FIRMWARE_DIR}/../assets/logo-1280.png")
set(icon_maker "${CMAKE_CURRENT_BINARY_DIR}/icon")
add_custom_command(OUTPUT "${icon}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${resources_dir}"
        COMMAND xcrun swiftc -parse-as-library "${CMAKE_CURRENT_SOURCE_DIR}/app/icon.swift"
                "${CMAKE_CURRENT_SOURCE_DIR}/app/IconGrid.swift" -o "${icon_maker}"
        COMMAND "${icon_maker}" "${logo}" "${icon}"
        DEPENDS app/icon.swift app/IconGrid.swift "${logo}"
        VERBATIM)
set(resources "${icon}")
# Ninja needs a rule to restore the plist when the bundle is rebuilt.
add_custom_command(OUTPUT "${contents_dir}/Info.plist"
        COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_BINARY_DIR}/Info.plist" "${contents_dir}/Info.plist"
        DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
        VERBATIM)
list(APPEND resources "${contents_dir}/Info.plist")
set(time_zone_table "${FIRMWARE_DIR}/tzdb/build/tzdata.bin")
if (NOT EXISTS "${time_zone_table}")
    message(FATAL_ERROR "${time_zone_table} is missing. Build it in ../tzdb with: cmake --workflow --preset tzdata")
endif ()
set(copied "${CMAKE_CURRENT_SOURCE_DIR}/app/Credits.rtf" "${FIRMWARE_DIR}/partitions.csv" "${time_zone_table}"
        "${FIRMWARE_DIR}/../assets/word-pill.svg" "${CMAKE_CURRENT_SOURCE_DIR}/app/plug.svg")
foreach (resource ${copied})
    get_filename_component(name "${resource}" NAME)
    add_custom_command(OUTPUT "${resources_dir}/${name}"
            COMMAND "${CMAKE_COMMAND}" -E copy "${resource}" "${resources_dir}/${name}"
            DEPENDS "${resource}"
            VERBATIM)
    list(APPEND resources "${resources_dir}/${name}")
endforeach ()
add_custom_target(resources DEPENDS ${resources})
set(CMAKE_Swift_LANGUAGE_VERSION 6)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FIRMWARE_DIR}/sdkconfig.defaults")
file(STRINGS "${FIRMWARE_DIR}/sdkconfig.defaults" flash_megabytes REGEX "^CONFIG_ESPTOOLPY_FLASHSIZE_[0-9]+MB=y$")
string(REGEX REPLACE "[^0-9]" "" flash_megabytes "${flash_megabytes}")
set(flash_size_source "${CMAKE_CURRENT_BINARY_DIR}/FlashSize.swift")
file(CONFIGURE OUTPUT "${flash_size_source}" CONTENT "let firmwareFlashSize = ${flash_megabytes} * 1024 * 1024\n")
set(install_sources app/FlashUtil.swift app/SerialPort.swift app/TerminalText.swift "${flash_size_source}")
set(readout_sources app/Usage.swift app/Export.swift)
set(version_source "${CMAKE_CURRENT_BINARY_DIR}/Version.swift")
add_custom_target(utility-version
        COMMAND "${CMAKE_COMMAND}" "-Drelease=${PROJECT_VERSION}" "-Doutput=${version_source}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/app/version.cmake"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        BYPRODUCTS "${version_source}"
        VERBATIM)
add_executable(airgrep-utility MACOSX_BUNDLE
        "${version_source}"
        app/App.swift
        app/Devices.swift
        app/Session.swift
        app/Bridge.swift
        app/DeviceView.swift
        app/RemoteDisplay.swift
        app/DataWindow.swift
        app/Console.swift
        app/Buzzer.swift
        app/Maintenance.swift
        app/Installation.swift
        app/Presence.swift
        app/EmulatedConsole.swift
        app/Artwork.swift
        app/DockStatus.swift
        app/DockRipple.swift
        app/IconGrid.swift
        ${readout_sources}
        ${install_sources})
target_compile_options(airgrep-utility PRIVATE -parse-as-library)
target_compile_options(airgrep-utility PRIVATE -import-objc-header "${CMAKE_CURRENT_SOURCE_DIR}/app/bridge.h")
target_link_libraries(airgrep-utility PRIVATE core)
# The application loads the displays by name, so nothing but this says it needs them.
add_dependencies(airgrep-utility ${displays} resources utility-version)
set_target_properties(airgrep-utility PROPERTIES
        OUTPUT_NAME "${APP}"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${utility_bundle_id}"
        RUNTIME_OUTPUT_DIRECTORY "${APP_DIR}"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
        BUILD_RPATH "@executable_path/../Frameworks")

# The bundle is signed as a whole once all its parts are in it. macOS refuses a bundle whose
# signature covers the executable alone, and one that holds what the Swift compiler leaves beside
# an executable it builds.
# Sign each library before its dependents link against it.
foreach (library core ${displays})
    add_custom_command(TARGET ${library} POST_BUILD
            COMMAND codesign --force --sign - "$<TARGET_FILE:${library}>" VERBATIM)
endforeach ()
set(signature_files "${contents_dir}/_CodeSignature/CodeResources")
set(signed "${CMAKE_CURRENT_BINARY_DIR}/app.signed")
set(executable "$<TARGET_FILE:airgrep-utility>")
add_custom_command(OUTPUT "${signed}"
        BYPRODUCTS ${signature_files}
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "$<TARGET_FILE_DIR:airgrep-utility>/main.d" "${executable}.dSYM"
        COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:airgrep-utility>"
        COMMAND codesign --verify --deep --strict
                "-R=identifier \"${utility_bundle_id}\" and info[CFBundleIconFile] = \"AppIcon\""
                "$<TARGET_BUNDLE_DIR:airgrep-utility>"
        COMMAND "${CMAKE_COMMAND}" -E touch "${signed}"
        DEPENDS airgrep-utility core ${displays} ${resources} "${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
        VERBATIM)
add_custom_target(utility-macos ALL DEPENDS "${signed}")

# Installer disk image with Retina Cockpit Dark background and Applications link. Built on demand
# via utility-dmg (or the utility-macos-dmg preset) so regular dev builds stay fast.
set(dmg_background "${CMAKE_CURRENT_BINARY_DIR}/dmg-background.tiff")
# The window in points: its width and height, the centres of the two icons, and their size.
set(dmg_geometry 600 400 170 430 215 104)
set(logo_dark "${FIRMWARE_DIR}/../assets/logo-dark-1280.png")
add_custom_command(OUTPUT "${dmg_background}"
        COMMAND xcrun swift "${CMAKE_CURRENT_SOURCE_DIR}/app/dmg_background.swift" "${logo_dark}" "${dmg_background}"
                ${dmg_geometry}
        DEPENDS app/dmg_background.swift "${logo_dark}"
        VERBATIM)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(DMGBUILD_EXECUTABLE NAMES dmgbuild)
set(dmg_depends "${signed}" "${dmg_background}" "${icon}" app/dmg_settings.py)
if (DMGBUILD_EXECUTABLE)
    set(dmgbuild_cmd "${DMGBUILD_EXECUTABLE}")
else ()
    set(dmg_venv "${CMAKE_CURRENT_BINARY_DIR}/dmg-venv")
    set(dmgbuild_cmd "${dmg_venv}/bin/dmgbuild")
    add_custom_command(OUTPUT "${dmgbuild_cmd}"
            COMMAND "${Python3_EXECUTABLE}" -m venv "${dmg_venv}"
            COMMAND "${dmg_venv}/bin/pip" install --quiet dmgbuild
            VERBATIM)
    list(APPEND dmg_depends "${dmgbuild_cmd}")
endif ()
set(dmg_file "${CMAKE_CURRENT_BINARY_DIR}/airgrep-utility-${PROJECT_VERSION}.dmg")
add_custom_command(OUTPUT "${dmg_file}"
        COMMAND "${CMAKE_COMMAND}" -E rm -f "${dmg_file}"
        COMMAND "${dmgbuild_cmd}" -s "${CMAKE_CURRENT_SOURCE_DIR}/app/dmg_settings.py"
                -D "app=$<TARGET_BUNDLE_DIR:airgrep-utility>"
                -D "background=${dmg_background}"
                -D "icon=${icon}"
                -D "geometry=${dmg_geometry}"
                "${APP}" "${dmg_file}"
        DEPENDS ${dmg_depends}
        VERBATIM)
add_custom_target(utility-dmg DEPENDS "${dmg_file}")

# ctest -L picks a group: display, device and what tests/host/ names.
foreach (test device usb_layout remote remote_conflicts)
    add_executable(test_${test} test/test_${test}.cpp)
    target_compile_options(test_${test} PRIVATE ${warnings})
    target_link_libraries(test_${test} PRIVATE core)
    add_test(NAME ${test} COMMAND test_${test})
    set_tests_properties(${test} PROPERTIES LABELS device)
endforeach ()
# tools/airgrep.py reads the HELLO frame that the firmware's encoder writes.
add_executable(hello_frame test/hello_frame.cpp)
target_compile_options(hello_frame PRIVATE ${warnings})
target_link_libraries(hello_frame PRIVATE core)
add_test(NAME usb_layout_python COMMAND "${Python3_EXECUTABLE}" "${FIRMWARE_DIR}/tests/host/test_usb_layout.py")
set_tests_properties(usb_layout_python PROPERTIES LABELS device
        ENVIRONMENT "PYTHONPATH=${FIRMWARE_DIR}/tools;HELLO_FRAME=$<TARGET_FILE:hello_frame>")
add_executable(test_display_model test/test_display_model.cpp)
target_compile_options(test_display_model PRIVATE ${warnings})
target_link_libraries(test_display_model PRIVATE firmware)
add_test(NAME display_model COMMAND test_display_model)
set_tests_properties(display_model PROPERTIES LABELS display)
add_executable(test_install test/test_install.swift test/test_image.swift test/test_presence.swift test/test_readout.swift
        app/Maintenance.swift app/Presence.swift ${readout_sources} ${install_sources})
target_compile_options(test_install PRIVATE -parse-as-library)
target_compile_options(test_install PRIVATE -import-objc-header "${CMAKE_CURRENT_SOURCE_DIR}/app/bridge.h")
add_test(NAME install COMMAND test_install)
set_tests_properties(install PROPERTIES LABELS device)
add_executable(test_render test/render.cpp)
target_compile_options(test_render PRIVATE ${warnings})
target_link_libraries(test_render PRIVATE core)
target_compile_definitions(test_render PRIVATE AIRGREP_TIME_ZONE_TABLE="${time_zone_table}")
add_dependencies(test_render ${displays})
foreach (variant ${ui_variants})
    add_test(NAME screens-${variant} COMMAND "${FIRMWARE_DIR}/tools/check-screens.py" --display ${variant})
    set_tests_properties(screens-${variant} PROPERTIES LABELS display)
endforeach ()
add_test(NAME behaviour COMMAND "${FIRMWARE_DIR}/tools/check-behaviour.py")
set_tests_properties(behaviour PROPERTIES LABELS display)
add_executable(test_app test/test_app.cpp)
target_compile_options(test_app PRIVATE ${warnings})
target_link_libraries(test_app PRIVATE core)
target_compile_definitions(test_app PRIVATE AIRGREP_TIME_ZONE_TABLE="${time_zone_table}")
add_dependencies(test_app ${displays})
add_test(NAME app COMMAND test_app "$<TARGET_FILE:display-800x480-touch>")
set_tests_properties(app PROPERTIES LABELS display)
foreach (display IN LISTS displays)
    add_test(NAME abi-${display} COMMAND test_app "$<TARGET_FILE:${display}>" --abi)
    set_tests_properties(abi-${display} PROPERTIES LABELS display)
endforeach ()
# No object takes a touch from the target it lies in. The objects of a variant are linked in: a display library
# keeps its object tree to itself.
foreach (variant ${variants})
    add_executable(test_touch_${variant} test/test_touch.cpp app/display.cpp)
    target_compile_options(test_touch_${variant} PRIVATE ${warnings})
    target_link_libraries(test_touch_${variant} PRIVATE ${variant}-objects)
    target_compile_definitions(test_touch_${variant} PRIVATE AIRGREP_TIME_ZONE_TABLE="${time_zone_table}")
    add_test(NAME touch-${variant} COMMAND test_touch_${variant})
    set_tests_properties(touch-${variant} PROPERTIES LABELS display)
endforeach ()
foreach (variant ${variants})
    add_executable(test_dark_${variant} test/test_dark.cpp)
    target_compile_options(test_dark_${variant} PRIVATE ${warnings})
    target_link_libraries(test_dark_${variant} PRIVATE ${variant}-objects)
    add_test(NAME dark-${variant} COMMAND test_dark_${variant})
    set_tests_properties(dark-${variant} PROPERTIES LABELS display)
endforeach ()
# Where the radar puts tails, dots, sections, bands and labels: pixels only. Each part is built alone for each display
# that has the radar, with the sizes of that display. LVGL gives the point constants their header and is not called.
foreach (variant ${ui_variants})
    get_target_property(radar_sizes ${variant}-objects INTERFACE_COMPILE_DEFINITIONS)
    list(FILTER radar_sizes INCLUDE REGEX "^(AIRGREP_UI_COMPILE_TARGET=|LV_LVGL_H_INCLUDE_SIMPLE$)")
    foreach (part track sections bands labels grow)
        set(test test_radar_${part}_${variant})
        add_executable(${test} test/test_radar_${part}.cpp "${DISPLAY_DIR}/ui/widgets/radar/radar_${part}.c")
        target_include_directories(${test} PRIVATE "${DISPLAY_DIR}/include" "${DISPLAY_DIR}/ui" "${AIRGREP_DIR}"
                "${FIRMWARE_DIR}/components/daidalus")
        target_compile_definitions(${test} PRIVATE ${radar_sizes})
        target_compile_options(${test} PRIVATE ${warnings})
        target_link_libraries(${test} PRIVATE lvgl earth)
        add_test(NAME radar_${part}-${variant} COMMAND ${test})
        set_tests_properties(radar_${part}-${variant} PROPERTIES LABELS display)
    endforeach ()
endforeach ()
add_executable(test_conflict test/test_conflict.cpp)
target_include_directories(test_conflict PRIVATE "${AIRGREP_DIR}")
target_compile_options(test_conflict PRIVATE ${warnings})
target_link_libraries(test_conflict PRIVATE conflict)
add_test(NAME conflict COMMAND test_conflict)
set_tests_properties(conflict PROPERTIES LABELS display)
add_executable(test_conflict_monitor test/test_conflict_monitor.cpp "${FIRMWARE_DIR}/components/hwtest/scenario.cpp")
target_include_directories(test_conflict_monitor PRIVATE "${FIRMWARE_DIR}/components/hwtest/include")
target_compile_options(test_conflict_monitor PRIVATE ${warnings})
target_link_libraries(test_conflict_monitor PRIVATE firmware)
add_test(NAME conflict_monitor COMMAND test_conflict_monitor)
set_tests_properties(conflict_monitor PROPERTIES LABELS display)

# Formatting gates the build: every target waits for the check, LVGL and DAIDALUS included. It reads
# the C and C++ sources that the targets above name, so what is compiled is what is checked, and the
# headers of utility/, which no target names. The files of the Editor and of the build keep their
# own form, and so do DAIDALUS and the allocator of LVGL that each display builds.
find_program(CLANG_FORMAT_EXECUTABLE NAMES clang-format REQUIRED)
file(GLOB format_sources CONFIGURE_DEPENDS "*.h" "*.hpp" "app/*.h" "app/*.hpp" "device/*.hpp" "remote/*.hpp" "test/*.hpp")
get_property(targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach (target ${targets})
    get_target_property(sources ${target} SOURCES)
    if (sources)
        list(APPEND format_sources ${sources})
    endif ()
endforeach ()
set(format_checked)
foreach (source ${format_sources})
    cmake_path(ABSOLUTE_PATH source NORMALIZE)
    cmake_path(IS_PREFIX CMAKE_CURRENT_BINARY_DIR "${source}" built)
    if (source MATCHES "\\.(c|cpp|h|hpp)$" AND NOT built AND NOT source MATCHES "${not_hand_written}")
        list(APPEND format_checked "${source}")
    endif ()
endforeach ()
list(REMOVE_DUPLICATES format_checked)
add_custom_target(format-check
        COMMAND "${CLANG_FORMAT_EXECUTABLE}" --style=file --dry-run --Werror ${format_checked}
        WORKING_DIRECTORY "${FIRMWARE_DIR}"
        COMMENT "Checking C/C++ formatting"
        VERBATIM)
function(wait_for_format_check directory)
    get_property(targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach (target ${targets})
        get_target_property(type ${target} TYPE)
        if (NOT type STREQUAL "INTERFACE_LIBRARY" AND NOT target STREQUAL "format-check")
            add_dependencies(${target} format-check)
        endif ()
    endforeach ()
    get_property(subdirectories DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    foreach (subdirectory ${subdirectories})
        wait_for_format_check("${subdirectory}")
    endforeach ()
endfunction()
wait_for_format_check("${CMAKE_CURRENT_SOURCE_DIR}")
