# Screens

What each screen shows. The rules are in [design-language.md](design-language.md), touch behaviour is in [interaction.md](interaction.md). The images are rendered from `sketch/index.html`.

A section with a number has a picture: it shows a layout no other screen shows. A section without a number is a state of such a screen. It changes a value, a symbol, a text or the language, so it has no picture, and `firmware/tools/check-behaviour.py` and the host tests check it. Two screens also exist in dark, 2 and 4: the themes differ in the values of their tokens and in nothing else.

## Navigation

```
Home
 ├─ tap left third of the header   → System
 │                                    ├─ Time zone     → UTC, detected zone, regions → zones of a region
 │                                    ├─ Altitude      → number page
 │                                    ├─ Callsign      → keyboard
 │                                    ├─ ICAO address  → hex keypad
 │                                    └─ Licenses      → list of components → license text
 ├─ tap middle of the header       → Altimeter
 └─ tap right end of the header    → Wi-Fi and Battery
```

Tap what you see, get its details. Pages slide in from the right, a tap on the navigation bar with its back chevron returns. A tap on any of the three zones of the header returns from any page to Home at once. Without input every page returns to Home: after 10 s, and after 30 s from a page that is read or typed on, see [interaction.md](interaction.md).
Display and Ownship settings have no indicator in the header, they sit on the System page by convention.

## Status header

On every screen, 64 px tall, fixed. Three touch targets, together the full width on every display: the left third, the right end of 216 pt with sound, Wi-Fi and battery, and the middle between them.

- Left: time with its zone, health dot, GPS symbol. No satellite count, it distracted.
- The dot is the level of the health check: green, yellow with a caution, red with a failure. The GPS symbol is the fix, or the cause that stands in its way. See Health in [design-language.md](design-language.md).
- Middle: the Altitude readout, see screens 29 to 31. Without a barometer reading it is empty, the middle zone still opens the Altimeter.
- Right: mute symbol, Wi-Fi symbol, battery percent and icon.
- The battery is green, and red below 20 %.

## 1. Home

![Home](screens/800x480-touch/light-1-home.png)

- Left, the radar: own ship in the centre, track up, two range rings labelled in NM, a tick at the top for the track. The outer ring is the range, 4 NM here, and solid. The inner ring is half of it and dashed.
- Each target is a silhouette of its kind, light aircraft and airliner from `logos/`, rotated to its track, with its relative altitude and a triangle for climb or descent.
- Round buttons in the corners: track display top right, zoom out and in at the bottom. The track display is off in this image, screen 18 shows it on. Screen 19 shows another range.
- 16 px at each side of the radar stay free for the alert bars. Rings and buttons sit inside that, so nothing moves when the bars appear.
- Right, the traffic table: six rows of 64 px under a header row. Callsign with the source pill below it, then ALT, climb or descent, BRG as an arrow, NM.
- The table lists the Targets inside the outer ring, seven here. The radar draws the same ones.
- Two thick sections on the outer ring, at 70 to 90° and at 180 to 200°: a relevant Target lies beyond the ring there, DLH4YK at 080° and 5.2 NM and D-MAXI at 190° and 6.0 NM. The second section passes behind the "4 NM" label. D-1234 at 7.4 NM and 55 kt is not relevant and lights nothing, the table lists it all the same. See Radar in [design-language.md](design-language.md).
- A target without a callsign shows its address as the title. The ICAO address is otherwise not shown, it adds nothing here.
- Rows are sorted by attention level, then by distance.
- More than six rows: the table scrolls, see screen 6. A row can be swiped, see screens 7 and 8.
- Below the Targets inside the ring a band follows and up to 10 Targets beyond the ring, the nearest, relevant or not. See screens 6 and 22.

## Home with advisory

The row turns yellow with black text, the radar symbol turns yellow. Nothing moves except the sort order.

## 2. Home in alert

![Home in alert](screens/800x480-touch/light-2-home-alert.png)

- A red bar on each side of the radar, both blinking together at 0.5 Hz between bright and dim red.
- Every conflicting target gets a red row with white text and a red radar symbol. There can be more than one.
- The layout stays as it is. A changed layout would make the pilot work out what happened.
- A tap on the radar acknowledges the alert. The effect is not designed yet.

## 3. Home without GPS fix

