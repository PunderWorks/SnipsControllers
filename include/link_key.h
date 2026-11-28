#pragma once

#include <cstddef>

// Pure helpers for the XBee's Zigbee link key ("KY"), a 128-bit value the
// controller and the droid's radio must share for an encrypted network
// (EE=1). KY is write-only on the module, so the controller keeps its own
// copy per droid (droid_store.h). Entered as hex, possibly short; the
// radio wants all 32 digits.
namespace LinkKey {

constexpr size_t kHexLength = 32;  // 128 bits

// Uppercases and left-pads with zeros to kHexLength characters, writing
// them plus a null terminator into out (needs kHexLength + 1 bytes).
// Returns false, leaving out untouched, for null, empty, over-long or
// non-hex input, and for an all-zero key: KY=0 means the public,
// well-known Zigbee key, which is no protection at all (and a droid
// coordinator at its default EO=2 refuses joins with it).
bool normalize(const char *in, char *out);

}  // namespace LinkKey
