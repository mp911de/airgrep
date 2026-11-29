# The LVGL Pro project in this directory and screen.cpp, which shows a ViewState with it, for one display. A variant sets ui_display to its directory name and
# ui_target to its target in ui/project.xml, then includes this file. A build holds the fonts, the images and the
# sizes of that target and of no other.
set(ui "${CMAKE_CURRENT_LIST_DIR}")
set(tools "${ui}/../../../tools")
set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated/${ui_display}")
set(LV_EDITOR_PROJECT_SOURCES)
include("${ui}/file_list_gen.cmake")
# What the Editor does not list: sources without an XML of their own.
include("${ui}/user_config.cmake")
# Fonts and images come from the blocks of this target in globals.xml. The Editor's list knows no target, and the
# images it writes on export are not in the repo.
list(FILTER LV_EDITOR_PROJECT_SOURCES EXCLUDE REGEX "/(fonts|images)/[^/]+_data\\.c$")
set(image_tool "${tools}/png2lvgl_c_data.py")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ui}/globals.xml")
file(STRINGS "${ui}/globals.xml" asset_lines REGEX "<(/?(fonts|images)[ >]|bin |data )" ENCODING UTF-8)
set(block_targets)
set(fonts)
set(images)
foreach (line IN LISTS asset_lines)
    if (line MATCHES "<(fonts|images)( if_target=\"([^\"]+)\")?>")
        if (NOT CMAKE_MATCH_3)
            message(FATAL_ERROR "ui/globals.xml has a <${CMAKE_MATCH_1}> block without if_target. Every display would link it.")
        endif ()
        string(REPLACE "|" ";" block_targets "${CMAKE_MATCH_3}")
    elseif (line MATCHES "</(fonts|images)>")
        set(block_targets)
    elseif (NOT ui_target IN_LIST block_targets)
        continue()
    elseif (line MATCHES "<bin ")
        # The LVGL data of a font lies beside its TTF, as fonts/tabular.py writes it.
        if (NOT line MATCHES " name=\"([^\"]+)\".* src_path=\"([^\"]+)/[^/\"]+\"")
            message(FATAL_ERROR "ui/globals.xml has a font without name and src_path: ${line}")
        endif ()
        list(APPEND fonts "${ui}/${CMAKE_MATCH_2}/${CMAKE_MATCH_1}_data.c")
    else ()
        if (NOT line MATCHES "name=\"([^\"]+)\" src_path=\"([^\"]+)\" color_format=\"a8\"")
            message(FATAL_ERROR "ui/globals.xml has an image that tools/png2lvgl_c_data.py cannot make: ${line}")
        endif ()
        set(image "${generated}/images/${CMAKE_MATCH_1}_data.c")
        set(png "${ui}/${CMAKE_MATCH_2}")
        add_custom_command(OUTPUT "${image}"
                COMMAND python3 "${image_tool}" "${png}" "${image}"
                DEPENDS "${image_tool}" "${png}"
                VERBATIM)
        list(APPEND images "${image}")
    endif ()
endforeach ()
if (NOT fonts OR NOT images)
    message(FATAL_ERROR "ui/globals.xml has no fonts or no images for the target ${ui_target}")
endif ()
set(greetings "${generated}/greetings.hpp")
set(greetings_tool "${tools}/generate-greetings.py")
set(greetings_catalog "${ui}/../greetings.json")
# Room for a greeting in characters, on the narrowest stage: a line of 736 points, 800 less 32 at each side. A
# character of font_data takes 16 points in running text. A callsign takes up to 8 characters of 30 points, the widest.
set(greeting_longest 46)
set(greeting_longest_named 31)
add_custom_command(OUTPUT "${greetings}"
        COMMAND python3 "${greetings_tool}" "${greetings_catalog}" "${greetings}"
                --longest ${greeting_longest} --longest-named ${greeting_longest_named}
        DEPENDS "${greetings_tool}" "${greetings_catalog}"
        VERBATIM)
set(variant_screen "${ui}/screen.cpp")
set(variant_sources ${LV_EDITOR_PROJECT_SOURCES} ${fonts} ${images} "${greetings}")
if(CONFIG_IDF_TARGET_ESP32S3)
    list(APPEND variant_sources
            "${ui}/widgets/radar/radar_labels_s3.S"
            "${ui}/widgets/radar/radar_wedge_blend.c"
            "${ui}/widgets/radar/radar_wedge_pie.S")
endif()
set(variant_includes "${ui}" "${generated}")
# The pool of LVGL's own allocator lies in PSRAM: internal RAM does not hold it.
set(variant_linker_fragments "${ui}/psram.lf")
string(TOUPPER "${ui_target}" ui_target_macro)
set(variant_definitions "AIRGREP_UI_COMPILE_TARGET=AIRGREP_UI_TARGET_${ui_target_macro}")
