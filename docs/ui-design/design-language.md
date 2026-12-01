# Design language

The rules behind the screens in [screens.md](screens.md). Values live in the token blocks at the top of `sketch/index.html`, this file names them and says what they mean.

## Look

iOS 12: flat, light first, generous spacing. Deliberate deviations where a cockpit asks for it.

- Typeface Inter, regular width, weights 500 and 600. No thin weights.
- No blur, no transparency, no shadows, no gradients. Two exceptions, both a fade that carries meaning: a swipe action fades in while it is uncovered, and the tail of a Target fades with its age.
- The status header has room and is separated by a hairline.
- Tables carry column headers.
- Pills only where they separate kinds of information. Today that is the source of a target.
- Deviation from iOS: iOS guards dangerous actions with dialogs because it has the user's full attention. Here an alert must reach the pilot directly, so it uses strong colour and no dialog.

## Colour roles

| Colour | Meaning |
|---|---|
| Red | Act now: traffic alert, system failure, battery below 20 %. Nothing else. |
| Yellow | Be aware: traffic advisory, system caution, GPS degraded or searching. |
| Green | Own ship and OK states. |
| Blue | The iOS tint: can be touched, or selected. |
| Grey levels | Everything else. |

A colour that stays quiet does not ask for attention until it needs it.

## Tokens

Screens use tokens only, never a raw colour. Light and dark are two value sets for the same tokens. Nothing else differs between themes.

| Token | Role |
|---|---|
| `bg`, `bg-grouped`, `surface` | Home background, page background, list rows. |
| `separator`, `grid` | Hairlines, radar rings and inactive chevrons. |
| `label`, `label-2` | Primary and secondary text. |
| `tint`, `green`, `yellow`, `red`, `red-dim` | The colour roles. `red-dim` is the dim half of the alert blink. |
| `on-red`, `on-yellow`, `on-tint`, `on-green` | Text on a red or yellow row and on a swipe action. |
| `traffic-other`, `traffic-proximate`, `traffic-advisory`, `traffic-alert` | The four attention levels of a target on the radar. |
| `pill`, `pill-label`, `pill-flarm`, `pill-flarm-label` | Source pills. |
| `control` | Fill of round buttons, segmented controls and an off switch, and of the band in the traffic table. |
| `pressed` | Mid grey, mixed at 25 % into whatever a finger holds. One value for both themes: it darkens light and lightens dark. |

Traffic levels read dim, normal, yellow, red. On dark that is grey, white, yellow, red. On light it is mid grey, black, yellow, red.

## Size

A screen is laid out in points, 480 of them high. Sizes assume a viewing distance of 60 cm. Everything sits on an 8 point grid.

| Display | Panel | Pixels of a point | Stage in points | One pixel |
|---|---|---|---|---|
| `800x480-touch` | 4.3 inch, 800x480, about 217 ppi | 1 | 800 by 480 | 0.117 mm |
| `rpi-1280x720-touch` | Raspberry Pi Touch Display 2, 5 inch, 1280x720, about 294 ppi | 1.5 | 853⅓ by 480 | 0.086 mm |

The 4.3 inch panel draws a point with one pixel. The Touch Display 2 draws it with 1.5 pixels, so a touch target of 64 points is 96 pixels, 8.3 mm.
Its extra 53⅓ points go to the radar area on Home and to both columns on a page. The table keeps its 400 points. The keys of a keypad and of the keyboard grow wider. On Wi-Fi and Battery the list takes the extra width, the QR code keeps its size.
Fonts and symbols are made for the pixels of each display. Nothing is scaled from one display to another.
The values below are points. A value in px elsewhere in this file is a point too, a pixel on the first display.

| Token | Value | Use |
|---|---|---|
| `touch` | 64 pt | Smallest touch target, 7.5 mm on the first display. Also the row and header height. |
| `t-display` | 120 pt | The charge in charger mode. Digits and the percent sign only. |
| `t-data` | 30 pt | Altitude and distance in the table, entry fields, the greeting at startup. |
| `t-title` | 24 pt | Callsign, time, page title, row values. |
| `t-text` | 20 pt | Row labels, radar labels. |
| `t-small` | 16 pt | Floor: pills, column and section headers. |

| `swipe-action` | 144 pt | Width of the action a swiped row uncovers. |

These are starting values. Mark tunes them by eye.

## Whole pixels

The display places everything on whole pixels: LVGL has no place between two. The sketch does the same, so a picture of the design can be met pixel for pixel.

