# One display variant per build, the directory in variants/ that CONFIG_AIRGREP_DISPLAY names.
# Requirements cannot depend on sdkconfig, the sources can: without a variant this
# component is empty. LVGL is a dependency of every build, so that no build removes what
# another one downloaded. Without a variant it compiles and the linker leaves it out.
if (CONFIG_AIRGREP_DISPLAY)
    set(variant "variants/${CONFIG_AIRGREP_DISPLAY}")
    if (NOT IS_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/${variant}")
        message(FATAL_ERROR "CONFIG_AIRGREP_DISPLAY names no directory in components/display/variants")
    endif ()
    # A variant has a screen.cpp of its own, or its sources.cmake names the one it shares.
    set(variant_screen "${variant}/screen.cpp")
    include("${CMAKE_CURRENT_LIST_DIR}/${variant}/sources.cmake" OPTIONAL)
    set(srcs "${variant_screen}" ${variant_sources})
    set(includes "include" "${variant}")
    if (CONFIG_LV_USE_BUILTIN_MALLOC)
        set(linker_fragments ${variant_linker_fragments})
    endif ()
endif ()
# The ViewState speaks of conflicts in the terms of the conflict engine, the daidalus component, and of traffic, GNSS and
# the battery in the terms of the airgrep component. The private LVGL headers that the widgets include name the PPA
# driver and esp_cache.h of esp_mm.
idf_component_register(SRCS ${srcs} INCLUDE_DIRS ${includes} REQUIRES daidalus airgrep
        esp_driver_ppa esp_mm PRIV_REQUIRES earth
        LDFRAGMENTS ${linker_fragments})
if (variant_sources)
    target_include_directories(${COMPONENT_LIB} PRIVATE ${variant_includes})
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LV_LVGL_H_INCLUDE_SIMPLE ${variant_definitions})
    # The project prepares LVGL for the user interface in ui/: the LVGL library does not exist yet at this point.
    set_target_properties(${COMPONENT_LIB} PROPERTIES AIRGREP_LVGL_UI ON)
endif ()
