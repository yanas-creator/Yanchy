# TODO

Backlog of next steps for the Yanchy firmware. Add items as needed.

## Sokoban: upgrade player sprite 8x8 -> 16x16

The current player sprite (`kWorkerSprite` in `src/MenuOptions/SokobanOption.cpp`)
is an 8x8 monochrome bitmap modeled on the elf character (tall domed cap). Upgrade
it to 16x16 for finer detail.

Goal: richer sprite — cap emblem, finer eyes, arms/hands, distinct boots — redrawn
from the reference character sheet (top-right elf).

Technical notes:
- Bitmap rows need 16 bits -> use `uint16_t` rows (2 bytes) instead of `uint8_t[8]`.
- `drawPlayer`: change pixel scale from `cs / 8` to `cs / 16`.
- Cells are 16-18px, so at scale 1 the sprite still renders ~16px (same footprint,
  4x more pixels). Keep it readable at the smallest cells.
- Keep the white halo readable when the figure stands on a goal cell.
- Redraw the 16x16 pixel art from the reference sheet.

(Mirrored as a `TODO` comment next to `kWorkerSprite` in the source.)

## Dice Roll: animate the dice roll — DONE (v1.14.0)

Implemented in `DiceOption::onSelectButtonPressed`: 3 intermediate faces
with a zig-zag tumble offset, partial refresh per frame, landing on the
caller's redraw. `getDescription` shows "Rolling..." while animating.