- A hairline is one pixel of the display, on every display. Below a header, a bar or a row it lies on the last row of pixels and takes no room, so what is centred in a row stays on whole pixels. The two lines that close a group take one pixel each.
- A value that is odd in points is a token that each display rounds to its own pixels: 1, 3, 5 and 9 points, the terminal of the battery, the underline of an entry slot.
- Centring in LVGL truncates. `align="center"` places a child at half the parent less half the child, each half cut to a whole pixel (`managed_components/lvgl__lvgl/src/core/lv_obj_pos.c:881-882`). An odd child in an even box lands on the lower or the right pixel.
- A flex row centres an item at half the difference, cut to a whole pixel, after the cross size of the track is made even (`src/layouts/flex/lv_flex.c:551`, and `:623` along the row). It lands on the upper or the left pixel.
- The sketch moves what its layout leaves between two pixels to the nearest pixel. From the middle between two it moves to the right and down in a box of an even number of pixels, and to the left and up in an odd one. That is the rule of `align="center"`. It is one pass at the end of `sketch/index.html`, no element is moved by hand.
- The symbols and lines of the radar are drawn at their true places, they are not moved. A label of the radar is placed in pixels, from the pixel of its symbol, as the display places it.

## Fonts

One font package per display. `firmware/components/display/ui/fonts/tabular.py` makes it from the variable Inter, and the sketch and the display draw text from the same files. A font is never scaled.

| Font | 800x480-touch | rpi-1280x720-touch |
|---|---|---|
| 16 pt, weight 600 | 16 px, weight axis 650 | 24 px, weight axis 650 |
| 20 pt, weight 500 | 20 px, 550 | 30 px, 550 |
| 20 pt, weight 600 | 20 px, 650 | 30 px, 650 |
| 24 pt, weight 600 | 24 px, 650 | 36 px, 650 |
| 30 pt, weight 500 | 30 px, 550 | 45 px, 550 |
| 30 pt, weight 600 | 30 px, 650 | 45 px, 650 |
| 120 pt, weight 600 | 120 px, 650 | 180 px, 650 |

- The optical size is the point size on every display. The axis of Inter ends at 32, a larger font takes 32.
- Every advance and every kerning value is a whole number of pixels, because LVGL rounds each glyph to a whole pixel (`src/font/fmt_txt/lv_font_fmt_txt.c:255-256`). Design and display then lay a line out alike.
- Letter spacing is whole pixels: the uppercase headers have one pixel, on both displays. Nothing else has any.
- Digits are tabular. The substitution is applied to the character map and all other substitutions are removed, so the sketch cannot substitute what the display cannot.
- A glyph is moved by a part of a pixel inside its advance until its vertical stems lie on pixel columns.
- Text is drawn without font smoothing. The weight axis draws the weight 500 at 550 and 600 at 650, on every display and at every size, and a font file is named for the weight it draws. The advances stay those of the weight the design names, so a line is as wide as the design lays it out.
- The display data is made by `lv_font_conv` 1.5.3 without hinting, 8 bits per pixel.

## Shape

- Two levels, background and surface. A hairline is the only line, `hairline` is one pixel of the display, see Whole pixels.
- One corner radius, `radius` 12 px, for buttons and cards. Pills and round buttons are fully round.
- Home: radar and table sit directly on the background, divided by one hairline.
- Pages: iOS 12 grouped lists. Surface rows on the grouped background, uppercase section header, separator starting after the row's leading edge, chevron on rows that go deeper.
- Deviation from iOS 12: pages use two columns of groups, so more fits on 800x480. A page that is still too tall scrolls as one sheet.
- A scroll indicator is 4 px wide in `grid` colour at the right edge, visible only while the content moves.

## Motion

Motion pulls attention, so each use has to earn it.

| Motion | Token | Rule |
|---|---|---|
| Page push | `push-ms` 300 ms, `push-ease` | A page slides in from the right, back reverses it. The header stays fixed. |
| Alert blink | `blink-ms` 2000 ms | Both bars switch together between `red` and `red-dim` in hard steps, 0.5 Hz. Alternating bars and faster rates were tried and distracted. |
| GPS search pulse | `pulse-ms` 2 s | The search symbol fades slowly. It says there is no fix without a hard blink. |

