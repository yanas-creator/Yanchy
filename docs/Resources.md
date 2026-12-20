# Resources

All the fonts and images that are used are generated from files contained in the `resources/` directory.

## Directory structure

Inside `resources/` directory:

- `fonts/`: TTF fonts, one sub-directory per pixel size (`fonts/6/`, `fonts/8/`, …). A `fonts/private/` sub-directory (gitignored) is included when present.
- `images/`: PNG images, scanned recursively. An `images/private/` sub-directory (gitignored) is included when present.
- `ext_fonts.txt`: the Latin-1 font selection (see below). Managed by the generator, hand-editable.

The generator is `tools/resources.sh`, which converts the files into code stored within `src/resources.h` (a legacy wrapper `resources/generate.sh` still exists). Run `./tools/resources.sh --help` for every flag.

## Generating

Run the generator after adding or changing fonts/images:

```bash
./tools/resources.sh              # interactive menu (or generate everything if no terminal)
./tools/resources.sh -i           # force the interactive menu
./tools/resources.sh --fonts      # fonts only
./tools/resources.sh --images     # images only
./tools/resources.sh --list       # list discovered assets + symbol names (dry run)
./tools/resources.sh --check      # verify src/resources.h is up to date (no write)
```

The interactive menu lets you regenerate fonts and/or images, list assets, check the header, or choose which fonts are Latin-1.

## Latin-1 vs ascii fonts

By default every font is generated for ASCII only (`0x20`–`0x7E`), which keeps `resources.h` small. A font can instead be generated for the full Latin-1 range (`0x20`–`0xFF`) so accented characters render with their real glyph. Notes/Vault fold UTF-8 text to Latin-1, so the fonts they use are extended.

The selection lives in `resources/ext_fonts.txt` — one path per line, relative to `resources/fonts/` (e.g. `8/Roboto_Condensed_Regular.ttf`). Pick it interactively via the menu (**Choose Latin-1 fonts**, checkbox picker: space/x toggle, `a` all, `n` none, enter saves), or edit the file by hand. `--list` marks each font `[Latin-1]` or `[ascii]`. Each extended font adds ~224 glyphs, so only extend the fonts that need it.

## Adding fonts

To add font, place it inside `fonts/` directory. Every subdirectory has a number meaning the size of the font. Don't worry about duplicating the files. Don't forget to place license for the font you're using, preferably with the same name as the font file.

Font files have to follow snake_case as in words have to be separated with underscores, without whitespaces. To learn about snake_case go to [wikipedia](https://en.wikipedia.org/wiki/Snake_case)

After you run `tools/resources.sh`, you should be able to use the font. If the font name is `fonts/10/font_name.ttf` it should be available as `FONT_NAME_10`.

## Adding images

Script will work with colored images but to get predictable result it's preferred to place 1bit or monochrome images inside the `images/` directory. Images also follow snake_case.

After adding image for example `images/example_image.png` it should be available as `EXAMPLE_IMAGE_IMAGE` along with `EXAMPLE_IMAGE_IMAGE_WIDTH` and `EXAMPLE_IMAGE_IMAGE_HEIGHT` defines. (Maybe don't use word image in the file name please).