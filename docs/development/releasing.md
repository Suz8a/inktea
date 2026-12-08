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
4. Create a GitHub release tagged `vX.Y.Z` on that commit and attach all three files. Don't mark it
   as a draft or pre-release, or the reader won't find it.
5. In the description, list inktea's changes apart from those inherited from CrossInk, and add a
   **License** section as described under [License](../../README.md#license).

**Don't publish the firmware file without the other two:** it is distributed under the GPL.

The repository must be public for the reader to see its releases.
