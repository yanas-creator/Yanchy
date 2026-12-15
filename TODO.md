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

## Ideas

- Export a clean color PNG of the elf character as a resource
  (`resources/images/`) if a colored representation is ever needed.