![Home without GPS fix](screens/800x480-touch/light-3-home-no-gps-fix.png)

Without a position the device is of no use, so this state is loud.

- The header shows the pulsing search symbol in yellow. The health dot stays green: a missing fix is no cause.
- The radar is dimmed, shows no targets and carries a yellow "NO GPS FIX" pill.
- The table keeps callsign and relative altitude and shows a dash for distance. Bearing is empty.
- Without a position nothing tells inside from beyond the ring: the table lists every Target in the order of the reports. There is no band and no section.

## 4. System

![System](screens/800x480-touch/light-4-system.png)

| Section | Rows |
|---|---|
| Time zone | Left column, at the top. Automatic as a switch. Time zone, the zone in use. No UTC or local time rows, the header already shows the time. |
| Filter | Right column, at the top. Altitude in feet, pushes a number page, see screen 21. |
| Ownship | Below Filter, the two belong together. Callsign, pushes the keyboard. ICAO address, pushes the hex keypad. Each shows "Not set" when nothing is stored. |
| Health | Left column, between Time zone and GPS. "System OK" in green. With causes one row each in place of it, see screen 20. Display only. |
| Display | Right column, below Ownship. Theme as a segmented control, Track history as a switch, Symbols as a segmented control, Conflict Indicator as a switch. |
| GPS | Left column, below Health. Fix. Satellites with signal bars and count. Antenna: "Unknown" or "Disconnected" in yellow, "Active, OK" or "OK" for a passive one in green, "Short" in red. Display only. |
| Info | Left column, at the end. Device ID, Version, Licenses. Below the fold, see screen 9. |

The left column holds Time zone, Health, GPS and Info, the right column Filter, Ownship and Display. The left column is the taller one, 712 px against 550 px, and grows with every cause. The page scrolls as one sheet, by 360 px with up to one cause. These are the pixels of the first display. The two lines that close a group are a pixel each on every display, so on the Touch Display 2 the left column is 1064 pixels tall and the page scrolls by 536.

| Section | Header at rest, y |
|---|---|
| Time zone, Filter | 128 |
| Ownship | 226 |
| Health | 290 |
| Display | 388 |
| GPS | 388, and 64 px lower with every further cause |
| Info | 614, below the fold, and 64 px lower with every further cause |

| Row | Touch target at rest, x, y |
|---|---|
| Automatic | 0 to 392, 161 to 225, the whole row |
| Time zone | 0 to 392, 225 to 289 |
| Licenses | 0 to 392, 775 to 839, below the fold. Scrolled to the end: 415 to 479 |
| Altitude | 408 to 800, 161 to 225 |
| Callsign | 408 to 800, 259 to 323 |
| ICAO address | 408 to 800, 323 to 387 |
| Theme, Light and Dark | 610 to 697 and 697 to 781, 421 to 485, cut at the fold |

These are the numbers of the first display. The rules behind them are in Touch zones of [interaction.md](interaction.md).

Time zone, proposed:

- Automatic is on in the image. The firmware takes the zone from the GNSS position. The Time zone row shows it in secondary colour, has no chevron and takes no tap. It looks like every other display-only row.
- With Automatic off the row shows the chosen zone in normal text colour with a chevron and pushes the Time zone page, see screens 16 and 17.
- The row shows the last part of the IANA name with spaces for underscores: "Berlin" for `Europe/Berlin`, "Buenos Aires" for `America/Argentina/Buenos_Aires`. The full name does not fit beside the label: the row has 229 px for it, `Asia/Srednekolymsk` already needs 231 px. No last part occurs twice in the table.
- The header shows the short name of the zone, here CET.

## 5. Wi-Fi and Battery

![Wi-Fi and Battery](screens/800x480-touch/light-5-wifi-battery.png)

- Wi-Fi: Network and Password, and a QR code on the right to join from a phone.
- The code is version 4 with 33 modules of 5 px, 165 px in a white box of 232 px. That leaves 33 px on each side, more than the four modules of quiet zone a QR code needs. The box is white in both themes.
- Battery: Charge in percent and Remaining as hours and minutes, in normal text colour. The percentage turns red only when the battery is low.
- Display only. There is no row that says Wi-Fi is on, the content says it.
- Mute has no row on any page. The header symbol is all it gets.

