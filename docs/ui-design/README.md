# User interface design

What was decided and what it looks like, for the 800x480 display and the Raspberry Pi Touch Display 2. The drawings are generated: change `sketch/index.html`, then render.

| Open | When |
|---|---|
| [state.md](state.md) | For the decisions that hold, what is open, and what the design asks of the firmware seam. |
| [design-language.md](design-language.md) | For the rules: colour roles, tokens, sizes, shape, motion, controls, symbols. |
| [screens.md](screens.md) | For each screen, what it shows and how the user moves between them. |
| [interaction.md](interaction.md) | For touch: tap, scroll and swipe, swipe actions, entry pages. |
| [screenplays/](screenplays/) | For what a finger does on the screens, one step a line and one short file for each thing shown: [tour.txt](screenplays/tour.txt) of every screen, [device-settings-saved.txt](screenplays/device-settings-saved.txt), [device-settings-restart-before-save.txt](screenplays/device-settings-restart-before-save.txt), [time-zone-automatic-off.txt](screenplays/time-zone-automatic-off.txt). |
| [guidance-bands.md](guidance-bands.md) | For the Bands of the Conflict Indicator: wedges on the radar, the altitude and the speed tape. |
| `sketch/index.html` | To change a screen. The sketch is the source of every value and of every picture. |
| `sketch/render_screens.swift` | To render `screens/<display>/` and `touch-zones/<display>/` from the sketch, with WebKit. Run it as it is. |
| `screens/800x480-touch/` | To look at a screen, and what `firmware/tools/check-screens.py` compares the display with. |
| `screens/rpi-1280x720-touch/` | The same screens for the Touch Display 2. No display is compared with them yet. |
| `touch-zones/<display>/` | To see what the finger may hit. Not in the repository: render them, or put `&zones` at the end of the address of the sketch. |
| `../../firmware/components/display/ui/fonts/tabular.py` | To change a font. It makes the font files of every display. The sketch and the display load the same files. |
| `../../firmware/tools/symbols/symbols.py` | To change a symbol. It draws every symbol for every display at its exact pixels, into `firmware/components/display/ui/images/<display>/`. The display builds its images from there. |
| `sketch/build_sym.py` | To pack those bitmaps into `sketch/sym.js` afterwards, so the sketch draws the same pixels. |
| `sketch/sf-templates/` | For symbols exported from the SF Symbols app. |
| `logos/` | For the logo drafts. |

## Making everything again

Run these from the root of the repository, in this order. All of it needs macOS.

| Step | Command | Needs |
|---|---|---|
| Fonts | `python firmware/components/display/ui/fonts/tabular.py --data` | fontTools, which the Python of macOS does not have: `python3 -m venv venv && venv/bin/pip install fonttools`, then run the script with `venv/bin/python`. The variable Inter at `/Library/Fonts/Inter-VariableFont_opsz,wght.ttf`, or `--source`. For `--data`, `lv_font_conv` 1.5.3: `npm install -g lv_font_conv@1.5.3`. |
| Symbols | `python3 firmware/tools/symbols/symbols.py` | Pillow, the Swift compiler of Xcode, and the SF symbols of macOS. |
| Symbols of the sketch | `python3 docs/ui-design/sketch/build_sym.py` | Nothing more. Run it after every run of `symbols.py`. |
| Pictures | `swift docs/ui-design/sketch/render_screens.swift` | Xcode. It writes the screens and the zone pictures of both displays and the three sheets beside the sketch. |
| Comparison | `cmake --build utility/build && python3 tools/check-screens.py`, from `firmware/` | A configured Utility build and Pillow. |

`sketch/index.html#display=rpi-1280x720-touch` shows the other display, `&zones` at the end of the address the touch zones, `&shot=light,4` one bare screen.
