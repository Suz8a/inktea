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

**One tap on a word opens its definition**, with no pressing and holding or selecting first:

| 1. Tap 名前 | 2. It opens | 1. Tap “book” | 2. It opens |
| :-: | :-: | :-: | :-: |
| <img src="docs/images/inktea/tap-japanese.png" alt="A tap marked on the word 名前 in a vertical Japanese page" width="200"> | <img src="docs/images/inktea/japanese-lookup.png" alt="The Japanese dictionary pop-up for 名前" width="200"> | <img src="docs/images/inktea/tap-english.png" alt="A tap marked on the word book in an English page" width="200"> | <img src="docs/images/inktea/english-lookup.png" alt="The dictionary pop-up for book" width="200"> |

The orange circles show where the finger taps; they are not drawn on the reader.

| Home, inktea theme | Reading habits |
| :-: | :-: |
| <img src="docs/images/inktea/home.png" alt="Home screen in the inktea theme" width="200"> | <img src="docs/images/inktea/reading-stats.png" alt="Reading statistics, Habits tab" width="200"> |

Simulator captures with sample reading data; a real e-ink screen looks a little different. The text
comes from the openings of Natsume Soseki's *I Am a Cat* and Lewis Carroll's *Alice's Adventures
in Wonderland* (both public domain). The English definition is from a small test dictionary.
The Japanese dictionary entry is from
[JMdict](https://www.edrdg.org/jmdict/j_jmdict.html), © Electronic Dictionary Research and
Development Group, [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/), with an example
sentence from [Tatoeba](https://tatoeba.org) ([CC BY 2.0 FR](https://creativecommons.org/licenses/by/2.0/fr/)).
Dictionaries are not included with inktea.

## What inktea adds

### For any language

These apply to English, Spanish and other horizontal books as well as Japanese.

- **One tap to look up a word**, with your StarDict dictionaries. CrossInk looks words up by pressing
  and holding; that still works.
- **Title Size** (**Settings > Reader > Font Options**): show chapter titles as the book asks, at
  your text size or smaller. It does not change vertical pages.
- **Less background grain:** anti-aliased pages turn with the normal fast update followed by the
  gray step. **Settings > Reader > Font Options > One-Pass Text Smoothing** restores the single
  update.
- Closing a dictionary pop-up that uses a different font from the book is faster.
- Faster waking when a UI Fallback Font is selected.
- The inktea theme and redesigned statistics, described below.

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

- Page turns by tap and swipe still work between words.
- In Japanese books the word stays highlighted while the panel is open, a word that continues on the
  next page is looked up whole, and a short message shows while the panel is being prepared.
- **Japanese:** a panel in the style of Yomitan-based readers, with conjugations undone, readings,
  pitch accent (if the dictionary has it), tags, senses, examples and kanji pages.
- One tab per dictionary, changed by tapping a tab or swiping across the panel.
- Look up a word inside an entry in a second panel on top.
- Grammar dictionaries you provide in Yomitan format.
- Choose which Japanese dictionaries appear and in what order.
- Dictionary font setting, with a fallback font for missing characters.
- **English, Spanish and other languages:** the same tap opens CrossInk's StarDict pop-up.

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

- The statistics Library tab lists only books you are still reading, and vertical books offer to be
  marked as finished.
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

To publish a release, follow [Releasing](docs/development/releasing.md).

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