## Wi-Fi and Battery with Wi-Fi off

The layout does not change. Network and Password turn grey, the QR code becomes a grey struck-through QR symbol with the caption "Wi-Fi off". The image also shows the muted header. Speaker and Wi-Fi keep their size and place, only the slash is added.

## 6. Home, table scrolled

![Home, table scrolled](screens/800x480-touch/light-6-home-scrolled.png)

Seven Targets inside the ring and three beyond it, the table is scrolled to its end. The band "BEYOND 4 NM" parts the two groups. It is half a row tall, so here the first row is cut in half. The column header stays, the indicator at the right edge is visible only while the table moves. The radar does not scroll.

## 7. Home, swipe left uncovers Mute

![Swipe left](screens/800x480-touch/light-7-home-swipe-mute.png)

The row followed the finger to the left and uncovered Mute. A tap on it commits. The row keeps its attention colour while open.

## Home, target muted

For 5 minutes the target is grey in the table and on the radar. The word in its source pill is grey too, the pill keeps its fill. The blue struck bell ends the mute on a tap. It raises no sound and no alert bars. Screen 28 shows it.

## 8. Home, swipe right uncovers Own ship

![Swipe right](screens/800x480-touch/light-8-home-swipe-ownship.png)

The device receives its own transponder: a target at 0.0 NM and the same altitude, drawn on top of the own ship symbol. Swiping it to the right uncovers Own ship. Only such a target offers the action.

## 9. System, scrolled to Info

![System, Info](screens/800x480-touch/light-9-system-info.png)

Device ID and Version are display only, in secondary colour. Licenses goes deeper. The page is scrolled to its end, 360 px. The right column is shorter and ends with Track history.

## 10. Licenses

![Licenses](screens/800x480-touch/light-10-licenses.png)

One row per shipped component with its license identifier. Sample entries. The back chevron returns to System.

## 11. License text

![License text](screens/800x480-touch/light-11-license-text.png)

The full text of one license, titled with the component, scrolling.

## Home, swipe left on a muted row uncovers Unmute

The same swipe that mutes a target ends the mute. A tap on the bell in the row does the same without the swipe.

## 12. ICAO address

![ICAO address](screens/800x480-touch/light-12-icao-address.png)

Pushed from System, Ownship. The back chevron returns to System and stores nothing.

- The field sits in the navigation bar, the keys fill the page. The callsign page is built the same way.
- Left, the digits as on a phone, with delete at the bottom right. Right, the letters A to F in two rows and Save in the last row.
- Keys are 120 by 72 px on `surface`, delete on `control`. Save is the filled button of the design language. It carries a checkmark and no word, so it needs no translation.
- The field shows the stored address in `grid` colour and weight 500 until a key is pressed.
- Every place is underlined in `grid`, in every state. The place the next key lands on is underlined in `tint` instead. Before the first key that is the first place, with all places filled there is none.
- Save is grey while there is nothing to store.

## ICAO address, typing

The first key replaced the stored address. Typed characters are in normal text colour.

## ICAO address, ready to save

Six characters that differ from the stored address turn Save blue. A tap stores them and returns to System.

## ICAO address, not set

No address is stored. The places are empty with the cursor at the first one.

## 13. Callsign

![Callsign](screens/800x480-touch/light-13-callsign.png)

The own callsign, up to eight characters of A to Z and 0 to 9. Proposed, see [interaction.md](interaction.md).

- Four rows of keys fill the page: digits, then the letters in the layout of the user interface language. Keys are 70 by 72 px.
- Delete and Save end the last row.
- The field in the navigation bar has eight places and works as the ICAO address field does.

## Callsign, German keyboard, typing

German swaps Z and Y. A keyboard is a list of rows per language in `KEYBOARDS` of the sketch, only the texts differ besides. This is the one screen of the sketch in German.

## 14. Startup

![Startup](screens/800x480-touch/light-14-startup.png)

Shown while the device starts, without the status header. The firmware says when the start is over, the display then shows Home at once.

