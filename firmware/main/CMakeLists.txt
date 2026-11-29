idf_build_get_property(test AIRGREP_TEST)
set(usb_sources "usb/usb_device.cpp" "usb/usb_protocol.cpp" "usb/usb_console.cpp")
if(CONFIG_AIRGREP_USB_SERVICE_COMMANDS)
    list(APPEND usb_sources "usb/usb_commands.cpp" "usb/usb_components.cpp")
endif()
set(console_sources "console.c" "commands/cmd_uptime.cpp" "commands/cmd_tasks.c" "system/task_stats.c"
        "commands/cmd_reboot.c" "commands/cmd_logs.c" "log/log_ring.c" "log/log_session.c")
if(CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH)
    list(APPEND console_sources "commands/cmd_panic.c")
endif()
if (test)
    idf_component_register(SRCS "test_main.c" "log/log_ring.c" "system/task_stats.c" "usb/usb_protocol.cpp"
            "usb/usb_commands.cpp"
            INCLUDE_DIRS "." "log" "commands" "system"
            PRIV_REQUIRES unity airgrep)
else ()
    set(display_sources)
    if(CONFIG_AIRGREP_DISPLAY)
        list(APPEND display_sources "daidalus/detection.cpp" "display/display_model.cpp" "daidalus/monitor.cpp" "daidalus/scheduler.cpp"
                "display/settings_adapter.cpp")
    endif()
    if (IDF_TARGET STREQUAL "esp32p4")
        set(display_panel_sources "display/rpi_touch_display_2.cpp" "display/device_model.cpp"
                "display/device_clock.cpp")
        set(display_panel_requires esp_lcd esp_driver_i2c esp_driver_ppa)
        if(CONFIG_AIRGREP_DISPLAY_DEBUG)
            list(APPEND display_panel_sources "display/render_monitor.cpp" "display/render_stats.cpp")
        endif()
    else()
        set(display_panel_sources "display/no_display_panel.cpp")
    endif()
    idf_component_register(SRCS "main.cpp" "banner.c" ${console_sources} "commands/cmd_exp.cpp"
            "commands/cmd_charger.cpp" "commands/cmd_battery_level.cpp" "commands/cmd_baro.cpp"
            "commands/cmd_fusb.cpp" "commands/cmd_beep.cpp" "commands/cmd_adsbee.cpp" "commands/cmd_gnss.cpp" "commands/cmd_clock.cpp" "commands/cmd_settings.cpp" "commands/cmd_wifi.cpp" "commands/cmd_traffic.cpp"
            "commands/cmd_hwtest.cpp" "commands/cmd_conflicts.cpp" "commands/cmd_hello.cpp" "commands/cmd_prepare_firmware_upgrade.cpp" "system/download_mode.cpp" "commands/command_status.cpp"
            ${usb_sources} ${display_sources} ${display_panel_sources}
            INCLUDE_DIRS "." "log" "commands" "system"
            PRIV_REQUIRES airgrep earth loop hwtest display daidalus console esp_timer esp_driver_gpio
            esp_tinyusb esp_pm esp_app_format esp_hw_support espcoredump esp_partition ${display_panel_requires})
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AIRGREP_HAS_DISPLAY=$<BOOL:${CONFIG_AIRGREP_DISPLAY}>)
endif ()
if(CONFIG_TINYUSB_CDC_ENABLED AND NOT test)
    # Wraps the console's terminal probe. Verified on ESP-IDF v6.1, re-check on upgrades.
    # IDF 6.1's stdio REPL otherwise installs a built-in console driver.
    target_link_options(${COMPONENT_LIB} INTERFACE "LINKER:--wrap=linenoiseProbe"
            "LINKER:--wrap=esp_stdio_install_io_driver")
endif()
