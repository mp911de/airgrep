# What is checked on a computer without the ESP-IDF build: the firmware's tests that run on a
# computer, and the rules of the sources. utility/CMakeLists.txt takes this directory in, so its ctest
# runs these too. On its own, where the utility does not build:
#
#   cmake -S tests/host -B build/host -G Ninja && cmake --build build/host && ctest --test-dir build/host
cmake_minimum_required(VERSION 3.27)
project(airgrep-host LANGUAGES C CXX)
enable_testing()

get_filename_component(FIRMWARE "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

# Unity comes with the ESP-IDF, which has to be on this computer, not activated, or via UNITY_DIR.
if (DEFINED ENV{UNITY_DIR})
    set(unity_dir "$ENV{UNITY_DIR}")
else ()
    if (DEFINED ENV{IDF_PATH})
        set(idf "$ENV{IDF_PATH}")
    else ()
        set(idf "$ENV{HOME}/.espressif/v6.1/esp-idf")
    endif ()
    set(unity_dir "${idf}/components/unity/unity/src")
endif ()
if (NOT EXISTS "${unity_dir}/unity.c")
    message(FATAL_ERROR "No Unity in ${unity_dir}. Set IDF_PATH to the ESP-IDF or UNITY_DIR to Unity's src.")
endif ()
add_library(unity STATIC "${unity_dir}/unity.c")
target_include_directories(unity PUBLIC "${unity_dir}")
set_target_properties(unity PROPERTIES C_STANDARD 11)

# Within the utility build the utility adds the earth component.
if (PROJECT_IS_TOP_LEVEL)
    add_subdirectory("${FIRMWARE}/components/earth" earth)
endif ()

# A test of a firmware component as a program of this computer: the test file with the sources under
# test, and the include directories they need beyond the component's. All are relative to the component.
function(host_test component file)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "SOURCES;INCLUDES")
    cmake_path(GET file STEM name)
    string(REGEX REPLACE "^test_" "" name "${name}")
    list(TRANSFORM arg_SOURCES PREPEND "${FIRMWARE}/${component}/")
    list(TRANSFORM arg_INCLUDES PREPEND "${FIRMWARE}/${component}/")
    add_executable(firmware_${name} "${FIRMWARE}/${component}/test/${file}" ${arg_SOURCES})
    target_include_directories(firmware_${name} PRIVATE
            "${FIRMWARE}/${component}" "${FIRMWARE}/${component}/test" ${arg_INCLUDES})
    target_compile_options(firmware_${name} PRIVATE -Wall -Wshadow)
    target_link_libraries(firmware_${name} PRIVATE unity earth)
    set_target_properties(firmware_${name} PROPERTIES C_STANDARD 11 CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
    add_test(NAME firmware.${name} COMMAND firmware_${name})
    set_tests_properties(firmware.${name} PROPERTIES LABELS firmware)
endfunction()

function(airgrep_test file)
    cmake_parse_arguments(PARSE_ARGV 1 arg "DEVICE;HOST" "" "")
    if (NOT arg_DEVICE)
        host_test(components/airgrep "${file}" SOURCES ${arg_UNPARSED_ARGUMENTS})
    endif ()
endfunction()
include("${FIRMWARE}/components/airgrep/test/tests.cmake")
host_test(components/earth test_atmosphere.cpp INCLUDES ../airgrep/test)
host_test(components/earth test_great_circle.cpp INCLUDES ../airgrep/test)

host_test(main test_log_ring.c SOURCES log/log_ring.c INCLUDES log)
host_test(main test_task_stats.c SOURCES system/task_stats.c INCLUDES system)
host_test(main test_usb_protocol.cpp SOURCES usb/usb_protocol.cpp)
set(display_settings ../components/display/include ../components/daidalus ../components/airgrep)
host_test(main test_usb_commands.cpp SOURCES usb/usb_commands.cpp usb/usb_protocol.cpp INCLUDES ${display_settings})
host_test(main test_settings_store.cpp INCLUDES ${display_settings})
host_test(main test_device_clock.cpp SOURCES display/device_clock.cpp INCLUDES ${display_settings})
host_test(main test_render_stats.cpp SOURCES display/render_stats.cpp)


# The test build runs at boot every tag of its TEST_CASEs, and no other.
add_test(NAME firmware.tags COMMAND "${CMAKE_COMMAND}" "-DFIRMWARE=${FIRMWARE}" -P "${CMAKE_CURRENT_LIST_DIR}/tags.cmake")
# No hand-written source includes "../".
add_test(NAME firmware.includes
        COMMAND "${CMAKE_COMMAND}" "-DFIRMWARE=${FIRMWARE}" -P "${CMAKE_CURRENT_LIST_DIR}/includes.cmake")
set_tests_properties(firmware.tags firmware.includes PROPERTIES LABELS firmware)

# Ruff on the Python tools and ShellCheck on the shell scripts.
set(not_ours "/(build|daidalus|managed_components|venv)/")
file(GLOB_RECURSE scripts CONFIGURE_DEPENDS
        "${FIRMWARE}/main/*.sh" "${FIRMWARE}/components/*.sh" "${FIRMWARE}/tools/*.sh" "${FIRMWARE}/utility/*.sh"
        "${FIRMWARE}/tzdb/*.sh")
list(FILTER scripts EXCLUDE REGEX "${not_ours}")
add_test(NAME lint.ruff
        COMMAND ruff check --no-cache --select F --extend-exclude "build,managed_components,cmake-build-*,venv"
                main components tools utility tzdb
        WORKING_DIRECTORY "${FIRMWARE}")
add_test(NAME lint.shellcheck COMMAND shellcheck ${scripts})
set_tests_properties(lint.ruff lint.shellcheck PROPERTIES LABELS lint)

# A README names files. One that names what is not there is no longer kept.
add_test(NAME docs.paths COMMAND "${FIRMWARE}/../tools/check-docs.py")
set_tests_properties(docs.paths PROPERTIES LABELS docs)