- The logo of `assets/`, 480 px wide, in its own colours for each theme. Its pill and its three bitmaps, the two words and the plane, lie on whole pixels. The bitmaps come from the symbol package of the display.
- Below it the device name and the firmware version in secondary colour.
- With clearance below that, one greeting, picked at each start from the catalog in `firmware/components/display/greetings.json`, which holds them per language. It is the second most important item, set in `t-data`.
- Every greeting fits the line with any callsign. The build checks each against a fixed room in characters, 46 without a callsign and 31 besides one, and fails on a longer greeting.
- The dots of the logo are alive: a ring of green leaves the plane and crosses the grid, each dot swells and turns green as it passes, then the grid rests. One round takes `ripple-ms`. Each dot is a little off the ring, by an offset taken from its place, so it looks alive and is the same on every start. The images show the grid at rest, open `sketch/index.html` to see it move.
- Open: how long the firmware keeps it at least. The simulator shows it for 3 s. A tap does not end it.

## Startup, callsign known

With an own callsign stored, the greetings that name it join the selection.
A greeting is a wish and never a fact: no wind speed, no weather, nothing a pilot could take for data.

## Wi-Fi and Battery, charging

While the battery charges, a bolt lies on the battery of the header. It is taller than the shell and has 2 px of background around it.

## Wi-Fi and Battery, no battery

Without a battery the header shows the empty shell in `grid` colour, struck through, and no percentage. Charge reads "No battery" and Remaining a dash, both in secondary colour.

## System, antenna short

The antenna is short, a failure.

- The header shows the antenna fault symbol in red in place of the fix, and a red dot.
- HEALTH shows the row "GPS antenna", "Short" in red in place of "System OK".
- The Antenna row of the GPS section says "Short" in red too. It lies below the fold.

## 15. Charger mode

![Charger mode](screens/800x480-touch/dark-15-charger.png)

The device is off and charges. The firmware lights the display for a second when USB is plugged in and again when the battery is full, and keeps it dark otherwise. No status header.

- The battery of the header, 480 by 240 px, with the charge inside it in `t-display`.
- The percentage changes colour at the edge of the fill: `on-green` on the fill, `label` beside it.
- Below it a bolt and the time until the battery is full.
- Both themes exist. The firmware shows this screen in the dark theme whatever the theme setting says.

## Charger mode, low

The fill stays green at a low charge. Red means act now, and plugging in was the action.

## Charger mode, full

No bolt, and "Fully charged".

## Charger mode, time unknown

Without an estimate of the time the line reads "Charging".

## System, time zone not detected

Automatic is on and no zone is detected: no fix yet, or a position over open sea. The firmware then uses UTC, and the row and the header say so.

## System, time zone manual

Automatic is off. The Time zone row shows the chosen zone with a chevron and pushes the Time zone page.

## 16. Time zone

![Time zone](screens/800x480-touch/light-16-time-zone.png)

The first level of the choice, pushed from System. One sheet in sections that scrolls, as System does. Proposed, see [interaction.md](interaction.md).

- Quick access: UTC and Detected. A tap on either picks it at once. UTC is the zone `Etc/UTC` of the table.
- Detected names the zone the firmware found from the GNSS position. While none is found the row stays, shows a dash and takes no tap, so the layout does not change.
- Regions: the ten regions of the table in alphabetical order. Each has a chevron and pushes the second level. A region that holds the chosen zone names it in secondary colour, unless Quick access already carries the checkmark.
- The chosen entry carries the checkmark in `tint`. In the image the chosen zone is the detected one.
- One column, so the sheet reads top to bottom in one order. The row cut at the fold shows that it continues, as on System.
- The firmware table holds 419 zones and five rows fit a screen, so one list would be 84 screens long. Region then zone are the two parts of an IANA name.
- Regions and zones are IANA names and stay as they are in every language.

## Time zone, zones of a region

The second level. It is one page for every region, filled from the table: the title is the region, the rows are its zones in alphabetical order. The image shows it for Europe.

- A row shows the zone without its region and, in secondary colour, its offset from UTC at this moment. Daylight saving time is part of it, so Berlin reads UTC+1 in winter and UTC+2 in summer. An offset of zero reads UTC.
- The chosen zone carries the checkmark in `tint`. Every row keeps the place of the checkmark, so the offsets stay in one line.
- One column, as on Licenses. Two columns would halve the scrolling and make the order unclear. The longest region, America, has 144 zones and is 29 screens long.
- The list has no section header text, the navigation bar names it.
- The list opens with the chosen zone in view.

## 17. Time zone, zones with long names