| Startup ripple | `ripple-ms` 2600 ms | A ring of green leaves the plane of the logo and crosses its dots, then the grid rests. Startup only. |
| Row swipe | none | The row follows the finger. On release it snaps open or closed. The action it uncovers starts faint, at 10 %, and reaches its full colour when it is fully uncovered. The square of the way keeps it faint for long. |
| Scroll | none | Content follows the finger and rests on a row boundary. No elastic overscroll. |

Values and table rows change at once. No fades, no counting, no animated reorder. After 10 s without input the display returns to Home, after 30 s from a page that is read or typed on.
Touch rules are in [interaction.md](interaction.md).

## Radar

Track up, centred on the own ship. The values are in `sketch/index.html`.

| Item | Value | Rule |
|---|---|---|
| Range | 2, 4, 8, 16, 32 NM | The outer ring is 176 px from the own ship at every range. The inner ring is half the range. Both carry their distance. |
| Outer ring | solid, 2 px, `grid` | The boundary: the radar draws and the table lists what is inside it. |
| Inner ring | dashed, 2 px, `grid`, about 8 px on and 8 px off | Open behind its label, 5 px wider than the label on each side. It starts and ends there on a dash, so the label cuts none. |
| Targets | 32 | The radar draws the nearest 32 inside the outer ring. |
| Sector | bearing ±10° | Every relevant Target beyond the outer ring lights 20° around its bearing, 61 px of the ring. |
| Section | arc 6 px, ticks 14 by 2 px, `label` | Sectors that overlap or lie less than 15° apart are one section, from the first start to the last end, also across the track. A section is a thick arc on the outer ring with a tick at each end, centred on the ring. No tick inside. |
| Tail | up to 60 s, at most 72 px, 3 px wide, 4 pixels on the Touch Display 2, `traffic-other` | The real past path, relative to where the own ship is now. It ends where its drawn length reaches 72 px, three times the diamond. A shorter tail is drawn as it is. Five equal steps of the drawn length at 100, 80, 60, 40 and 20 % opacity, the newest at the symbol. Grey for every Target. |
| Dots | 30 s ahead, 6 px | The predicted path at the present speed and turn. In the attention colour of the Target, full opacity. The dots begin at the nose, 16 px from the middle of the symbol: from the nose to the first dot is as far as from dot to dot. So every dot lies 16 px beyond where the Target is at its time. |
| Dot step | speed in kt / 600 × 176 / range in NM | The pixels a Target moves in 6 s. The first and the last dot come first, the ones between fill in where they fit. From 12 px on: all five. From 6 px on: the first, the middle and the last. From 3 px on: the first and the last. Below: the last only. |
| Clearance | 20 px | No dot is nearer than this to the middle of its own symbol, in a straight line. In a turn the first dot is where the path gets that far, and a dot the turn leads back inside is not drawn. If none is left, one dot is drawn at this distance on the path, and in a turn too tight to reach it, straight ahead. |
| Not moving | below 5 kt | No dot. |
| Order | | Tails and dots lie below every symbol. |
| Outline | 2 px, `bg` | Ring labels, Target symbols, altitude digits, trend triangles and ownship have a contour in the background colour. Each Target draws its contour immediately before its symbol and label, so it stays distinct where Targets overlap. Ownship draws last with its contour. |
| Label place | 20 px beside, below or above, 14 px at a corner | From the middle of the symbol to the near edge of the label, at a corner to its near corner in x and y. Beside, the label is centred on the symbol with the digits lifted 2 px. Below and above it is centred. |
| Label order | right, left, below, above, right below, right above, left below, left above | The label takes the first place that covers the least. More than 100 px right of the own ship, left and right change places. The first Target of the table chooses first. |
| Label cost | 8 and 3 | 8 for each other label, other symbol, the own ship, dot or ring label within 3 px of the label, and for leaving the radar. On the Touch Display 2 the 3 px are 4 pixels, and the 3 px a dot reaches are 5. 3 for each ring that runs through it. |

