"""
Turn anti-aliased pages on the X4 Pro with the ordinary fast B/W update, then apply the gray step.

The UC8279 driver otherwise follows a smoothed page with a settle update (or a redrive of every pixel) that
also pulses the white background, which showed as grain on each page turn. Image pages keep the stock
behavior. The change is applied to the pinned FreeInk SDK submodule at build time.
"""

import os
import sys

DRIVER = os.path.join("freeink-sdk", "libs", "display", "FreeInkDisplay", "src", "driver", "Uc8279X4Driver.cpp")
MARKER = "CrossInk: plain B/W base for text anti-aliasing"

PATCHES = (
    (
        "  if (fallback != RefreshMode::Fast || !_grayRefreshedOnce || !_oldPlaneValid || _needFullClear) {\n",
        f"  // {MARKER}\n"
        "  if (BoardConfig::ACTIVE.board == BoardConfig::Board::XteinkX4Pro || fallback != RefreshMode::Fast ||\n"
        "      !_grayRefreshedOnce || !_oldPlaneValid || _needFullClear) {\n",
    ),
    (
        "  _redriveAfterGray = !_directGrayPass;\n",
        f"  // {MARKER}: only image passes are followed by a redrive on the X4 Pro.\n"
        "  _redriveAfterGray =\n"
        "      !_directGrayPass && (image || BoardConfig::ACTIVE.board != BoardConfig::Board::XteinkX4Pro);\n",
    ),
)


def patch_source(source):
    """Return the patched driver source, or the source unchanged when it is already patched."""
    if MARKER in source:
        return source
    for old, new in PATCHES:
        if source.count(old) != 1:
            raise ValueError(f"expected exactly one match for: {old.strip()}")
        source = source.replace(old, new)
    return source


def apply(project_dir):
    path = os.path.join(project_dir, DRIVER)
    with open(path, "r", encoding="utf-8", newline="") as file:
        source = file.read()
    try:
        patched = patch_source(source)
    except ValueError as error:
        # Building without the change would silently bring the grain back.
        sys.exit(f"patch_freeink_text_aa: {DRIVER} changed upstream; update the patch ({error})")
    if patched != source:
        with open(path, "w", encoding="utf-8", newline="") as file:
            file.write(patched)
        print("patch_freeink_text_aa: patched the UC8279 X4 driver")


try:
    Import("env")  # noqa: F821 - provided by PlatformIO
except NameError:
    if __name__ == "__main__":
        apply(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
else:
    apply(env["PROJECT_DIR"])  # noqa: F821