![Time zone, zones with long names](screens/800x480-touch/light-17-time-zone-america.png)

The zones of a region, here the one with the longest names. Names with three parts keep their middle part: "Argentina/Buenos Aires". The longest, "North Dakota/New Salem", is 236 px wide and fits the row with room to spare.

## 18. Home, tracks on

![Home, tracks on](screens/800x480-touch/light-18-home-tracks.png)

The scene of screen 1 with the track display on. The button shows the filled symbol and a ring, both in `tint`.

- Every Target with a track and a speed shows a tail and dots. The diamond and the balloon have no track, so they have neither. The own ship and a muted Target have neither.
- The tail is the path of up to the last 60 s, 3 px wide, in `traffic-other` grey. It ends where it is 72 px long. It fades in five equal steps of its length, from full at the symbol to 20 % at its end.
- The dots are where the Target will be in the next 30 s if it keeps its speed and its turn. They are 6 px wide and take the attention colour of the Target.
- The number of dots follows the pixels a Target moves in 6 s. The airliner shows four of its five dots, the light aircraft two of three, the gliders one.
- D-EFGH is circling, so its tail and its dot lie on an arc. The others fly straight.
- Tails and dots lie below every symbol. A dot closer than 20 px to the centre of its own symbol is left out. If none is left, one dot is drawn at 20 px. Symbols, digits and triangles carry a 2 px outline in the background colour, which cuts the tail or the dots behind them. A label keeps off the dots, see Label place in [design-language.md](design-language.md).
- Dots show speed: many dots far apart are fast, one dot is slow. The tail shows where a Target came from, not how fast.
- The rule for every kind and range is drawn in `sketch/track-rule-light.png` and `sketch/track-rule-dark.png`.

## Home in alert, tracks on

The scene of screen 2. Red and yellow Targets have red and yellow dots, the tails stay grey. Close to the own ship tails and dots cross other symbols and lie below them.

## Home at 2 NM

The closest range. The rings read 1 NM and 2 NM. The scene of screen 1, where one Target is inside 2 NM.

- The ranges are 2, 4, 8, 16 and 32 NM. The outer ring keeps its place on the display, the inner ring is half the range.
- The range is shown by the ring labels only.
- Plus cannot go further. It stays in place and its symbol takes the `grid` colour.
- Symbols, labels, tail width and dot size are the same at every range. Dot spacing follows the scale, so it is twice as wide here as at 4 NM and more dots are drawn. A tail never exceeds 72 px.
- The table lists D-EFGH, the one Target inside the ring. The band "BEYOND 2 NM" follows and below it the Targets beyond the ring, nearest first, relevant or not. D-1234 at 7.4 NM and 55 kt is not relevant and lights no section. D-OBAL at 3.4 NM has no speed, so it would have to be within 3.3 NM to light one.
- A band of 32 px shifts the rows by half a row: the fifth row beyond is cut at the lower edge. Open, see README.
- Five sections on the outer ring: 70 to 120°, 180 to 215°, 240 to 260°, 290 to 310° and 335 to 355°. The sectors of DLH4YK and D-HXAB lie 10° apart and form the first, those of D-MAXI and 2A7B9C overlap in the third.
- The radar draws D-EFGH only. D-KXYZ at 2.1 NM is beyond the ring: a row below the band and a section, no symbol.

## 19. Home at 16 NM, 32 targets

![Home at 16 NM, 32 targets](screens/800x480-touch/light-19-home-range-16-busy.png)

The radar draws the nearest 32 Targets inside the ring, and the table lists them. No Target beyond 16 NM is relevant: within 2 min none reaches the own ship, so no section is lit. Open: at this range symbols and labels collide. A light aircraft moves 9 px in 30 s here, so its tail is 18 px long and it shows the one dot at 20 px. Only fast Targets show more.

## Home at 32 NM

The widest range. The rings read 16 NM and 32 NM, and minus is inactive. Open: 32 Targets within 16 NM are one heap at this range.

## System, battery low

One caution. The dot is yellow, HEALTH shows "Battery", "Low" in yellow. The battery of the header is at 9 % and red.

## 20. System, several causes

![System, several causes](screens/800x480-touch/light-20-system-causes.png)

A failure and two cautions: the ADSBee is unresponsive, the antenna was disconnected, the CPU is busy.

