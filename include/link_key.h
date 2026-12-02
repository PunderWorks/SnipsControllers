#pragma once

#include <cstddef>

// Pure helpers for the XBee's Zigbee link key ("KY"), a 128-bit value the
// controller and the droid's radio must share for an encrypted network
// (EE=1). KY is write-only on the module, so the controller keeps its own
// copy per droid (droid_store.h), as hex, possibly short; the radio wants
// all 32 digits.
//
// People type the key as text, up to 16 characters: each character's
// ASCII code is one byte of the key, so "R2D2" is stored and sent as hex
// 52324432 (the radio left-pads it with zeros). A droid configured in XCTU
// needs that same hex, which the droid's options screen shows.
namespace LinkKey {

constexpr size_t kHexLength = 32;  // 128 bits
constexpr size_t kMaxTextLength = kHexLength / 2;  // one byte per character

// Uppercases and left-pads with zeros to kHexLength characters, writing
// them plus a null terminator into out (needs kHexLength + 1 bytes).
// Returns false, leaving out untouched, for null, empty, over-long or
// non-hex input, and for an all-zero key: KY=0 means the public,
// well-known Zigbee key, which is no protection at all (and a droid
// coordinator at its default EO=2 refuses joins with it).
bool normalize(const char *in, char *out);

// Text key -> the stored hex form: two uppercase hex digits per character,
// written with a null terminator into out (needs kHexLength + 1 bytes).
// Trailing spaces are dropped, so an invisible space can't make two keys
// differ. Returns false, leaving out untouched, for null input, text that's
// empty once trimmed, or more than kMaxTextLength characters.
bool hexFromText(const char *text, char *out);

// Stored hex -> the text it was typed as, for display, written with a null
// terminator into out (needs kMaxTextLength + 1 bytes). Returns false,
// leaving out untouched, when the hex isn't text that could have been typed
// (odd length, a byte outside A-Z, 0-9, dash and space, or a trailing space):
// for example a key entered as raw hex before text entry existed. Show
// the hex then.
bool textFromHex(const char *hex, char *out);

}  // namespace LinkKey
