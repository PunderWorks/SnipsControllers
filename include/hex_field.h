#pragma once

#include <cstddef>

// Shared helper for hex parameters the user types in short and the XBee
// wants full width (PAN ID, link key): uppercases and left-pads with
// zeros to `width` characters, writing them plus a null terminator into
// out (needs width + 1 bytes). Returns false, leaving out untouched, for
// null, empty, over-long, or non-hex input.
namespace HexField {

constexpr size_t kMaxWidth = 32;

bool normalize(const char *in, size_t width, char *out);

}  // namespace HexField