- The dot is red, the level of the gravest cause.
- HEALTH lists the rows by their label, A to Z. The CPU row shows the load of the busiest core.
- The section grew by two rows and moved GPS and Info down by 128 px: GPS starts at 516, below the fold. The third row is cut at the fold. The page scrolls by 488 px.
- The GPS data comes through the ADSBee, so there is none. The header shows the red `location.slash`, which outranks the yellow antenna symbol. Fix and Satellites show a dash. The Antenna row keeps "Disconnected", the last state known.
- More rows than fit: `sketch/health-many-rows-light.png`.

## Home, antenna disconnected

Screen 3 with a cause: the antenna fault symbol in yellow in place of the search symbol, and a yellow dot. The symbol does not pulse, waiting does not help.

## Home, GPS receiver unresponsive

The GPS receiver is unresponsive, a failure: `location.slash` in red and a red dot. The radar is as without a fix. The pill stays yellow, the header carries the red.

## System in German, three causes

The System page in German with two failures and a caution, sorted by the German labels. The longest pair, "GPS-Empfänger" and "Kein Signal", leaves about 80 px between label and state. FILTER reads "Vertikal". The time zone name in the header is not translated.

## 21. Altitude

![Altitude](screens/800x480-touch/light-21-altitude.png)

Pushed from System, Filter. Traffic further above or below than this is not shown, neither on the radar nor in the table, unless it is in conflict. Proposed, see [interaction.md](interaction.md).

- The page of the ICAO address without its letters: the digits and delete at the same place and size, 120 by 72 px, three in a row as on a phone, and Save where it is there.
- The field in the navigation bar has four places for 0 to 9999 and the unit "ft" after them. The places fill from the left, an empty place stays underlined.
- State: language English, Altitude 3000 ft stored, no key pressed. The stored value is grey, Save is grey.

## Altitude, typing

- One line where the ICAO address page has its letters says what zero does. It is always there, so the page does not change at zero.
- State: language English, Altitude 3000 ft stored, the keys 2 and 7 pressed in that order. Save is blue.

## Altitude, zero

State: language English, Altitude 3000 ft stored, the key 0 pressed. Zero switches the filter off.

## Altitude in German, zero

State: language German, Altitude 3000 ft stored, the key 0 pressed. The title is "Vertikal", the line reads "0 ft zeigt Verkehr in jeder Höhe.".

## 22. Home, traffic beyond the ring

![Home, traffic beyond the ring](screens/800x480-touch/light-22-home-beyond.png)

- One Target inside the ring. The band "BEYOND 2 NM" follows and below it the Target beyond the ring. Rows below the band look like every other row and swipe the same way.
- The outer ring carries one section, 20° wide around the bearing of that Target: an arc of 6 px in `label` with a tick of 14 by 2 px at each end.

Scene: range 2 NM, track display on, 3D fix, own speed 100 kt, Altitude 3000 ft, language English.

| Callsign | Source | Kind | Bearing | Distance | Rel. altitude | Vertical | Track | Speed | Level | Muted |
|---|---|---|---|---|---|---|---|---|---|---|
| D-EFGH | FLARM | glider | 040° | 1.4 NM | +300 ft | climbing | 200°, turning right at 4°/s | 70 kt | other | no |
| N172SP | ADS-B | light aircraft | 300° | 2.6 NM | +200 ft | descending | 120° | 100 kt | other | no |

## Home, two Targets beyond in one section

Two sectors that overlap or lie less than 15° apart are one section, from the first start to the last end. Here 280 to 314°.

Scene: range 2 NM, track display on, 3D fix, own speed 100 kt, Altitude 3000 ft, language English.

| Callsign | Source | Kind | Bearing | Distance | Rel. altitude | Vertical | Track | Speed | Level | Muted |
|---|---|---|---|---|---|---|---|---|---|---|
| D-EFGH | FLARM | glider | 040° | 1.4 NM | +300 ft | climbing | 200°, turning right at 4°/s | 70 kt | other | no |
| N172SP | ADS-B | light aircraft | 290° | 2.6 NM | +200 ft | descending | 120° | 100 kt | other | no |
| D-HXAB | ADS-B | helicopter | 304° | 3.2 NM | −1500 ft | level | 280° | 90 kt | other | no |

