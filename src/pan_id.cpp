#include "pan_id.h"

#include <cstring>

#include "hex_field.h"

namespace PanId {

bool normalize(const char *in, char *out) {
  return HexField::normalize(in, kHexLength, out);
}

bool equivalent(const char *a, const char *b) {
  char normalizedA[kHexLength + 1];
  char normalizedB[kHexLength + 1];
  return normalize(a, normalizedA) && normalize(b, normalizedB) &&
         std::strcmp(normalizedA, normalizedB) == 0;
}

}  // namespace PanId
