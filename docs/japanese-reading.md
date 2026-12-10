---
title: Japanese Reading and Tap Lookup
nav_order: 6
---

# Japanese reading and tap lookup

This build of CrossInk adds two features from [Matcha Reader](https://github.com/eszter007/matcha-reader):

- **Vertical Japanese text (tategaki)** with **furigana** beside the kanji.
- **Tap a word to look it up.** In Japanese books this uses Matcha's Yomitan-converted dictionaries
  (JMdict / Jitendex, names, grammar, kanji). In English, Spanish and other books it uses CrossInk's
  StarDict dictionaries.

It targets the **Xteink X4 Pro** (`pio run -e x4-pro`), whose 8 MB PSRAM holds a whole vertical
chapter in memory.

## 1. Put a Japanese font on the card

The built-in fonts have no Japanese characters. Install one Japanese font and pick it as the reading
font for your Japanese books (**Settings > Reader > Font Options > Font Family**, or the font picker
inside the book):

- **Easiest:** download `inktea-japanese-fonts-X.Y.Z.zip` from the
  [latest release](https://github.com/Suz8a/inktea/releases/latest) and follow its `INSTALL.txt`. It
  has Klee One ready for reading and as the UI Fallback Font (see below). The release also has
  `inktea-atkinson-jp-font-X.Y.Z.zip`, one font for books that mix Latin text and Japanese.
- A `.cpfont` CJK family from [Inky](https://inky.crossink.dev/#downloads), copied to `/.fonts/`, or
- a static `.ttf`/`.otf` in its own folder such as `/fonts/Noto Serif JP/`. Each file must be
  **2 MiB or smaller**. Full Japanese fonts are larger, so make a subset on a computer first, for
  example with [fontTools](https://github.com/fonttools/fonttools):

  ```bash
  pip install fonttools
  pyftsubset NotoSerifJP-Regular.otf --output-file="NotoSerifJP-Regular-subset.otf" \
    --unicodes="U+0020-007E,U+00A0-00FF,U+2000-206F,U+3000-30FF,U+31F0-31FF,U+FF00-FFEF,U+4E00-9FFF" \
    --layout-features='vert,vrt2,ruby' --no-hinting
  ```

  If the result is still above 2 MiB, drop rare kanji (keep the Jōyō set) or use a `.cpfont`.

Chapter titles in the status bar and menus use CrossInk's interface font, which has no Japanese
either (they show as `�`). To fix that, copy a full Japanese font (up to 32 MiB, for example
Noto Sans JP Regular) to `/.crossink/languages/fonts/Noto Sans JP/` and select it in
**Settings > System > Device > UI Fallback Font**.

## 2. Install the dictionaries

### Japanese (Yomitan / Matcha format)

Copy the files to `/dictionaries/jp/` on the card:

```
dictionaries/
  jp/
    vocab.idx    vocab.dat    vocab.spx    vocab.title     # vocabulary (required)
    names.idx    names.dat    names.spx    names.title     # names (optional)
    grammar.idx  grammar.dat  grammar.spx  grammar.title   # grammar (optional)
    kanji.idx    kanji.dat    kanji.spx    kanji.title     # one entry per kanji (optional)
```

Ready-made files: `japanese-dictionaries.zip` from the
[Matcha dictionaries release](https://github.com/eszter007/matcha-reader-assets/releases/tag/dictionaries-2.0)
(unzip so the card holds `dictionaries/jp/`). To convert any Yomitan dictionary yourself
(Jitendex, JMnedict, KANJIDIC...), use the converter shipped in this repository:

```bash
python3 tools/dict_convert/convert_jmdict.py --input jitendex-yomitan.zip --output-dir /Volumes/SD/dictionaries/jp/
python3 tools/dict_convert/convert_jmdict.py --input jmnedict-yomitan.zip --name names --output-dir /Volumes/SD/dictionaries/jp/
python3 tools/dict_convert/convert_jmdict.py --input kanjidic-yomitan.zip --name kanji --output-dir /Volumes/SD/dictionaries/jp/
```

or the [Matcha Reader Tools](https://eszter007.github.io/matcha-reader-tools/) page in a browser.

Grammar dictionaries you use in Yomitan or Hoshi (for example DOJG and どんなときどう使う
日本語表現文型辞典) go in the grammar slot. Several merge into one file, and each entry keeps its
dictionary's name in the panel footer:

```bash
python3 tools/dict_convert/convert_jmdict.py --format yomitan --name grammar \
  --input dojg-consolidated-v1_01.zip --input "どんなときどう使う 日本語表現文型辞典_1_05.zip" \
  --output-dir "/Volumes/XTEINK SD/dictionaries/jp/"
```

A grammar entry shows its level, its sections (解説, 意味, 例文, 接続) and its examples. Dictionaries
appear in the order set below.

**Choose and order them:** Settings > Reader > **Japanese Dictionaries** lists every installed
Japanese dictionary (dictionaries merged into one file, like DOJG and Donna, are listed one by one).
Tap a dictionary to show or hide it in lookups, and tap ▲ / ▼ to change the order its pages appear
in; with buttons, Up/Down select, Confirm shows or hides, Left/Right move. The names dictionary
(JMnedict) starts hidden. The choice is saved in `/.crosspoint/jp-dictionaries.txt`.

**Dictionary font:** lookups use Settings > Reader > Font Options > **Dictionary Font** and
**Dictionary Font Size**. Characters that font lacks (Japanese in a Latin font) are drawn with the
**UI Fallback Font** (Settings > System > Device), so choose a Japanese font such as Klee One there.

### English, Spanish and other languages (StarDict)

Use CrossInk's normal StarDict setup: one folder per dictionary under `/dictionaries/`
(`/dictionaries/english-wiktionary/`, `/dictionaries/es-en/`, ...), each with `.ifo`, `.idx` and
`.dict`/`.dict.dz`. A StarDict dictionary is only used once it is selected: choose the global one in
**Settings > Reader > Dictionary**, and a different one
per book from the reader menu (**Book Dictionary**), for example Spanish for Spanish books. See
[Dictionary](dictionary.md). The `jp` folder is ignored by the StarDict list.

Keep all dictionaries in `/dictionaries/` (not `/.dictionaries/`), so both lookups find them.

## 3. Reading vertical Japanese

**Settings > Reader > Vertical Japanese**:

| Option | Effect |
| --- | --- |
| **Auto (RTL books)** (default) | A Japanese book whose spine is right-to-left (`page-progression-direction="rtl"`, the usual setting for novels) opens in vertical columns. Other Japanese books stay horizontal. |
| **Always** | Every Japanese book (language tag `ja`) opens vertically. |
| **Never** | Japanese books read horizontally, as in plain CrossInk. |

- Columns run top to bottom, right to left. Next page: swipe right, tap the left part of the
  screen, or the usual next-page buttons. The tap zones and swipes are mirrored, as for other
  right-to-left books.
- **Furigana** (on/off) and **Furigana Size** (40-70 % of the text) are in **Settings > Reader**.
  The book's own `<ruby>` readings are shown; the reader does not invent readings.
- Kinsoku rules, rotated punctuation, small kana placement and sideways Latin runs come from
  Matcha's layout engine. Images and CSS block styling are not drawn in vertical mode.
- **Text Anti-Aliasing** (**Settings > Reader**) smooths vertical pages, as it does horizontal
  ones (furigana changes very little). It adds a second screen update to each page turn; turn it off for faster
  turns.
- The **Line Spacing** setting widens or narrows the column gap. Font size, margins and font
  changes re-lay out the chapter and keep your relative position.
- A chapter is laid out when you open it (a few seconds for a long chapter, with the usual
  "Indexing" notice). Horizontal Japanese books also show furigana; that is CrossInk's own ruby
  support.

## 4. Tap a word to look it up

**Settings > Controls > Tap Word to Look Up** (on by default).

- While the panel is open the word stays marked on the page in light gray. A word that continues
  on the next page is looked up whole. "Looking up…" or "Loading dictionary…" shows while the
  panel is prepared.
- **Tap once on a word.** In a Japanese book a panel opens, laid out like Yomitan-based readers
  such as Hoshi:
  - the reading, with its **pitch accent** drawn over the kana (a line over the high morae and a
    short stroke where the pitch drops) when the vocabulary was converted with `--pitch`;
  - the headword, and the form on the page when it was conjugated (読む ← 読んでいました);
  - part-of-speech and usage **tags** as small labels, numbered **senses**, and example sentences
    with their translations;
  - the book's own furigana for the word when the dictionary reads it differently;
  - **one page per entry and per dictionary**: every vocabulary entry for the word (本 ほん, 本 もと),
    then grammar and names entries, then one page per kanji. The footer names the dictionary and
    the page (`Jitendex 1/3`).
- **Tabs** along the top of the panel jump between dictionaries (and the kanji pages); **×** closes
  it. The **bookmark button** beside the word adds the entry to Japanese Study Words with the sentence you
  tapped it in; its plus becomes a check once saved.
- **In the panel:** swipe left or right on the panel for the next or previous dictionary tab (with one
  tab it steps through entries), swipe up/down (or tap the
  right/left half) to scroll a long entry and move on to the next one, and **tap a Japanese word inside the entry** to look it
  up in a panel stacked on top (dots in the footer count the stack). **Back** returns to the
  previous panel; a tap outside the panel or **Confirm** closes them all.
- In English, Spanish and other books, a tap opens CrossInk's StarDict definition for the tapped
  word (with its alternate-form search, history and clipping tools).
- **In the panel:** tap the right or left half (or swipe, or use the page buttons) to page through
  a long entry; tap outside the panel, or press Back or Confirm, to close it.
- A tap between words, on the margins or status bar, and every swipe, still works as before
  (page turns, status bar toggle). If the book has no dictionary installed, taps only turn pages.
- Long-press works too, as in CrossInk.

## 5. Study words and Anki

**Japanese Study Words** (reader menu, or Settings > Reader) lists saved words, newest first. Tap one
to read its meaning, sentence and book, or remove it. **Export for Anki** writes
`Japanese Study Words.txt` to the top of the card; in Anki choose File > Import and pick it.

## 6. Highlighting in vertical books

Long-press a character to start a selection, tap another to extend it (swipe to turn pages, up to
three pages), then choose **Highlight**, **Look Up** or **Cancel**. Swipe up or down to move the
toolbar off the text. With Tap Word to Look Up turned off, the Long-press Word Action setting
decides what a long press does. **Create Clipping** in the reader menu works too, and saved
highlights are listed and removed under **View Clippings**.

## Limits of this fusion build

- Vertical mode keeps one chapter's pages in PSRAM while the chapter is open; it is meant for the
  X4 Pro and other PSRAM boards, not the X3/X4.
- Images inside vertical chapters are skipped.
- Vertical page numbers differ from horizontal ones; switching modes maps your place by
  proportion within the chapter.

## Credits

Vertical layout engine (`lib/Epub/Epub/Vertical*`, `Kinsoku`, `Ruby*`, `blocks/VerticalTextBlock`),
the Japanese dictionary engine (`lib/Dict`, `lib/Memory/ResidentFiles`, `lib/hal/HalMemory`) and
`tools/dict_convert` are from [Matcha Reader](https://github.com/eszter007/matcha-reader) by
eszter007 and contributors, MIT licensed, like CrossInk and CrossPoint.