## Home in alert, traffic beyond the ring

- An alert and an advisory inside the ring, the bars on, and three sections.
- The section at the top crosses the track tick and is not cut there. The tick shows above the arc only.
- The section at the bottom lies under the "2 NM" label. The arc stops at the label and goes on behind it, which leaves two short stubs with their ticks.
- The section at the left ends 5 px from the alert bar.

Scene: range 2 NM, track display on, 3D fix, own speed 100 kt, Altitude 3000 ft, language English.

| Callsign | Source | Kind | Bearing | Distance | Rel. altitude | Vertical | Track | Speed | Level | Muted |
|---|---|---|---|---|---|---|---|---|---|---|
| N172SP | ADS-B | light aircraft | 315° | 0.6 NM | +200 ft | descending | 120° | 100 kt | alert | no |
| D-EFGH | FLARM | glider | 040° | 1.4 NM | +300 ft | climbing | 200°, turning right at 4°/s | 70 kt | advisory | no |
| D-KXYZ | FLARM | glider | 270° | 2.6 NM | −600 ft | descending | 030° | 60 kt | other | no |
| D-OBAL | FLARM | balloon | 180° | 3.0 NM | +800 ft | level | none | none | other | no |
| D-HXAB | ADS-B | helicopter | 000° | 3.2 NM | −1500 ft | level | 280° | 90 kt | other | no |

## Home in German, no Target inside the ring

Without a Target inside the ring the band is the first row. In German it reads "ÜBER 2 NM". The column header has no German text yet.

Scene: range 2 NM, track display on, 3D fix, own speed 100 kt, Altitude 3000 ft, language German.

| Callsign | Source | Kind | Bearing | Distance | Rel. altitude | Vertical | Track | Speed | Level | Muted |
|---|---|---|---|---|---|---|---|---|---|---|
| N172SP | ADS-B | light aircraft | 300° | 2.6 NM | +200 ft | descending | 120° | 100 kt | other | no |
| none, address 2A7B9C | TIS-B | unknown | 205° | 2.9 NM | −200 ft | level | none | none | other | no |
| D-HXAB | ADS-B | helicopter | 110° | 3.2 NM | −1500 ft | level | 280° | 90 kt | other | no |

## 23. Home, conflicts inside and beyond the ring

![Conflicts inside and beyond the ring](screens/800x480-touch/light-23-home-conflict.png)

What the conflict engine of the display finds: which Target comes too close, and in how many seconds. See Conflicts in [design-language.md](design-language.md).

- A Target in conflict has the level colour, as today, and its row says when: the seconds to the conflict beside the source pill.
- Inside the ring nothing else changes.
- Beyond the ring the section of a Target in conflict takes the colour of its level, yellow here at the left. Its row below the band has the colour and the seconds too. A section of traffic that is not in conflict stays in `label`.

Scene: range 2 NM, track display on, 3D fix, own speed 100 kt, Altitude 3000 ft, language English.

| Callsign | Source | Kind | Bearing | Distance | Rel. altitude | Level | Conflict in |
|---|---|---|---|---|---|---|---|
| N172SP | ADS-B | light aircraft | 315° | 1.7 NM | +400 ft | alert | 21 s |
| D-EFGH | FLARM | glider | 040° | 1.4 NM | +300 ft | other | none |
| D-KXYZ | FLARM | glider | 330° | 2.6 NM | −300 ft | advisory | 28 s |
| D-OBAL | FLARM | balloon | 180° | 3.0 NM | +800 ft | other | none |
| D-HXAB | ADS-B | helicopter | 000° | 3.2 NM | −1500 ft | other | none |

## 24. Home, simple symbols

![Simple symbols](screens/800x480-touch/light-24-home-simple.png)

The second symbol style, chosen with Symbols on System. Only the shapes differ from screen 18.

- A Target with a track is a dart that points along it. One without a track is the diamond of unknown traffic.
- The own ship is the paper plane of the logo, in green.
- Colours, sizes, tails, dots and labels are those of the plane style.

Scene: that of screen 18.

## 25. System, brightness by hand

![System, brightness by hand](screens/800x480-touch/light-25-system-brightness.png)

A display whose backlight can be dimmed has two more rows in Display, directly below Theme. A display without one shows System as screen 4 does. One without a light sensor has the Brightness row alone.

