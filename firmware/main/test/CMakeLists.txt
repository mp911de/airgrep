idf_component_register(SRCS "test_log_ring.c" "test_task_stats.c" "test_usb_protocol.cpp" "test_usb_commands.cpp"
        "test_settings_store.cpp" "test_pressure_setting.cpp"
        PRIV_INCLUDE_DIRS "../../components/display/include" "../../components/daidalus"
        PRIV_REQUIRES unity main airgrep)
