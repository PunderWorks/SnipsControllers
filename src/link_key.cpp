#include "link_key.h"

#include <cstring>

#include "hex_field.h"

namespace LinkKey {

bool normalize(const char *in, char *out) {
  char padded[kHexLength + 1];
  if (!HexField::normalize(in, kHexLength, padded)) return false;
  bool allZero = true;
  for (size_t i = 0; i < kHexLength; ++i) {
    if (padded[i] != '0') allZero = false;
  }
  if (allZero) return false;
  std::memcpy(out, padded, kHexLength + 1);
  return true;
}

}  // namespace LinkKey