- Auto brightness is a switch, off in this image. In German it is "Auto-Helligkeit".
- Brightness is a stepper: a round minus, ten segments and a round plus. The segments up to the step are filled. By hand a step is a level, 1 the dimmest. In German it is "Helligkeit".
- A tap on a disc changes the step by one. The image shows step 10, so the plus cannot act: it stays in place, its symbol in `grid`. The minus does the same at step 1.
- With the two rows the right column is 678 px tall. The page is scrolled by 262 px, the way of the finger, so that five rows of Display end within two pixels of the edge.

## 26. System, automatic brightness

![System, automatic brightness](screens/800x480-touch/light-26-system-brightness-auto.png)

Auto brightness is on: the light sensor sets the brightness and the stepper moves it from there. Step 5 leaves it as it is, a dot under the fifth segment marks that step. Each mode keeps its own step.

## 27. System, automatic brightness, dimmed for the night

![System, automatic brightness, dimmed](screens/800x480-touch/dark-27-system-brightness-dim.png)

Screen 26 moved down to step 2, in the dark theme. It has no light picture.

## 28. Home, two Targets muted

![Home, two Targets muted](screens/800x480-touch/light-28-home-muted.png)

The scene of screen 1 with D-EFGH of FLARM and N172SP of ADS-B muted.

- A muted row is grey: callsign, altitude, trend, dart and distance take `label-2`, and so does the word in the source pill. The pill keeps its fill, so the source still reads by its colour.
- The struck bell in `tint` stands beside the pill. It is taller than the pill and lies over the line, so the pill and the callsign sit where they sit on every other row.
- The whole callsign cell is the touch target of the bell.
- It is compared in both themes.

## 29. Home, altitude STD

![Home, altitude STD](screens/800x480-touch/light-29-home-altitude-std.png)

The scene of screen 1 with the Altitude readout. After every start the altimeter is in STD: the barometer symbol, the flight level "022" and the pill "FL". The value ends where the track button ends. Proposed.

## 30. Home, altitude QNH

![Home, altitude QNH](screens/800x480-touch/light-30-home-altitude-qnh.png)

QNH 1018 is set: the altitude "2340" and the pill "QNH1018". QFE shows the same way, "QFE971".

## 31. Home, altitude QNH in inHg

![Home, altitude QNH in inHg](screens/800x480-touch/light-31-home-altitude-inhg.png)

The same setting in inHg: "QNH30.06".

## 32. Altimeter

![Altimeter](screens/800x480-touch/light-32-altimeter.png)

Opened by the middle of the header. The page of the Altimeter setting, proposed.

- The navigation bar holds four places and the unit in `tint`, a tap on the unit switches hPa and inHg.
- The digits, delete and Save are those of the number page. Where the letters would be: the modes QNH, QFE and STD. A mode shows at once, Save applies it.
- Under each mode the altitude its suggested setting shows, over that setting: QNH from the GNSS height, QFE the pressure here, STD 1013. A tap types the setting into the field and keeps the mode.
- QNH is chosen and nothing is typed: the header shows the flight level.

## 33. Altimeter, QNH typed

![Altimeter, QNH typed](screens/800x480-touch/light-33-altimeter-typed.png)

1018 is typed. Save is blue, and the header already shows what Save sets.

## 34. Altimeter, QFE on the ground

![Altimeter, QFE on the ground](screens/800x480-touch/light-34-altimeter-qfe.png)

QFE is chosen on an airfield at 1130 ft pressure altitude.

## 35. Altimeter, STD

![Altimeter, STD](screens/800x480-touch/light-35-altimeter-std.png)

STD takes no setting: the field shows 1013 in `grid`, the keys and delete are in `grid` and take no tap. Save is blue and applies STD.

## 36. Altimeter, QNH typed in inHg

![Altimeter, QNH typed in inHg](screens/800x480-touch/light-36-altimeter-inhg.png)

In inHg a fixed point stands between the second and the third place. Four digits are still typed, 3006 for 30.06.

## 37. Altimeter without GPS fix

![Altimeter without GPS fix](screens/800x480-touch/light-37-altimeter-no-fix.png)

Without a 3D fix there is no GNSS height, so QNH has no suggestion and its column is empty.

