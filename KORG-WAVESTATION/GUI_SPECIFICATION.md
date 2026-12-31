# GUI specification

The authority is the mock-up supplied by the project owner (2000 x 672), checked against the supplied photograph of the real keyboard. Neither image is in
the repository. Every position is in `SOURCE/plugin/PanelMap.h`, in the mock-up's own coordinates. Everything is drawn from vectors at the size of the
window, so there is no enlarged bitmap at any scaling.

## Coordinate map (excerpt)

| Element | Place |
|---|---|
| Joystick | centre 241, 205; reach 62 |
| Volume | 468 to 492, 143 to 267 |
| Cursor keys | around 623, 204 |
| Display module / LCD | 713, 138, 507 x 132 / 827, 164, 272 x 80 |
| Soft keys | y 294, x 851 to 1082, step 46.2 |
| Dial | centre 1290, 202; radius 42 |
| Keypad | columns 1401, 1450, 1499; rows from 153, step 36 |
| JUMP/MARK | 1603, 243 |
| Wheels | 74 and 155, from 454 to 595 |
| Keys | 249 to 1890, 372 to 652; 61 keys, C2 to C7 |

## Where the panel differs from the mock-up, and why

| Mock-up | Here | Reason |
|---|---|---|
| Keypad row `0 . ENTER`, digits on the keys | `– 0 ENTER`, labels above the keys | the photograph; the instrument needs a minus key |
| `START / MARK` | `• JUMP`, `•• MARK` | photograph and Player's Guide: one press jumps, two mark |
| `Bank:A Prf:A00`, "Wave Sequence" | `RAM1`, `ROM11`, `CARD`; two-digit numbers | KORG's bank names |
| Volume scale with two equal ends | bar above, point below | photograph |
| Legends on INC, DEC, COMPARE, EXIT | below the keys | photograph |
| `_ □ ×` | absent | a plug-in cannot control its host's window; dead buttons are not shown |
| LED always on | lit while COMPARE shows the stored version | function |
| Lettering | Archivo Narrow SemiBold, close to the original's condensed grotesque | an openly licensed font; the original font is not identified |

## Controls

| Control | Mouse | Wheel |
|---|---|---|
| Joystick | drag; double-click centres | |
| Volume, modulation wheel | drag | steps |
| Pitch wheel | drag, springs back | |
| Dial, LCD values | drag around / click the value | steps |
| Name, ◄ ►, BANK | list or step | previous / next performance |
| Keys | click, drag to glide; lower on the key is louder | |

Fields of the LCD can be clicked, and so can its soft keys. All pages except PERFORMANCE SELECT open in a large display, because 240 dots across 272 units
are too fine for small windows. Double-click the LCD to switch it.

## Automatic checks (`TESTS/plugin_tests.cpp`, `core_tests.cpp`)

Every label fits its box; no label, button or area overlaps another; every control answers to a click at its place; on every LCD page of every model no text
overlaps or is cut off, also after 60,000 random actions.
