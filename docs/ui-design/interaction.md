# Interaction: gestures, scrolling, swipe actions

Requirements for touch input on the 800x480 display. The look is in [design-language.md](design-language.md), the screens are in [screens.md](screens.md).
Items marked *proposed* were chosen while writing this file and are not confirmed by Mark.

## Gestures

| Gesture | Where | Effect |
|---|---|---|
| Tap | Header zones, buttons, rows with a chevron, rows of a selection list, an uncovered action | Activates it. |
| Vertical drag | Traffic table, pages, lists, license text | Scrolls. |
| Horizontal drag | A traffic row | The row follows the finger and uncovers one action. |

Nothing else. No long press, no double tap, no two-finger gesture, no swipe from a screen edge.

## Pressed feedback

Everything that takes a tap answers the finger at once, as on iOS: it turns a tad grey while held.

- The element and its content get `pressed` mixed in. An element without a fill gets a veil of the same grey over its area.
- It shows when the finger lands and ends when it lifts, without a fade. It also ends when the touch turns into a scroll or a swipe, because then it is no tap.
- It applies to the header zones, round buttons, the back chevron, rows with a chevron, rows of a selection list, an uncovered swipe action and the bell of a muted row.
- A switch and a segmented control change their state instead, that is their feedback.
- Nothing that cannot be tapped ever shows it. Grey under the finger means a tap will do something.

## Telling tap, scroll and swipe apart

One touch is exactly one of tap, scroll or swipe. It is decided once and holds until the finger lifts.

1. The finger stays within `scroll-lock` of where it landed, on both axes: tap.
2. The first axis to travel `scroll-lock` wins. Vertical first: scroll. Horizontal first, on a traffic row: swipe.
3. After the lock the other axis is ignored. A scroll never turns into a swipe and a swipe never scrolls.
4. Horizontal drag where no swipe exists does nothing. It does not scroll and it does not tap.

| Knob | Start value | Meaning |
|---|---|---|
| `scroll-lock` | 16 pt: 16 px, 1.9 mm, and 24 px, 2.1 mm on the Touch Display 2 (*proposed*) | Travel before a touch stops being a tap. LVGL's default is 10 px, 1.2 mm, which a finger in turbulence passes without intent. |
| `swipe-commit` | half of `swipe-action`, 72 px | Row offset at release from which the row stays open. Below it the row returns. |
| `swipe-action` | 144 px | Width of the uncovered action. |

All three are tuned on the panel, in a moving aircraft if possible.

### How LVGL 9.6.0 supports this

Read from the source in `firmware/utility/build/_deps/lvgl-src` and run on a computer. Not tested on a device.

- A scroll starts when the movement along an axis the object may scroll reaches the scroll limit, and the direction is then held as vertical or horizontal. `src/indev/lv_indev_scroll.c:398-408`, default `LV_INDEV_DEF_SCROLL_LIMIT 10` in `lv_conf_template.h:676`, set per device with `lv_indev_set_scroll_limit()`.
- While an object is scrolling, gesture detection is skipped. `src/indev/lv_indev.c:1835`. So a scroll cannot also fire a swipe.
- The built-in gesture event fires once after 50 px of travel (`LV_INDEV_DEF_GESTURE_LIMIT`, `lv_conf_template.h:694`) and reports a direction. It does not make a row follow the finger.
- Built this way and checked on a computer: the table scrolls vertically only, each row is its own horizontally scrolling object. LVGL picks the table or the row by the axis that locks first.
- The widget snaps by itself when a scroll ends. LVGL's snapping lets a drag pull the last row up to the top of the table.
- Without elastic overscroll, one fast move can still carry the content past its end: `elastic_diff()` in `src/indev/lv_indev_scroll.c:660-662` does not limit a move towards the end. The widget takes the content back before it is drawn.

## Touch zones

