# Open issues

Open work only, ordered by what blocks the next step. The design itself is described in [specs.adoc](specs.adoc), [mechanical.md](mechanical.md) and [interfaces.md](interfaces.md); closed items are in git.

The carrier board is assembled. The display and the ADSBee have arrived.

## Before ordering the board

- [ ] **Reverse-polarity protection at J11.**
- [x] **USB-C current detection, TI carrier.** Implement `CONTROL1.ENABLE`, CC advertisement handling and conservative fallback in firmware. Verify dead-battery attachment and current limiting with weak sources. 5 V only, no PD negotiation.
- [x] **USB unplug, bench check.** Q12 holds U14 off while the POWER slider is on, so in normal operation the display runs from U12 only and an unplug causes no handover. C51 and C52 (2 x 22 µF on ESP_5V, behind JP1 at the display input) hold the feed when a handover does happen (slider switched with USB present). Bench: unplug and replug USB under load with the slider on, scope ESP_5V and RAIL_5V; ESP and ADSBee must not reset.
- [ ] **FLARM interference.** Measure receiver desense and converter coupling at 868 MHz. Use `hardware/sim/emi/results_ti.md` for model assumptions; calculated margins are not measured sensitivity.

## Assumptions to measure

The simulations rest on these. Each one changes a result if it is far off.

- [ ] **Converter noise in the receiver bands.** Measure the ADSBee noise floor with each converter on and off, then evaluate the optional R39/C36 snubber. Use actual results to decide on shielding or layout changes; candidate EMI reports do not describe the fitted board.
- [ ] **Charger and boost temperature** at the intended load, in the enclosure, with the heatsink on U4 (thermocouple on the sink base). Compare against `hardware/sim/heat/ti/results.md`.

## Bench tests at bring-up

- [x] **SW4 system reset.** Implement and read back SFET_PRESENT at startup. With battery only and with USB connected, hold SW4 past the typical 10 s trigger and scope VSYS, both 5 V module rails and ESP_3V3. Verify they fall below each device's POR threshold before restart, at minimum load and with the real module capacitors. Test both POWER slider positions. Charger and MAX17048 are outside reset coverage. Confirm the stock 6 mm button fits the 6.5 x 4.5 mm footprint before fabrication.

- [x] **Before first power-up.**
    - Inspect the U6 and U7 solder joints. The exposed pads have unfilled thermal vias next to the paste windows.
    - Confirm the pack lead polarity at J11 (pin 1, square pad, is plus).

- [x] **Charger, carrier-ti-charger (BQ25798).**
    - Default mode after power-on: 1 A, STAT low, 12 h timer. Then I2C at 0x6B: ICHG 1.8 A, TREG 100 °C, WD_RST every 20 s; pull the host and confirm the fallback to 1 A after 40 s (WD_STAT).
    - D+/D- detection with a USB-A DCP, a PC port, a C-to-C cable from a PD adapter (expect "unknown adapter", 3 A, seted to 1.5 A by ILIM_HIZ) and an Apple adapter.
    - Dead-battery attach to a Type-C source, U15 unpowered.
    - Weak source: a current-limited 5 V supply, VINDPM holds VBUS.
    - TDIE, IBAT and VBAT over the ADC against a thermocouple and a meter; the TREG loop holding 100 °C in the closed case.
    - TS transitions at J12 (2.7 / 8.5 / 31.8 / 42.6 °C nominal), NTC open and shorted, thermostat trip to CE.
    - Red LED with USB present, green LED on STAT.
    - Conducted emission at 750 kHz with the real adapter. 1.5 MHz needs L1 = 1 µH and is not an option on this board.

- [ ] **Firmware on the device.** Software is in place, see [firmware-plan.md](firmware-plan.md).
    - On-device Unity tests and the HWTEST run.
    - Boot with PSRAM enabled.
    - `logs debug i2c` shows only i2c lines at debug, prompt clean afterwards.
    - `reboot` message reaches the terminal, the USB link stays connected across the restart.
    - `beep --sweep` audible, the mute slider silences `beep --short`.
    - Gauge readout, traffic input, buzzer PWM, the U13 poll and startup mute.
    - BMP580 polled initialization with INT unconnected.
    - ADSBee UART console with the display: Wi-Fi control, CRC and parity error recovery, dense-traffic throughput.
    - ADSBee GNSS UART: cold start, disable and re-enable, host reset. No backfeed.
    - FLARM 868 MHz reception on the ADSBee.