- A Target beyond the outer ring is relevant when the conflict engine sees it come within well clear of the own ship inside 180 s. A Target the engine cannot judge, as its speed, course or vertical rate is unknown, is relevant when the own ship alone could come that close in that time. Well clear is 0.66 NM and 450 ft, from DO-365B. No setting.
- Sections are lit whenever a relevant Target is beyond the ring. Relevance decides what the ring marks, never what the table lists.
- A section says where relevant traffic is, not how many Targets or how far. It is in `label` and has no colour of its own: red, yellow and green keep their meaning.
- A Target in conflict beyond the ring has a section in the colour of its level, yellow or red, whatever its altitude. It lies on top of the others, red on top of yellow.
- The tick at the top is the track. A section that crosses the top covers it on the ring and is not cut.
- A section that passes the label of the outer ring stops at the label and goes on behind it. A tick that falls into the label is left out.
- Tail and dots are one setting, the track display. The own ship, a muted Target and a Target without a track or a speed show neither.
- Fewer dots mean a slower Target or a wider range. Every moving Target keeps at least one dot, so its direction can always be read.
- Symbols, labels, tail width and dot size do not change with the range.
- Nothing here moves by itself. Tail and dots are redrawn with each new position.

## Traffic table

- The table lists the Targets inside the outer ring, sorted by attention level, then by distance.
- Below them a band follows while a Target lies beyond the ring: 32 px, `control`, "BEYOND 2 NM" with the range of the radar, in `t-small`, weight 600, `label-2`, as the column header. German "ÜBER 2 NM".
- Below the band come up to 10 Targets beyond the ring, nearest first, relevant or not. Their rows look and swipe like every other row.
- Without a position the table lists every Target in the order of the reports, without a band. The radar shows no traffic and no section.
- A row in conflict says when: the seconds until it begins, in `t-small`, weight 600, 8 px beside the source pill, in the text colour of the row. 0 once it has begun.

## Conflicts

Which Target comes too close, and when. Only a display computes it: a device without one alerts nobody.

- The engine is NASA's DAIDALUS with the thresholds of DO-365B. Its preventive and corrective alerts are an advisory, yellow. Its warning is an alert, red.
- A conflict outranks what distance alone says: the level of the Target is the one of its conflict.
- A Target takes part when its place, its altitude against the own one, its course, its speed and its vertical rate are known.
- The own vertical speed comes from the barometer. Without one the own ship counts as level.
- The engine takes more than one report to believe an alert and holds it while it clears, so a level does not flicker.
- It assumes that traffic flies on in a straight line. A Target in a turn is judged by where its course points at that moment.

## Controls

| Control | Use |
|---|---|
| List row | Label left, value right, chevron if it goes deeper. The whole row is the target. |
| Switch | iOS style, green when on. Only for settings that are changed on the display. |
| Segmented control | A choice among two to four. |
| Button | Filled, 64 px tall. Blue normal, red destructive. No text-only buttons. |
| Round icon button | Zoom, track display, back. One that cannot act stays in place, its symbol in `grid`. |
| Stepper | A level in ten steps, used for the brightness. A round minus, ten segments and a round plus, each disc 44 px. The touch zone of a disc is as tall as the row, see [interaction.md](interaction.md). The segments up to the step are in `label`, the others in `control`. At the end of the range a disc stays in place, its symbol in `grid`. In automatic a dot in `label-2` under the fifth segment marks the step that leaves the curve as it is. |
| Hex keypad | Own ICAO address only. Used on the ground, not in flight. Keys on `surface` with `radius`, delete on `control`, labels in `t-data`. |
| Swipe action | Uncovered by swiping a traffic row. Icon and one word, row height, `tint` for Mute, `green` for Own ship. Never red. |

| Keyboard | Own callsign only: A to Z and 0 to 9, laid out by the language of the user interface. Same keys as the hex keypad. Proposed. |

| Number page | Altitude. The digits, delete and Save of the hex keypad at the same place and size, no letters. The places with the unit after them sit in the navigation bar. Proposed. |

| Altimeter page | The number page of the Altimeter setting, four places: 3 or 4 digits in hPa, 4 in inHg. In inHg a fixed point in `label-2` stands between the second and the third place, no key types it. The unit in `tint` after the places switches between hPa and inHg. Where the letters would be: a segmented control QNH, QFE, STD, and under each mode two lines in `t-small`, `label-2`, right aligned, the block centred under its segment: the altitude its suggested setting shows, then that setting. In STD the keys, delete and the field are in `grid`, the field shows 1013 or 29.92. Save while it is off is in `grid` too: in the middle of an invalid draft, or for QNH and QFE without a setting. Its rules are in [interaction.md](interaction.md). Proposed. |

| Selection list | A pushed list page, one row per choice. The chosen row carries a `checkmark` in `tint` at the trailing edge. A tap picks. Used for the time zone. Proposed. |