A touch zone is what the finger may hit. It belongs to its element and is at least 64 points in each direction. The sketch holds the zones as a hidden layer and draws them with `&zones` at the end of the address: blue takes a tap, amber is swiped or scrolled. The pictures are in `touch-zones/`, one folder per display.

- The three header zones take the full width and the full height of the header on every display: the left third opens System, the right end of 216 points with sound, Wi-Fi and battery opens Wi-Fi and Battery, and the middle between them opens the Altimeter.
- The whole navigation bar goes back, not only the chevron.
- A row that goes deeper, holds a switch or is a choice of a list is a zone as a whole, from the leading edge of its group. A display-only row has none.
- A choice of a segmented control is a zone as wide as it is drawn and as tall as its row.
- The stepper: minus and plus are each a zone as tall as the row. Plus reaches from the segments to the trailing edge of the row, minus from 16 points before its disc to the segments. The segments are no zone.
- A radar button reaches the edges of the radar at its two outer sides. At the inner sides it grows by up to 16 points, as far as its corner stays off the inside of the outer ring: nothing at 800x480, 13 points on the Touch Display 2.
- A traffic row is dragged as a whole. An uncovered action is a zone of its own, and so is the callsign cell of a muted row.
- A sheet that scrolls is a zone to drag: System, the time zone lists, Licenses and a license text.
- What cannot act has no zone: a zoom button at the end of the ranges, a stepper button at its last step, Save while nothing is to save.

| Zone | 800x480-touch | rpi-1280x720-touch |
|---|---|---|
| Header, left third | 266⅔ by 64 pt, 31.2 by 7.5 mm | 284⁴⁄₉ by 64 pt, 36.9 by 8.3 mm |
| Header, middle | 317⅓ by 64 pt, 37.1 by 7.5 mm | 352⁸⁄₉ by 64 pt, 45.7 by 8.3 mm |
| Header, right end | 216 by 64 pt, 25.3 by 7.5 mm | 216 by 64 pt, 28.0 by 8.3 mm |
| Radar button | 88 to 89 by 72 pt, 10.3 by 8.4 mm | 101 to 101⅔ by 85 pt, 13.1 by 11.0 mm |
| Stepper minus, plus | 68 by 64 pt, 8.0 by 7.5 mm | 68 by 64 pt, 8.8 by 8.3 mm |
| Key of the keypad | 120 by 72 pt | 128⅔ by 72 pt |

The stepper buttons are the smallest zones on both displays.

## Radar buttons

- Plus and minus change the range by one step: 2, 4, 8, 16, 32 NM. Plus goes closer. The radar changes at once, without animation.
- At the end of the ranges the button stays in place with its symbol in `grid`. It takes no tap and shows no pressed feedback.
- The track button switches tails and dots on and off for all Targets. While they are on, its symbol is filled and in `tint`, and a 2 px ring in `tint` lies inside the disc. Off, it looks like the zoom buttons.
- The track button and the Track history switch on System are the same setting.
- The range and the track setting are stored and hold over a restart.
- The return to Home changes neither.

## Scrolling

- The traffic table scrolls when it holds more than six rows. The column header row stays fixed. The band "BEYOND 2 NM" is a row of half the height and scrolls with the rows.
- Rows snap, the table never rests on half a row.
- A 4 px indicator in `grid` colour at the right edge shows the position. It is visible only while the content moves.
- No elastic overscroll. Momentum after release is allowed and ends on a snap point. (*proposed*)
- The table returns to the top after 10 s without input, and at once when a target rises to advisory or alert. A row that asks for attention is never below the fold.
- While a finger is down, the table moves or a row is open, the order and the set of rows are frozen. Values in the rows keep updating. The new order is applied when the scroll or the swipe has ended and the row is closed. A row must not change its target under the finger.
- An action is bound to the target, by address and source, never to the row position.
- Pages scroll the same way. The System page scrolls as one sheet, both columns together. The navigation bar and the status header stay fixed.

