#include "hex_field.h"

#include <cstring>

namespace HexField {

bool normalize(const char *in, size_t width, char *out) {
  if (in == nullptr || width > kMaxWidth) return false;
  const size_t length = std::strlen(in);
  if (length == 0 || length > width) return false;

  char padded[kMaxWidth + 1];
  const size_t padding = width - length;
  std::memset(padded, '0', padding);
  for (size_t i = 0; i < length; ++i) {
    const char c = in[i];
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F')) {
      padded[padding + i] = c;
    } else if (c >= 'a' && c <= 'f') {
      padded[padding + i] = static_cast<char>(c - 'a' + 'A');
    } else {
      return false;
    }
  }
  padded[width] = '\0';
  std::memcpy(out, padded, width + 1);
  return true;
}

}  // namespace HexField
