# The software the device ships and its notices: writes licenses.hpp into the directory from
# components/display/licenses/licenses.hpp.in, the notice files beside it and the licence of LVGL in lvgl_dir.
function(airgrep_licenses directory lvgl_dir)
    set(licenses "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../components/display/licenses")
    foreach(notice IN ITEMS "LVGL_NOTICE=${lvgl_dir}/LICENCE.txt" "APACHE_NOTICE=${licenses}/notices/Apache-2.0.txt"
            "FREERTOS_NOTICE=${licenses}/notices/FreeRTOS-MIT.txt" "TINYUSB_NOTICE=${licenses}/notices/TinyUSB-MIT.txt"
            "DAIDALUS_NOTICE=${licenses}/notices/DAIDALUS2-NOSA.txt" "ADSBEE_NOTICE=${licenses}/notices/ADSBee-GPL-3.0.txt")
        string(REGEX MATCH "^([A-Z_]+)=(.*)$" notice "${notice}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_MATCH_2}")
        file(READ "${CMAKE_MATCH_2}" ${CMAKE_MATCH_1})
    endforeach()
    configure_file("${licenses}/licenses.hpp.in" "${directory}/licenses.hpp" @ONLY)
endfunction()