## Swipe actions on a traffic row

| Swipe | Uncovers | Colour |
|---|---|---|
| Left | Mute, at the trailing edge | `tint`, text `on-tint` |
| Right | Own ship, at the leading edge | `green`, text `on-green` |

Red is not used. Red means act now, and neither action is an alert.

- Two steps: the swipe uncovers the action, a tap on it commits. No dialog. One accidental brush must not change what the display shows. (*proposed*, the alternative is to commit on a full swipe.)
- The action is 144 px wide and as tall as the row, so it is a full touch target.
- Only one row is open at a time. It closes on a tap elsewhere, on a scroll, or after 10 s without input.
- There is no permanent hint that rows can be swiped. Any horizontal touch moves the row, that is the discovery. Open, see README.

### Mute

For traffic the pilot knows is no conflict. The main case is circuit training: an aircraft waits on a taxiway, and a system that works from ADS-B positions cannot tell that it is on the ground and harmless, so every approach raises it again.
Mute here is for one target. The MUTE slider on the device is for all sound, shown in the header.

- Lasts 5 minutes, then the target counts again. No other rule ends or extends it. The value lives in code.
- A muted target makes no sound and raises no alert bars. Its row and radar symbol are grey. The word in the source pill is grey too, the pill keeps its fill.
- It keeps its place by distance and keeps showing live values.
- The row carries a struck bell in `tint` next to the source pill. A tap on it ends the mute. The touch target is the whole callsign cell, the glyph alone is too small for a finger.
- Swiping a muted row left uncovers Unmute in the place of Mute, same colour, with the plain bell. Both ways end the mute.

### Own ship

For the case that the device receives the aircraft's own transponder as traffic.

- Offered only for a target that is plausibly the own aircraft: within 0.5 NM horizontally and 1000 ft vertically. The firmware decides and flags the target. On other rows a swipe to the right does nothing. To be built later.
- Not offered without a GPS fix, because co-location cannot be checked.
- A tap stores the target's address as the own ICAO address, the same setting as System, Ownship. The target then leaves the table and the radar.
- Undo: System, Ownship, ICAO address.

## ICAO address entry

All of it is *proposed*. Screen 12.

- The page edits a draft. Only Save stores it, the back chevron drops it.
- The first key starts a new draft: a digit or letter replaces the stored address, delete empties the field.
- After that a key appends one character and delete removes the last one. A seventh character is ignored.
- Save is active when the draft has six characters and differs from the stored address. It stores the draft and returns to System.
- Save is also active on an empty draft when an address is stored. It then removes the address, and the System row shows "Not set".
- The page returns to Home after 30 s without input, see "Return to Home". The draft is dropped.
- Open: whether 000000 and FFFFFF are refused. Open: no feedback when a stored address matches no received target.

## Number entry

All of it is *proposed*. Screen 21. Altitude of System, Filter.

- The page edits a draft. Only Save stores it, the back chevron drops it.
- The first key starts a new draft: a digit replaces the stored value, delete empties the field.
- After that a digit appends and delete removes the last one. A digit beyond the four places is ignored. The places are the limit, 0 to 9999 ft.
- Save is active when the draft holds at least one digit and differs from the stored value. It stores the draft and returns to System.
- Altitude 0 switches the altitude filter off. The page says so in one line that is always there.
- The page returns to Home after 30 s without input, see "Return to Home". The draft is dropped.
- Open: leading zeros.

## Altimeter

All of it is *proposed*. Screens 32 to 37.