- [ ] **Thermal cut-off.**
    - Sweep the resistance at J12 through all TS transitions.
    - NTC open and shorted.
    - Thermostat trip.
    - Switch off with USB present; no backfeed.

- [ ] **5 V rail.** Start-up, load steps between 0.1 and 0.8 A and between 0.8 and 1 A at the module terminals, boost ripple. Compare against `hardware/sim/power/results_ti.md`.

- [ ] **Undervoltage.** Discharge to cut-off under load. The latch must hold the system off while the battery voltage recovers. Clear it with the slider and with USB. Measure the latched current (about 60 µA expected).

- [x] **Physical controls.** Verify U13 address 0x20 alongside all other I2C devices, 400 kHz bus rise time, both slider positions, startup silence, debounce, last-known-state behavior on a disconnected expander, and Wi-Fi command acknowledgment. Check J10 pins 2-4 as display-control outputs with pin 1 GND. Measure added current; the budget is an estimate.

- [x] **GNSS reception next to the charger.** Read the current U16-to-converter separation from the PCB. Compare reception with and without charging, and with SW5 on and off with each antenna type.

- [ ] **Battery detection.** Four places decide whether a pack is present, each with its own value: a VBAT drop above 1500 mV between charging and charging disabled (`charger/bq25798_i2c.cpp`), VBAT at or above 3000 mV without VBUS (`charger/bq25798_i2c.hpp`), a gauge reading at or above 2.5 V (`battery/max17048_i2c.hpp`) and VBAT below 2600 mV (`system/charge_rules.cpp`). Without a pack BAT falls to about 2.5 V once charging stops (BQ25798 data sheet 7.3.8). Measure what the charger and the gauge report with a pack, without a pack, and with a deeply discharged pack, with and without USB, then decide presence from their combined readings in one place.

- [ ] **Loop stack.** The loop stack is 16 KB from a static analysis of the S3 image (deepest path about 10.4 KB, DAIDALUS error formatting up to 13.4 KB), with 153 indirect calls unresolved. Run traffic with conflicts and recovery Bands for a while, then read the minimum free stack in `conflicts` and `tasks`.

- [ ] **FLARM altitude as barometric altitude.** ADS-B Targets report pressure altitude, FLARM Targets only GNSS height above the WGS84 ellipsoid, and DAIDALUS takes one altitude per aircraft. Normalize FLARM altitudes into barometric altimetry with the own barometer, so every Target and the own ship are compared in pressure altitude.

- [ ] **Conflict alert sound.** The device warns of a conflict on the screen only. The buzzer plays chimes and the console beep, nothing sounds for an advisory or an alert. Decide on patterns per level, their timing, and how a muted Target and the mute slider silence them.

- [ ] **Shutdown sound on battery.** Mark reports that switching the POWER slider off on battery alone browns the ESP out before the shutdown sound plays. The slider removes the 5 V rail, so the ESP learns of the switch-off from the event that takes its supply. With USB present the ESP stays powered and the sound plays. No approach chosen yet.


### Firmware checks on the board

Each check decides whether a workaround in the firmware stays. Paths are relative to `firmware/`.

