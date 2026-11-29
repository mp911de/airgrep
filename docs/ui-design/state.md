# State of the user interface design

## What the sketch is and is not

- It is HTML and CSS, not LVGL. It shows layout, colour and proportion. It says nothing about LVGL rendering quality or frame rate on the ESP32-S3.
- Data is simulated. The QR code is real: it holds the join string of the sample network, with the modules LVGL draws for it.
- The typeface is Inter, taken from the fonts installed on the Mac.
- Checked: every screen renders at 800x480 and at 1280x720 in both themes from this directory. Not checked: anything on a panel itself.

## Decisions that hold

- The device sits in a cockpit. The 800x480 display is for situational awareness. Smaller displays show battery, GPS and status only. An EFB gets the data over GDL90.
- Every proposal is tested against one question: does it add to an intuitive, calm display that needs no thought, or does it take away from it.
- A pilot has no attention to spare. No confirmations, no messages to read, nothing to learn.
- The layout never changes, not even in an alert.
- Shape is the kind of target, colour is the attention level.
- iOS 12 flat look, Inter, light and dark theme from one set of tokens.
- Flat navigation: two pages, each reached by tapping its own half of the status header.
- A traffic row swipes left for Mute and right for Own ship. Tables and pages scroll.
- One sketch draws every display. A screen is laid out in points, 480 high, and a display draws a point with its own number of pixels: 1 on the 4.3 inch panel, 1.5 on the Raspberry Pi Touch Display 2. See Size in [design-language.md](design-language.md).
- Everything lies on whole pixels, in the sketch as on the display. Fonts and symbols are made per display for its exact pixels and are never scaled. The sketch and the display read the same font files and the same bitmaps, so `firmware/tools/check-screens.py` compares every screen at 99.9 % with no exception.
- The antenna and fault symbols of the header, `gps_antenna` and `gps_fault`, stay as they are. Simpler drawings were tried and rejected: they told other stories and broke the family.
- A muted row is grey as a whole, the word in its source pill too. The pill keeps its fill.
- Text has two weights. The weight axis draws 500 at 550 and 600 at 650 on every display.
- Brightness is a stepper of ten steps with Auto brightness as a switch above it, on System under Theme. No slider. By hand a step is a level, in automatic it bends the curve and step 5 leaves it as it is. The curves are in `../brightness-curves.html`.
- The backlight of the Touch Display 2 takes 31 duty values, too few for ten even steps of luminance. Its ten steps by hand are a fixed table, `kManualDuty` in `firmware/main/display/rpi_touch_display_2.cpp`, set by hand from measurement. Automatic runs between a configured dimmest value and the panel's brightest.
- Touch zones are part of the sketch as a hidden layer. Radar buttons and stepper buttons have zones larger than what is drawn. See Touch zones in [interaction.md](interaction.md).
- The outer ring is the boundary. The table lists the Targets inside it, then below a band up to 10 Targets beyond it, relevant or not. The radar marks where relevant traffic lies beyond the ring with sections on the outer ring.

## Open

