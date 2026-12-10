#pragma once
#include <cstdint>
#include <string>

#include "I18nKeys.h"

class GfxRenderer;

// Small icons for custom status bar text. They are drawn from lines and rectangles at any size, so they follow the
// status bar text size and need no bitmap data. A template's "%i_book" evaluates to a two-byte marker
// (ICON_MARKER + 'A' + id) that the bar draws as the icon in place of text.
namespace StatusBarIcons {

constexpr char ICON_MARKER = '\x01';
// "[light]" / "[/light]" in a template evaluate to these; text and icons between them draw as light dotted gray.
constexpr char LIGHT_ON = '\x02';
constexpr char LIGHT_OFF = '\x03';

enum Id : uint8_t { Book, Bookmark, Clock, Battery, Hourglass, Page, Calendar, Chart, Count };

const char* tokenName(int id);  // "i_book", ...
StrId label(int id);
// -1 when name is not an icon token.
int idForToken(const char* name, size_t len);

void draw(const GfxRenderer& renderer, int id, int x, int y, int size, bool black = true);

// Text mixed with icon markers: width, draw (top-left of the text line) and a marker-free copy.
int iconSizeFor(const GfxRenderer& renderer, int fontId);
int measure(const GfxRenderer& renderer, int fontId, const char* text);
int drawSegments(const GfxRenderer& renderer, int fontId, int x, int y, const char* text, bool black = true);
std::string withoutIcons(const char* text);

}  // namespace StatusBarIcons
