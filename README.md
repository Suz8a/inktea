# inktea

A personal e-reader firmware for the **Xteink X4 Pro**, for reading in Japanese, English and
Spanish. It is [CrossInk](https://github.com/uxjulia/crossink) (itself a fork of
[CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader)) with vertical
Japanese reading and tap lookup brought over from
[Matcha Reader](https://github.com/eszter007/matcha-reader), plus its own theme and new study,
statistics and e-ink changes.

This is not an official CrossInk, CrossPoint or Matcha Reader release. Please don't send inktea
problems to those projects. The boot and sleep screens show the inktea logo, but some settings
and messages still say CrossInk.

**[Download the latest release](https://github.com/Suz8a/inktea/releases/latest)** and see
[Install](#install).

## What inktea adds

### inktea theme

Pick it in **Settings > Display > UI Theme**. The other themes are unchanged.

- Outlined, rounded cards and rows, with no large black areas, made for e-ink.
- Redesigned Home, Settings, Library and Files, Reading Stats, reader menu, Japanese lookup panel,
  Wi-Fi and transfer screens, keyboards and sleep screens.
- **Home Cover:** show a default cover drawn by the reader instead of the book's own, in six styles.

### Vertical Japanese

- Vertical columns (tategaki), right to left, with furigana from the book.
- **Vertical Japanese** setting: automatic for right-to-left books, always or never.
- Furigana on/off and furigana size.
- **Text Anti-Aliasing** applies to vertical pages too.
- Kinsoku line-breaking rules, rotated punctuation, small kana placement and sideways Latin text.
- Two- and three-em dashes and the half-width long-vowel mark drawn correctly in vertical columns.
- Long-press highlighting, with **Highlight** and **Look Up**. Highlights also show in horizontal
  reading.
- Percentage, bookmark and highlight jumps inside a vertical chapter.

### Tap a word to look it up

- One tap on a word opens its definition. Page turns by tap and swipe still work between words.
- In Japanese books the word stays highlighted while the panel is open, a word that continues on the
  next page is looked up whole, and a short message shows while the panel is being prepared.
- **Japanese:** a panel in the style of Yomitan-based readers, with conjugations undone, readings,
  pitch accent (if the dictionary has it), tags, senses, examples and kanji pages.
- One tab per dictionary, changed by tapping a tab or swiping across the panel.
- Look up a word inside an entry in a second panel on top.
- Grammar dictionaries you provide in Yomitan format.
- Choose which Japanese dictionaries appear and in what order.
- Dictionary font setting, with a fallback font for missing characters.
- **English, Spanish and other languages:** the same tap opens CrossInk's StarDict lookup.

### Study words

- Save a word from the panel with the bookmark button beside it, together with its sentence and book.
- Browse and remove saved words in **Japanese Study Words**.
- **Export for Anki** writes `Japanese Study Words.txt` to the SD card.

### Reading Insights

- Overview, Books and Japanese tabs, and a page for each book.
- Streaks, time by language, progress and daily time per book, likely finish date, series and
  authors, Japanese characters per hour, lookups and study words.
- With the inktea theme the statistics are laid out as Book, Habits, Totals, Library and Japanese
  tabs.
- Needs the clock to be set. Layout ideas come from KOReader's Reading Insights plugin.

## Other changes

- **Title Size** (**Settings > Reader > Font Options**): show chapter titles as the book asks, at
  your text size or smaller. It does not change vertical pages.
- Faster waking when a UI Fallback Font is selected.
- The statistics Library tab lists only books you are still reading, and vertical books offer to be
  marked as finished.
- **Less background grain:** anti-aliased pages turn with the normal fast update followed by the
  gray step. **Settings > Reader > Font Options > One-Pass Text Smoothing** restores the single
  update.
- Reading time, sessions and pages are counted in vertical books.
- The reading font is kept after a lookup that uses a different dictionary font.
- Vertical text keeps its spacing after lookups and setting changes.
- E-ink friendlier lookup panel and selection, with fewer solid black areas.

See the [changelog](CHANGELOG.md) for details.

## Status

Only the **X4 Pro** is supported by inktea. The code for CrossInk's other readers is still in the
repository, but these changes have not been tested on them.

- Vertical reading, tap lookup, highlighting and the inktea theme have been used on a real X4 Pro.
- Several newer screens and changes have only been tried in the simulator, including some Wi-Fi and
  transfer screens, and updating over Wi-Fi has not been tested.
- The automated tests have not been run on these changes.

Known limits:

- Vertical pages skip images and CSS block styling.
- A vertical chapter is laid out each time it is opened and held in memory.
- Vertical and horizontal page numbers differ; switching keeps your approximate place.

## Install

Back up your SD card first. These files are only for the **X4 Pro**.

### From a release

This is for a reader that already runs inktea, CrossInk or CrossPoint.

1. Download `firmware-x4-pro.bin` from the
   [latest release](https://github.com/Suz8a/inktea/releases/latest).
2. Copy it to the SD card.
3. On the reader, open **Settings > System > SD Card Firmware Update**, choose the file and confirm.
   Don't turn the reader off until it finishes.

Moving from CrossInk or CrossPoint this way has not been tested. On a reader with the manufacturer's
firmware, install CrossInk first (see [Installation](docs/installation.md)), then follow these steps.

Once inktea is installed, **Settings > System > Check for Updates** looks for new inktea releases
over Wi-Fi. To go back to CrossInk, see [Installation](docs/installation.md).

### Build it yourself

You need [PlatformIO](https://platformio.org/) (see
[Getting Started](docs/development/getting-started.md)).

```bash
git clone --recursive https://github.com/Suz8a/inktea.git
cd inktea
pio run -e x4-pro
```

Connect the reader by USB and flash it:

```bash
pio run -e x4-pro -t upload
```

You can instead copy `.pio/build/x4-pro/firmware.bin` to the SD card and update from there.

The build patches the `freeink-sdk` submodule (see `scripts/patch_freeink_text_aa.py`), so Git
shows the submodule as modified afterwards.

To try it on a computer, build `pio run -e x4-pro-simulator` ([Simulator](docs/simulator.md)).

## Publishing an update

The reader's update check reads the latest release of this repository. To publish one, replacing
`X.Y.Z` with a version higher than the last release:

1. Move the changes under a `## [X.Y.Z] - date` heading in [CHANGELOG.md](CHANGELOG.md), commit and
   push.
2. Build with that version:

   ```bash
   CROSSINK_RELEASE_VERSION=X.Y.Z pio run -e x4-pro
   ```

3. Prepare these files, matching exactly what was built:
   - `firmware-x4-pro.bin`: a copy of `.pio/build/x4-pro/firmware.bin`.
   - `THIRD-PARTY-NOTICES.txt`: every license and copyright notice for what is in the binary, with
     the inktea tag and `freeink-sdk` revision it was built from.
   - `inktea-X.Y.Z-library-sources.tar.xz`: the downloaded libraries in `.pio/libdeps/x4-pro`.
4. Create a GitHub release tagged `vX.Y.Z` on that commit and attach all three files. Don't mark it
   as a draft or pre-release, or the reader won't find it.
5. In the description, list inktea's changes apart from those inherited from CrossInk, and add a
   **License** section as described under [License](#license).

**Don't publish the firmware file without the other two:** it is distributed under the GPL.

The repository must be public for the reader to see its releases.

## Fonts and dictionaries

Dictionaries and Japanese fonts are **not included**.

1. **Font:** the built-in reading fonts have no Japanese. Add a Japanese font to the SD card and
   select it for your Japanese books.
2. **Japanese dictionaries:** put them in `/dictionaries/jp/`. Convert Yomitan dictionaries with
   `tools/dict_convert/convert_jmdict.py`.
3. **English and Spanish:** add StarDict dictionaries under `/dictionaries/` and select one in
   **Settings > Reader > Dictionary** or per book.

Full steps: [Japanese reading and tap lookup](docs/japanese-reading.md). Only use dictionaries you
have the right to use.

## Inherited from CrossInk

Library, reading fonts, themes, bookmarks, clippings, reading statistics, button remapping, file
transfer and more come from CrossInk. See the [User Guide](docs/user-guide.md),
[Reader Features](docs/reader-features.md), [Controls](docs/controls.md) and
[Dictionary](docs/dictionary.md).

## Credits

- [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), by Dave Allie and
  the CrossPoint Reader organization: the original firmware.
- [CrossInk](https://github.com/uxjulia/crossink), by uxjulia and contributors: the base of inktea.
- [Matcha Reader](https://github.com/eszter007/matcha-reader), by Eszter Schuffert and contributors:
  the vertical layout engine, the Japanese dictionary engine and the dictionary converter.

## License

The source code, including the parts from CrossInk, CrossPoint and Matcha Reader, uses the
[MIT License](LICENSE). Third-party code, fonts, icons and data keep their own licenses; see
[`licenses/`](licenses), the license files next to the bundled assets, and the `freeink-sdk`
submodule.

A compiled firmware file includes [wolfSSL](https://github.com/wolfSSL/wolfssl) (GPL), so a
firmware binary you distribute is covered by [GPLv3](licenses/GPL-3.0.txt) as a whole. Share it
only together with the matching source code (including the `freeink-sdk` revision, the patch
scripts in `scripts/` and the downloaded libraries) and the third-party notices. Some libraries
use the [LGPL](licenses/LGPL-2.1.txt).

Dictionaries are not part of this project and are not covered by these licenses.
