# Wiring

| File | What it is |
|---|---|
| `v1-as-built.json` | The rig as wired on 2026-11-30, read from bench photos and corrected by hand: Teensy pins 2, 3, 6, 9 through 1 kohm straight to the servos, 470 uF 16 V at every servo plug. |
| `v2-planned.json` | Next step from the install plan in `docs/progress-notes.md`: 74AHCT125 on the big breadboard (rows 10-16), 10 kohm pulldowns on its inputs, the 1 kohm moved to its outputs, 100 nF at the chip. Built 2026-12-01; the drawing is not yet updated to match. Known difference: the Teensy GND wire is in hole A11 of the Teensy breadboard (the first place gave no real ground, `docs/bench-issues.md` section 0). To confirm from the board: the bench photos suggest the 1 kohm are still on the chip inputs, not its outputs. |
| `wiring-board.html` | The editor these files come from. Opened locally it keeps its drawing in the browser only. |
| `planned-schematic.html` | The full planned schematic, including the sensor circuits. |

In the JSON, each wire joins two pins written `<part id>.<side><index>`: `L` is a part's left pin column, `R` its right one, counted from 0 at the top.
On a breadboard, index 0 and 1 are the + and - rails and row `n` is index `n + 1`.
