---
status: accepted
---
# Build the same display on the device and host

Select one display variant per firmware build. Resolve component requirements before sdkconfig or cache settings are available, and select the variant sources afterwards. Compile the board identity into every image so installers can check it before writing. Use the same UI sources on the host. Size the host LVGL pool for the largest configured variant.

Keep project warnings on hand-written sources. Generated Editor declarations can be unused and its templates convert pointers to integers. Third-party sources retain their own warning and formatting policies. Host clang lacks the Xtensa target headers. Use the firmware toolchain for target diagnostics and use each compilation database for its matching standard library.

Run the host checks before activating ESP-IDF, which changes the compiler and Python on PATH. The Utility loads display libraries by name, so declare its build dependencies explicitly and sign the macOS bundle after all libraries are inside. Identify each release build by its commit even when it carries a tag.

Keep the full PSRAM test in the hardware-test profile. It added 730 ms per normal boot for 8 MB. Run benchmarks on one core at low priority, yield within the task watchdog interval and exclude warm-up and rest from timings. Count completed draws because an idle display can run its refresh timer without drawing.

The conflict engine uses single precision and needs exceptions to report failures. A headless image omits it. Count the memory traffic of both cores in hardware benchmarks because they share the cache interface. Use the same encounter for successive benchmark steps and let the task watchdog run between steps. Build direct glyph drawing only for an upright static A8 bitmap handled by the software callback. A custom draw unit may require scratch storage for the same glyph.

Keep the designed glyph advances even when the screen uses a different drawing weight, so a line fits its layout. Omit variable font timestamps so the same source produces the same file.

ESP-IDF emits declarations inside TEST_CASE and ESP_ERROR_CHECK. Limit pointer const analysis and exempt the macro's esp_err_t temporary. Allow positive integer literals in bit shifts. IDF reads the application version at configure time and its field holds 32 bytes. Put the board descriptor after esp_app_desc_t in the first image segment. The S3 conflict engine outgrew a 16 KB instruction cache.

Select UI fonts and images from the target in globals.xml because the Editor's source list lacks a target. Optimize the host UI for software rendering. Add a Ninja rule to restore the plist when rebuilding the bundle. Keep the host benchmark scene fixed while measuring, and let each simulated maneuver own a distinct aircraft so the end of one encounter does not jump to the start of another.