No keyboard for free text, no sliders, no pickers. The time zone is a row that pushes a sheet with UTC, the detected zone and the regions, and a region pushes the list of its zones.
A row that is display only has its value in `label-2` and no chevron. A row that cannot be changed at the moment looks the same.
Wi-Fi and mute belong to the hardware sliders. The display shows their state and never offers a switch for them.

## Filter

FILTER on System holds what decides which traffic shows. The value is a number typed on a number page.

| Row (German) | Range | Meaning |
|---|---|---|
| Altitude (Vertikal) | 0 to 9999 ft, default 3000 | The vertical distance to the own ship. A Target shows only when its relative altitude is within it, radar and table alike. A Target of unknown altitude shows, and so does a Target in conflict at any altitude. 0 shows traffic at every altitude. |

## Altitude readout

The header shows the Altitude readout between the GPS symbol and the sound symbol, proposed. Without a usable reading of the barometer it shows nothing.

- The barometer symbol in `label-2`, then the value in `t-title`. The value ends where the track button ends, 24 pt left of the table.
- After it a pill in `t-title` with the colours of the FLARM pill, `pill-flarm` and `pill-flarm-label`, 4 pt above and below, 14 pt at the sides: the mode and its setting, "QNH1018", "QFE971", in inHg "QNH30.06".
- STD shows the flight level, "022", and the pill "FL", at least 72 pt wide. Every start begins in STD, and a mode without a setting shows the flight level too.
- The setting is held as typed, in whole hPa or hundredths of an inHg, and never converted to the other unit. The altitude is computed from that exact setting and rounded to the nearest 10 ft. The flight level is the pressure altitude in hundreds of feet.
- The suggested settings are rounded down, to whole hPa or to hundredths of inHg. QNH makes the altimeter show the GNSS height above mean sea level and needs a 3D fix. QFE is the pressure here, the altimeter then shows zero. STD is 1013.25 hPa, shown as 1013 or 29.92.
- Mode and setting hold until the next start. The unit is a setting of the display, another unit drops the setting.

## Health

The health check finds causes: what keeps the device from working as it should. A failure means it cannot do its job, a caution means it works with a limit.

| Level | Cause: label, state (German) |
|---|---|
| Failure, red | I2C, Unresponsive (Kein Signal) |
| | ADSBee, Unresponsive (Kein Signal), after 10 s without data |
| | GPS receiver, Unresponsive (GPS-Empfänger, Kein Signal) |
| | GPS antenna, Short (GPS-Antenne, Kurzschluss) |
| | Charger, Overvoltage (Ladegerät, Überspannung) |
| | Charger, Overheated (Ladegerät, Überhitzt) |
| | Battery, Overheated (Akku, Überhitzt) |
| Caution, yellow | ADSBee, Unresponsive (Kein Signal), after 5 s without data |
| | GPS antenna, Disconnected (GPS-Antenne, Getrennt) |
| | GPS receiver, Backup battery (GPS-Empfänger, Batterie) |
| | Barometer, Unresponsive (Kein Signal) |
| | Battery, Unresponsive (Akku, Kein Signal) |
| | USB-C, Unresponsive (Kein Signal) |
| | Battery, Low (Akku, Schwach) |
| | Battery, Too cold (Akku, Zu kalt) |
| | Memory, OOM (Speicher, OOM) |
| | CPU, the load of the busiest core, "87 %" |

- The dot in the status header is the level: green without a cause, yellow with at least one caution, red with at least one failure.
- The ADSBee is a caution after 5 s without data and a failure after 10 s. HEALTH shows it in one row, in the colour of its level.
- A missing fix is no cause and leaves the dot alone. The GPS symbol next to the dot says it.
- The GPS symbol shows the first that holds: ADSBee or GPS receiver unresponsive, antenna short, antenna disconnected, then the fix. A cause takes the place of the fix, because it is why the fix is missing or in doubt.
- A disconnected antenna is yellow: the receiver sometimes needs a while to detect its antenna, red would be a false alarm.
- The GPS data reaches the device through the ADSBee. While the ADSBee or the GPS receiver is unresponsive there is no position: Home shows "NO GPS FIX", and Fix and Satellites on System show a dash. The Antenna row keeps the last state known.
- Signal strength is shown on System only.
- The HEALTH section on System lists the active causes only, one row each: label in `label`, state in the colour of its level. Rows are sorted by their label, A to Z, in the language shown. Rows with the same label keep the order of the table. Without a cause it holds one row, "System" and "OK" in green, the same in both languages.
- A HEALTH row is a display-only row of 64 px. It takes no tap.
- HEALTH sits in the left column between TIME ZONE and GPS. At rest two rows fit and a third is cut at the fold. Scrolled to it, five rows fit.
- The section grows with its rows and moves GPS and Info down. The page scrolls as one sheet, as it does already. No row is ever left out or folded into a count. See `sketch/health-many-rows-light.png`.
- The Antenna row of the GPS section follows the same levels: "Short" in red, "Disconnected" and "Unknown" in yellow.