- The page opens on the mode in use. A tap on another mode shows it at once, Save applies it.
- A mode keeps the setting and the draft: from QNH or QFE to STD and back, and between QNH and QFE, the field shows what it showed before.
- The field edits a draft as on the number page. In hPa it takes 3 or 4 digits, 990 or 1018, without a leading zero. In inHg it takes 4 digits, the point is fixed.
- For QNH and QFE Save is active while a draft is typed only when it is complete and in range: 850 to 1099 hPa, 25.00 to 32.50 inHg. Without a draft it is active when a setting exists, from before or kept over a change of mode, and off without one. Save sets mode and setting and returns to Home.
- In STD the keys and delete take no tap. Save is always active, it applies STD and keeps the setting for later.
- What is in use already may be saved again: Save then returns to Home as well. Save is off only in the middle of an invalid draft, or for QNH and QFE without a setting.
- While the draft is complete and in range the header shows the altitude it gives.
- Under each mode a zone as wide as its segment and 64 points tall lies directly below the control. A tap types its setting into the field and keeps the mode, a setting below 1000 hPa as three digits. Without a suggestion, QNH without a 3D fix, it takes no tap.
- A tap on the unit switches between hPa and inHg and stores it. The setting and the draft are dropped, a setting is never converted to the other unit.
- The page returns to Home after 30 s without input. The draft is dropped.

## Callsign entry

All of it is *proposed*. Screen 13.

- A pilot knows the callsign of the aircraft, rarely its ICAO address. The address stays the key: position messages carry only the address.
- The firmware takes the address of the first target that sends the stored callsign and treats it as the own ICAO address from then on. To be built.
- FLARM targets carry no callsign in our data. They are covered when FLARM sends the same ICAO address, otherwise the hex keypad is the way.
- The match ignores dashes and spaces. There is no dash key: "D-EABC" is typed as "DEABC".
- Draft, first key, delete, Save, back and the return to Home work as on the ICAO address page. Save is active on one to eight characters.
- The keyboard follows the language of the user interface. A layout is a list of key rows per language. No setting selects the language yet.

## Time zone

All of it is *proposed*. Screens 4, 16 and 17.

- Automatic is on by default. The firmware then takes the zone from the GNSS position and uses UTC until it has detected one.
- With Automatic on the Time zone row is display only. It takes no tap and shows no pressed feedback.
- Switching Automatic off keeps the zone that is in use as the chosen zone, so the time does not jump. Switching it on again applies the detected zone at once.
- With Automatic off the Time zone row pushes the Time zone page. UTC and the detected zone are picked there directly. A region pushes the list of its zones, one page for every region.
- While no zone is detected the Detected row shows a dash, takes no tap and shows no pressed feedback.
- A tap on a zone, on UTC or on Detected stores it, applies it at once and returns to System. There is no Save key, because a tap is a complete choice.
- The back chevron goes up one level and changes nothing.
- The Time zone page opens at the top. The list of zones opens with the chosen zone in view.
- Picking Detected stores the zone found at that moment. It does not follow the position afterwards, that is what Automatic does.
- A zone the table holds no rule for is not listed. In the 2026f table these are `Africa/Casablanca` and `Africa/El_Aaiun`.
- Open: the offset beside each zone has to be worked out from its rule for the current time.
- Open: without a time zone table Automatic detects nothing and there are no regions to list.

## Info and licenses

- The System page has an Info section: Device ID, Version, Licenses.
- Device ID is the glossary term: `airgrep-` and the factory MAC. The glossary rules out "serial number", so the row is not named Serial.
- Version is the firmware version of the running image.
- Licenses pushes a list of every component in the shipped image with its license identifier. A row pushes the full license text, which scrolls.
- The list and the texts are generated by the build from what is linked, including fonts and icons. Nothing is maintained by hand. The entries in the sketch are samples.
- Flash size of the texts is not measured.
- The Licenses list and the text page return to Home after 30 s, see "Return to Home".

## Return to Home

No page stays for good. Without input the display returns to Home by itself.

| Page | After |
|---|---|
| System, Wi-Fi and Battery | 10 s |
| Licenses, license text, ICAO address, Callsign, Altitude, Altimeter, Time zone lists | 30 s, they are read or typed on |

Every touch starts the time again.
