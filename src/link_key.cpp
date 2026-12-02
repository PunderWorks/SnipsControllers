#include "link_key.h"

#include <cctype>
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

namespace {

// The characters the text entry offers (text_entry.cpp's alphanumeric set).
bool isKeyChar(char c) {
  return c == ' ' || c == '-' || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9');
}

int hexDigitValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  const char upper =
      static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  if (upper >= 'A' && upper <= 'F') return upper - 'A' + 10;
  return -1;
}

}  // namespace

bool hexFromText(const char *text, char *out) {
  if (text == nullptr) return false;
  size_t length = std::strlen(text);
  while (length > 0 && text[length - 1] == ' ') --length;
  if (length == 0 || length > kMaxTextLength) return false;
  static constexpr char kDigits[] = "0123456789ABCDEF";
  for (size_t i = 0; i < length; ++i) {
    const unsigned char byte = static_cast<unsigned char>(text[i]);
    out[2 * i] = kDigits[byte >> 4];
    out[2 * i + 1] = kDigits[byte & 0x0F];
  }
  out[2 * length] = '\0';
  return true;
}

bool textFromHex(const char *hex, char *out) {
  if (hex == nullptr) return false;
  const size_t hexLength = std::strlen(hex);
  if (hexLength == 0 || hexLength % 2 != 0 || hexLength > kHexLength) {
    return false;
  }
  char text[kMaxTextLength + 1];
  const size_t length = hexLength / 2;
  for (size_t i = 0; i < length; ++i) {
    const int high = hexDigitValue(hex[2 * i]);
    const int low = hexDigitValue(hex[2 * i + 1]);
    if (high < 0 || low < 0) return false;
    const char c = static_cast<char>(high * 16 + low);
    if (!isKeyChar(c)) return false;
    text[i] = c;
  }
  if (text[length - 1] == ' ') return false;
  text[length] = '\0';
  std::memcpy(out, text, length + 1);
  return true;
}

}  // namespace LinkKey
