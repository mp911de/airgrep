# Bands of the Conflict Indicator

Decided on 22 November 2026. The drawings come from `sketch/index.html`, block "Bands of the Conflict Indicator", and are rendered by `sketch/render_screens.swift` to `screens/<theme>-bands-*.png`.
The Bands in the pictures are set by hand. The sketch has no conflict engine. What the engine computes and why is in [ADR 0006](../adr/0006-conflicts-come-from-daidalus-and-belong-to-the-display.md).

![Bands, light](screens/800x480-touch/light-bands-sheet.png)

![Bands, dark](screens/800x480-touch/dark-bands-sheet.png)

## What it is

The conflict engine says more than which Target comes too close. It says which own tracks, ground speeds and altitudes lead into a conflict, also with a Target that raises no alert on the present course. A Band is such a range.

- One switch on System, "Conflict Indicator", turns it on. Off by default. The name is the same in German for now.
- A Band shows what to stay out of. Nothing on the screen says what to do: no arrow, no word, no number.
- With the switch off Home looks as without Bands, picture 0.
- Nothing moves. Wedges and tapes appear in place, as the alert bars do.

## Levels

| Level | Colour | Token |
|---|---|---|
| Preventive | Accent blue | `tint` |
| Corrective | Yellow | `yellow` |
| Warning | Red | `red` |

- Grey was tried for the preventive level. It is the colour of other traffic and of the empty tape, so blue took its place.
- A graver Band takes the place of a lesser one where both hold. No fill lies on another one.

## Track, on the radar

- A track Band is a wedge: a sector from 32 px off the own ship to the outer ring. The top of the radar is the own track, so a wedge at the top means the present track leads into the conflict.
- A wedge is a faint fill in the level colour and lies below rings, tails, dots, symbols and labels.
- A limit is a 2 px line in the level colour at half strength, mixed into `bg` and opaque, so the fill of the Band beside it does not tint it.
- Where two Bands meet, the limit is one line in the colour of the graver one.
- Wedge against section: a section is a line on the ring in full colour with a tick at each end, traffic lies there. A wedge is an area inside the ring, do not fly there.

The strength of the fill is the dial, `--band-<level>-fill` in the sketch:

| Level | Light | Dark |
|---|---|---|
| Preventive | 10 % | 18 % |
| Corrective | 16 % | 24 % |
| Warning | 10 % | 24 % |

Dark needs more: at 12 % the yellow wedge was nearly lost on black, and red must not be weaker than yellow.

## Tapes, in the strips

- A tape takes the place and the width of an alert bar, 16 px. It is as tall as the outer ring, 352 px.
- Altitude is at the right, ground speed at the left, as on an EFIS. Nothing is labelled.
- The middle is the own value. The mark there is a 4 px line in `label` with a `bg` outline, and it never moves.
- A tape has no scale. No convention tells a pilot what a subdivision means, so there is none. The pilot reads what is taken and which way is free.
- A stretch in conflict is in the full colour of its level. The rest of the tape is `control`.

| Tape | Side | Spans |
|---|---|---|
| Altitude | Right | ±2000 ft against the own altitude |
| Ground speed | Left | ±50 kt against the own ground speed |

Vertical speed has no tape: the engine computes no such Bands.

## Alert

- In a warning the blinking alert bars take the place of both tapes, as without Bands. The wedges stay.
- So the tapes show the preventive and the corrective level only.

## Recovery

- When every track is in conflict the whole disc is red. The way out is a gap in `bg` with a dashed edge in `green`, 3 px.
- Dashed and without fill, so it reads as an opening, not as a target to fly to.
- The dashed edge lies on the rings. Below them the outer ring would hide the part that runs along it.
- When every track leads out, the way out is all around: two dashed circles, the outer ring and the one around the own ship.

## Settings

Two rows in DISPLAY on System, below Track history.

| Row | German | Control | Default |
|---|---|---|---|
| Symbols | Symbole | Planes, Simple (Flugzeuge, Einfach) | Planes |
| Conflict Indicator | Conflict Indicator | Switch | Off |

Kept out of the settings, fixed in the firmware: the steps and the reach of the Bands (`DAIDALUS_BAND_` defines in `conflict.hpp`), the profile and its times, what the tapes span, colours and fills.

## Open

- **Cost on the device.** Sectors as filled arcs below the radar content, and their cost per frame in LVGL 9 on the ESP32-S3, are not measured.
- **Limit lines on dark** are dim at half strength. The dial is the share of the level colour in `.limit`. Not judged on the panel.
- **Yellow on light.** A yellow Target inside its yellow wedge is weak, the known yellow on white problem.
- **Symbols row in German.** "Flugzeuge | Einfach" reaches the edge of the row.
- **Tracks off.** Every picture has the track display on.
- **No GPS fix.** The engine computes no Bands then. What the tapes show is not drawn.