- **Design tool.** Screens are authored in LVGL Pro XML. Mark has the Community licence, which has no CLI, so an agent cannot validate, export or screenshot XML.
- **Generated C written by hand.** The brightness rows, the stepper, the scroll indicators, the hairlines that take no room and the header offsets were written into the `*_gen.c` files by hand, in the shape the Editor produces. No export from the Editor has confirmed them. The next export shows whether XML and C agree.
- **Backlight of the Touch Display 2.** Whether a duty value is linear in luminance is not measured, and neither is what the lowest value, 1 of 31, looks like on the panel. The table of steps assumes both are fine.
- **Touch Display 2 on the device.** Built: the sketch, the fonts, the symbols, the LVGL variant `rpi-1280x720-touch` and the firmware image of the preset `p4+rpi-1280x720-touch`, which holds the fonts and images of this display alone. The simulator draws every screen at 1280x720, and `firmware/tools/check-screens.py --display rpi-1280x720-touch` compares every design picture with it at 99.9 %, as it does at 800x480. Not checked: anything on the board. The image was never flashed, so the speed of the radar and every screen on the panel itself are open.
- **Touch Display 2, three differences left.** Each is below what the check counts. The charge in charger mode stands one pixel higher in the design than on the display: the line of its font is odd there, 137 pixels, and the display puts it on the lower pixel. On the busy Home, screen 19, one label of 30 takes another place on the display. The track tick is 3 pixels wide around a pixel boundary: the design draws it at its true place, the display on three whole columns.
- **SF Symbols.** Most status symbols are drawn from Apple's SF Symbols, and the two words of the logo are outlines of Helvetica Neue. The licence of both for this use is not verified.
- **Yellow on white.** The advisory target on the light radar is weak. The yellow table row is fine. Mark chose yellow, to be judged on the panel.
- **Legibility.** Mark reduced the data size from 44 px to 30 px because the table looked heavy. 30 px digits are about 2.6 mm tall, roughly 15 arcminutes at 60 cm. The 20 arcminute rule was quoted from memory and not checked against a source.
- **FLARM against ADS-B.** The FLARM pill is light blue, the others grey. The final tint is to be decided in context.
- **Signal bars.** Four levels from the highest C/N0. The thresholds are not defined.
- **No GPS fix.** The sketch keeps relative altitude and blanks bearing and distance. That assumes own altitude comes from the barometer. Not confirmed.
- **Health.** Designed, see Health in [design-language.md](design-language.md) and screen 20. A yellow state on the light theme is as weak as the yellow target.
- **Battery below 20 %.** The rule is red icon and red percentage. Only the icon is drawn, in the legend.
- **Theme switch.** A Light and Dark control sits on the System page. Switching by time of day was mentioned and not decided.
- **Airliner as a kind.** The sketch draws airline callsigns with the airliner shape. Which data separates light aircraft from airliners is not defined, the ADS-B emitter category is the candidate.
- **Frame rate.** A full-width slide at 800x480 on an ESP32-S3 is not measured. No panel driver exists.
- **Proposed interaction rules.** [interaction.md](interaction.md) marks what was chosen without Mark: two-step swipe, `scroll-lock` 16 px, no elastic overscroll.
- **Swipe discovery.** Rows carry no hint that they can be swiped.
- **Own ship.** The guard is 0.5 NM and 1000 ft, to be built later. Whether a FLARM target can be own ship is not decided.
- **After Own ship.** The target just leaves. No feedback and no undo on Home are designed.
- **Scroll and swipe in LVGL.** The approach is read from the 9.6.0 source and not built. Thresholds need the panel.
- **ICAO address entry.** Screen 12 and the rules in [interaction.md](interaction.md) are proposed and not reviewed. Not built.
- **Callsign entry.** How the firmware learns the address from the callsign is not built. Whether the callsign in ADS-B data is reliable enough to find the own address is not tested.
- **Language.** The texts exist in English and German, and `display::ViewState` names one, but no setting and no row on System selects it. The keyboard layout follows it.
- **Startup screen.** The greetings catalog in `firmware/components/display/greetings.json` is a first draft. How long the firmware keeps the screen is not decided.
- **Tracks.** The rule is chosen, see Radar in [design-language.md](design-language.md) and `sketch/track-rule-light.png`. A tight thermal circle is about 5 px wide at 4 NM, smaller than the symbol.
- **Radar when zoomed out.** At 16 and 32 NM symbols and labels of 32 Targets collide, screen 19. Not solved.
- **Track display default.** The firmware model starts with it on. Home screens 1 to 8 show it off.
- **Time zone.** Automatic, and the choice by region and zone, screens 16 and 17 and [interaction.md](interaction.md), are proposed and not reviewed. Not built. The settings store a POSIX rule today, the design asks for the zone identifier, see the firmware seam below.
- **License list.** No build step generates it yet. Which components ship, and their licenses, is not collected.
- **System columns.** The left column holds four sections and grows with HEALTH, the right holds three: 712 px against 550 px without a cause. With one cause the GPS section starts at the fold, with three it is below it.
- **Relevance.** The rule needs the own speed. The sketch scenes assume 100 kt, so a Target without a speed is relevant within 3.3 NM.
- **Band and row grid.** The band is 32 px, so below it a row is cut in half, screen 6. The table otherwise never rests on half a row.
- **Section at the alert bar.** A tick at exactly 90° or 270° ends 1 px from the alert bar, screen 2.
- **Number entry.** Screen 21 and the rules in [interaction.md](interaction.md) are proposed and not built.

## Parked interactions

Named in the session, not designed, each needs an experiment.

- Tap on the radar acknowledges an alert. What acknowledging changes is not defined.
- A second representation next to the radar, reached by a slide.
- Distinguishing a resolution advisory from other alerts.

## What the design asks of the firmware seam

`display::ViewState` has `battery_percent`, `gps_fix` and `alert` today. The screens need:

- Time in the zone in use and the short name of that zone.
- Time zone: whether it is automatic, the IANA name of the zone in use, the detected zone also while Automatic is off, and the zones of the table by region, each with its current offset from UTC.
- The time zone setting stores the zone identifier, the IANA name with up to 64 characters, not the rule. The rule is looked up in the time zone data. New time zone data after a firmware upgrade then applies to the stored zone.
- GPS state: no fix, 2D, 3D. Satellite count, signal level, antenna state.
- The causes the health check found, each a failure or a caution. Failures: I2C, ADSBee, GPS receiver, antenna short, charger overvoltage, charger overheated, battery overheated. Cautions: antenna disconnected, backup battery of the GPS receiver, barometer, battery gauge, USB-C, battery low, battery too cold, memory, CPU. With the CPU cause the load of the busiest core in percent.
- Wi-Fi on or off, network name, password, mute.
- Battery percent and remaining time.
- Traffic: per target the callsign or address, source, kind, attention level, relative altitude, climb or descent, bearing, distance, track, speed, rate of turn and the path of the last 60 s. Also whether it is muted and whether it may be marked as own ship.
- Filter: the altitude limit in feet. Per target its level and the time to a conflict from the conflict engine, and beyond the outer ring whether it is relevant.
- Device ID, firmware version, and the license list with its texts.

The brightness rows need: whether the backlight can be dimmed, whether a light sensor is fitted, whether automatic is on, and the step of the mode in use, 1 to 10. They ask for two actions: automatic on or off, and a step.

`display::Actions` is empty today. The screens need: zoom in and out with a stored range, track display on and off, theme, automatic time zone, time zone, own ICAO address, look-ahead, altitude limit, acknowledge alert, mute and unmute a target, mark a target as own ship.
