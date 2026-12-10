---
title: Releasing
parent: Development
nav_order: 8
---

# Publishing a release

The reader's update check reads the latest release of this repository. To publish one, replacing
`X.Y.Z` with a version higher than the last release:

1. Move the changes under a `## [X.Y.Z] - date` heading in [CHANGELOG.md](../../CHANGELOG.md), commit and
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
   - The font packs, `inktea-japanese-fonts-X.Y.Z.zip` (Klee One for reading and as the UI Fallback
     Font) and `inktea-atkinson-jp-font-X.Y.Z.zip` (AtkinsonHyperlegibleJP). Each holds the card
     folders, an `INSTALL.txt` and the font licence (`OFL.txt`). The firmware has no Japanese font
     built in, so readers without these see Japanese books almost blank. The maintainer's
     `dev-tools/build-font-pack.py X.Y.Z` (outside this repository) builds them with their checksums.
4. Create a GitHub release tagged `vX.Y.Z` on that commit and attach all these files. Don't mark it
   as a draft or pre-release, or the reader won't find it.
5. In the description, list inktea's changes apart from those inherited from CrossInk, and add a
   **License** section as described under [License](../../README.md#license). Say that Japanese
   needs a font and link the two font packs.

**Don't publish the firmware file without the other two:** it is distributed under the GPL.

The repository must be public for the reader to see its releases.
