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

> **Reading Japanese needs the font pack.** The firmware has no Japanese font built in, so Japanese
> books look almost blank until you add one. Download `inktea-japanese-fonts-X.Y.Z.zip` from the
> [latest release](https://github.com/Suz8a/inktea/releases/latest) and follow its `INSTALL.txt`
> (see [Add the Japanese font](#add-the-japanese-font)).

**[Download the latest release](https://github.com/Suz8a/inktea/releases/latest)** and see
[Install](#install).

**One tap on a word opens its definition**, with no pressing and holding or selecting first:

| 1. Tap 名前 | 2. It opens | 1. Tap “book” | 2. It opens |
| :-: | :-: | :-: | :-: |
| <img src="docs/images/inktea/tap-japanese.png" alt="A tap marked on the word 名前 in a vertical Japanese page" width="200"> | <img src="docs/images/inktea/japanese-lookup.png" alt="The Japanese dictionary pop-up for 名前" width="200"> | <img src="docs/images/inktea/tap-english.png" alt="A tap marked on the word book in an English page" width="200"> | <img src="docs/images/inktea/english-lookup.png" alt="The dictionary pop-up for book" width="200"> |

The orange circles show where the finger taps; they are not drawn on the reader.

| Home, inktea theme | Reading habits | Keyboard |
| :-: | :-: | :-: |
| <img src="docs/images/inktea/home.png" alt="Home screen in the inktea theme" width="200"> | <img src="docs/images/inktea/reading-stats.png" alt="Reading statistics, Habits tab" width="200"> | <img src="docs/images/inktea/keyboard.png" alt="The on-screen keyboard in the inktea theme" width="200"> |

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
  and holding; that still works. The tap is on by default; turn it off in **Settings > Controls >
  Taps & Gestures > Tap Word to Look Up**.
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
- **Home Cover:** show a default cover drawn by the reader instead of the book's own, in
  [six styles](#home-cover-styles).
- **A clearer keyboard:** outlined keys with space between them instead of a gray panel, and a framed
  text field. Wi-Fi passwords are hidden as you type, with an eye button to show them.

#### Home cover styles

Turn them on with **Home Cover** in **Settings > Display**, and pick one with **Default Cover Style**.
Library, the sleep screen and the reader keep the book's real cover.

| Plain | Title | Initial | Spine | Pattern | Page |
| :-: | :-: | :-: | :-: | :-: | :-: |
| <img src="docs/images/inktea/cover-plain.png" alt="Plain default cover" width="100"> | <img src="docs/images/inktea/cover-title.png" alt="Title default cover" width="100"> | <img src="docs/images/inktea/cover-initial.png" alt="Initial default cover" width="100"> | <img src="docs/images/inktea/cover-spine.png" alt="Spine default cover" width="100"> | <img src="docs/images/inktea/cover-pattern.png" alt="Pattern default cover" width="100"> | <img src="docs/images/inktea/cover-page.png" alt="Page default cover" width="100"> |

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

Dictionaries are **not included**. Only use dictionaries you have the right to use. Japanese fonts
are not built into the firmware either: they come as a separate download with each release.

### Add the Japanese font

Each [release](https://github.com/Suz8a/inktea/releases/latest) has two font packs:

- `inktea-japanese-fonts-X.Y.Z.zip`: **Klee One**, cut down to fit the reader, as the reading font
  and as the UI Fallback Font for Japanese chapter titles, menus and the dictionary pop-up.
- `inktea-atkinson-jp-font-X.Y.Z.zip` (optional, about 60 MB unzipped): **AtkinsonHyperlegibleJP**,
  one reading font for books that mix English or Spanish with Japanese.

1. **Unzip** the pack on your computer.
2. **Open the reader's SD card** (**Home > File Transfer > USB Drive**, or a card reader).
3. **Copy** the `Klee One JP` folder into `fonts/` on the card, and the `Klee One` folder into
   `.crossink/languages/fonts/`. `.crossink` is hidden: on a Mac press Cmd+Shift+. in Finder. Copy
   only the `Klee One` folder; don't replace the whole `.crossink` folder.
4. **Eject the card**, then on the reader choose **Settings > Reader > Font Options > Font Family**
   and **Dictionary Font**: *Klee One JP*, and **Settings > System > Device > UI Fallback Font**:
   *Klee One*.

The `INSTALL.txt` in each zip has the same steps. The fonts are under the SIL Open Font License
(`OFL.txt` in each zip). To use a different Japanese font, see
[Put a Japanese font on the card](docs/japanese-reading.md#1-put-a-japanese-font-on-the-card).

### Add the Japanese dictionaries

1. **Download** `japanese-dictionaries.zip` (about 32 MB, 136 MB unzipped) from the
   [Matcha dictionaries release](https://github.com/eszter007/matcha-reader-assets/releases/tag/dictionaries-2.0).
   It holds the vocabulary and names dictionaries.
2. **Unzip it** on your computer. You get a `dictionaries` folder with a `jp` folder inside.
3. **Open the reader's SD card.** On the reader choose **Home > File Transfer > USB Drive** and
   connect the USB cable, or put the card in a card reader.
4. **Copy the `dictionaries` folder** to the top level of the card. If the card already has one, copy
   only the `jp` folder into it. The files should end up like this:

   ```
   dictionaries/
     jp/
       vocab.idx  vocab.dat  vocab.spx
       names.idx  names.dat  names.spx
   ```

5. **Eject the card** on your computer before unplugging or removing it.
6. **Add the Japanese font** from the release's font pack, because the built-in fonts have no
   Japanese. See [Add the Japanese font](#add-the-japanese-font).
7. **Open a Japanese book and tap a word.**

To show, hide or reorder dictionaries, open **Settings > Reader > Japanese Dictionaries**. The names
dictionary starts hidden.

### Add your own Yomitan dictionaries

You can convert the `.zip` dictionaries you use with Yomitan or Hoshi Reader. You need Python 3 and
a copy of this repository. Run these from the repository folder, replacing `/Volumes/SD` with your
card's path:

```bash
python3 tools/dict_convert/convert_jmdict.py --input jitendex-yomitan.zip --output-dir /Volumes/SD/dictionaries/jp/
```

Add `--name kanji` for a kanji dictionary, or `--name grammar` for grammar dictionaries. Each name
holds one set of files, so converting again with the same name replaces it. To keep several grammar
dictionaries, convert them in one command:

```bash
python3 tools/dict_convert/convert_jmdict.py --format yomitan --name grammar --input first.zip --input second.zip --output-dir /Volumes/SD/dictionaries/jp/
```

More detail: [Japanese reading and tap lookup](docs/japanese-reading.md#2-install-the-dictionaries).

### English, Spanish and other languages

Add each StarDict dictionary in its own folder under `/dictionaries/`, then select it in
**Settings > Reader > Dictionary**, or per book from the reader menu.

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