## Symbols

One symbol package per display. `firmware/tools/symbols/symbols.py` draws every symbol for every display at its exact pixels, into `firmware/components/display/ui/images/<display>/`. The display builds its images from these files and the sketch draws the same files, so both show the same pixels.

- A bitmap is as large as its box, and the box is whole pixels on each display. Where 1.5 times the points is not whole the box is chosen: the bolt is 29 by 39, its cut 35 by 45, the bolt of the charger line 35 by 48.
- A symbol of straight edges is constructed on the pixel grid: the signal bars, plus and minus, and the plus and minus of the stepper. Its edges are whole pixels, its corners are antialiased.
- Any other symbol is drawn from its vector, an SF symbol in semibold or an SVG, at eight times its box. It is then placed within half a pixel and scaled by at most 2 % so that as little of its outline as possible is half covered, and reduced by area.
- No bitmap is scaled when it is drawn. The radar is the exception: it turns its masks of 64 points, 64 and 96 pixels, to the track of a Target.
- The pieces of the logo are drawn on the canvas of the logo and cut to their ink. Its two words are outlines.

| Constructed | 800x480-touch | rpi-1280x720-touch |
|---|---|---|
| Signal bars | bars 8 px, gaps 3 px, heights 15, 18 and 22 px, corner 2 px, outline 2 px | bars 13 px, gaps 3 px, heights 23, 28 and 33 px, corner 3 px, outline 3 px |
| Plus and minus of the radar | 19 px long, 3 px thick | 31 px long, 5 px thick |
| Plus and minus of the stepper | 14 px long, 2 px thick | 21 px long, 3 px thick |

A variant of a symbol changes only what it says. A slashed symbol has the scale of its plain twin, and the shape they share sits at the same place. The slash may stick out of the box, and nothing beside the symbol moves.

Status icons:

| State | Symbol | Colour |
|---|---|---|
| Searching for a fix | `location.magnifyingglass`, pulsing | yellow |
| 2D fix | `view.2d` | yellow |
| 3D fix | `view.3d` | green |
| GPS antenna short | `antenna.radiowaves.left.and.right.slash.circle` | red |
| GPS antenna disconnected | `antenna.radiowaves.left.and.right.slash.circle` | yellow |
| GPS receiver or ADSBee unresponsive | `location.slash` | red |
| Wi-Fi on, off | `wifi`, `wifi.slash` | label |
| Sound on, muted | `speaker.fill`, `speaker.slash.fill` | label |
| Mute action, muted target | `bell.slash.fill` | on-tint, tint |
| Unmute action | `bell.fill` | on-tint |
| Signal level 0 to 3 | `chart.bar`, filled bars are lit | label |
| Track display off, on | `point.and.arrow.3.forward`, `.fill` | label, tint when on |
| Zoom out, in | `minus`, `plus` | label, grid at the end of the ranges |
| Wi-Fi off, in place of the QR code | `qrcode`, struck through | grid |
| Delete key | `delete.left` | label |
| Save key | `checkmark` | on-tint, label-2 while there is nothing to store |
| Chosen row of a selection list | `checkmark` | tint |

Traffic symbols, drawn by us, one channel per meaning:

- Shape is the kind: light aircraft, airliner, glider, helicopter, balloon. A diamond when no direction is known.
- Light aircraft is `logos/plane-cessna.svg`, also used for own ship. Airliner is `logos/plane-airliner.svg`. The glider is `firmware/components/display/ui/images/traffic/glider.svg`: a long thin wing with a straight front edge, a round nose, and a fuselage that narrows from the cockpit to the tail. Helicopter and balloon are still rough drafts.
- Rotation is the track.
- Colour is the attention level.
- The label is relative altitude in hundreds of feet with a solid triangle for climb or descent.
- The source is shown in the table only, never on the radar.

The kind matters because a pilot who knows whether to look for a glider or a helicopter finds it sooner.