- [ ] **S3 clock from reset.** Set `CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_80` and measure the boot time, the run time of the unit-test image and the frame time of the render study at 80 MHz against today's 240 MHz start. If they are acceptable, `AIRGREP_CPU_MHZ` and its `esp_pm_configure` call go (`components/airgrep/Kconfig`, `sdkconfig.board.s3`).
- [ ] **ADSBee init command.** Send one empty line and then the init command once, and check on the ADSBee console that the init takes effect after every power-up and host reset. Today the command is sent twice 100 ms apart (`components/airgrep/adsbee/adsbee_link.hpp`).
- [ ] **Charge control mode change.** Run a device test that starts charge control, waits for its 2 s periodic run on the real charger, switches to MANUAL and checks that the AUTO decision is cleared, or delete the test (`components/airgrep/test/test_charge_control.cpp`).
- [ ] **S3 wedge fill.** Measure the frame time of the radar with conflict wedges on the S3 with LVGL's own blend and with the private blend path. If LVGL's blend is fast enough, `radar_wedge_blend.c`, `radar_wedge_pie.S` and the `lv_draw_sw_blend` rename go (`components/display/ui/widgets/radar/`, `CMakeLists.txt`).
- [ ] **Covered Home.** Measure the frame time with a page open over Home with and without `page_moved()` and `home_draw_main()`. If LVGL skips what the opaque page covers fast enough, both go (`components/display/ui/screen.cpp`).
- [ ] **LVGL memory from PSRAM.** Switch to `CONFIG_LV_USE_CLIB_MALLOC` with malloc from PSRAM and measure the free heap and the frame time with up to 508 symbol masks. If it holds, `ui/psram.lf` goes and the symbol atlas and the recovery spokes use `lv_malloc` and `lv_draw_buf_create` (`components/display/ui/sources.cmake`, `components/display/ui/widgets/radar/radar_symbol_atlas.c`).
- [ ] **Radar dots.** Measure the frame time with each dot drawn by `lv_draw_rect` and `LV_RADIUS_CIRCLE`, up to 160 a frame. If it holds, the two typed-in alpha masks go (`components/display/ui/widgets/radar/radar.c`). The renders change.
- [ ] **Radar grid.** Measure the frame time on the S3 and the P4 of the sparse grid against `lv_draw_image` of an A8 mask and against plain arcs and lines. If one of these holds, the sparse grid and its reads of private LVGL draw state go (`components/display/ui/widgets/radar/radar_grid.c`, `radar_grid.h`).
- [ ] **Label placement on the S3.** Measure the time of the label placement with the scalar path alone against `radar_labels_s3.S`. If the scalar path holds, the assembly goes (`components/display/ui/widgets/radar/radar_labels.c`).
- [ ] **Recovery outline.** Measure the frame time with the outline mask drawn once and clipped by LVGL against the up to 64 clipped pieces that write `layer->_clip_area` (`components/display/ui/widgets/radar/radar_recovery.c`).
- [ ] **Own console REPL.** Replace the IDF REPL with an own loop of linenoise and `esp_console_run` and check the prompt with `idf.py monitor` on UART, USB Serial/JTAG and the CDC console. If it works, the wraps of `linenoiseProbe` and `esp_stdio_install_io_driver`, the task name compare and the `clearerr` calls go (`main/CMakeLists.txt`, `main/usb/usb_console.cpp`).
- [ ] **Panel MCU power-up.** Log at which of the 20 probes the panel MCU of the Touch Display 2 answers after power-up, and state that time or remove the loop (`main/display/rpi_touch_display_2.cpp`).
- [ ] **Own USB device descriptor.** Write the device descriptor from `AIRGREP_USB_VENDOR` and `AIRGREP_USB_PRODUCT` and check what the host enumerates. Then the four `CONFIG_TINYUSB_DESC_*` lines go (`sdkconfig.defaults`, `main/usb/usb_device.cpp`).
- [ ] **Test build with the watchdog on.** End the test build after the tagged run without `unity_run_menu()` and check that the task watchdog does not fire (`sdkconfig.test`, `main/test_main.c`).
- [ ] **Console reopen in the Utility.** Close the serial port explicitly with a lock in `SerialPort` and reconnect a P4 bridge several times while it writes. If no write fails, the release order goes (`utility/app/Console.swift`).
- [ ] **Flash wait without TinyUSB.** Flash an image without TinyUSB with `tools/airgrep.py flash` and check whether the USB Serial/JTAG console it brings up can be told from the ROM port that esptool's hard reset removes, by a console kind the image would carry beside its board name. If it can, `flash` waits for that one port and the 3 s rule after the reset goes (`tools/airgrep.py`).


## Hardware Rev 2

- [ ] Refine slider posisions (mechanical, firmware stays as-is)
    wifi up: wifi on
    
    mute slider up: sound
    mute slider down: muted
    
    invert on/off direction
    on off right: on
    on off left: off (charger mode)

- [ ] Correct BT1 coin-cell holder polarity The PCB connects BT1 pad 1 to GNSS_CELL and pad 2 to GND, but the BS-CR2032-8 holder's positive side contact is connected to GND.
- [ ] Reduce GNSS PPS LED brightness
- [ ] ESP32 loses briefly power during charger mode -> ON because of voltage drop on +5V because of inductor and buck pre-loading and PMID switching off. Q12 disables U14, and the ESP32 display switches to the main 5 V rail through U12. We would want to 
- [ ] think about USB PD and how to make the chips safer in that regard so that we always ensure 5v and do not fry our chips in case we would see 12v. LDO to the rescue?
- MCU: P4 vs S31?
- Display: 800x480 vs DSI?
- ADSBee: m1421?