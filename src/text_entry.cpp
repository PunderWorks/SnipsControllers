#include "text_entry.h"

#include <cstring>

namespace {
// Entry starts each new slot on the space, so the dash at the end is one
// press of Up away (wrapping backward) — droid names like "R2-D2" use it.
constexpr const char *kAlphanumericCharset =
    " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
constexpr const char *kHexCharset = "0123456789ABCDEF";
}  // namespace

TextEntryWidget::TextEntryWidget(CharSet charSet, size_t maxLength) {
  reset(charSet, maxLength);
}

void TextEntryWidget::reset(CharSet charSet, size_t maxLength) {
  if (charSet == CharSet::kHex) {
    charset_ = kHexCharset;
  } else {
    charset_ = kAlphanumericCharset;
  }
  charsetLength_ = std::strlen(charset_);
  maxLength_ = maxLength > kMaxBufferLength ? kMaxBufferLength : maxLength;
  cursor_ = 0;
  buffer_[0] = '\0';
  length_ = 0;
  done_ = false;
}

void TextEntryWidget::setText(const char *text) {
  length_ = 0;
  if (text != nullptr) {
    while (length_ < maxLength_ && text[length_] != '\0') {
      buffer_[length_] = text[length_];
      ++length_;
    }
  }
  buffer_[length_] = '\0';
}

void TextEntryWidget::scrollNext() {
  if (done_) return;
  cursor_ = (cursor_ + 1) % charsetLength_;
}

void TextEntryWidget::scrollPrev() {
  if (done_) return;
  cursor_ = (cursor_ == 0) ? charsetLength_ - 1 : cursor_ - 1;
}

void TextEntryWidget::commitChar() {
  if (done_ || length_ >= maxLength_) return;

  buffer_[length_++] = charset_[cursor_];
  buffer_[length_] = '\0';
  cursor_ = 0;
}

void TextEntryWidget::backspace() {
  if (done_ || length_ == 0) return;
  buffer_[--length_] = '\0';
}

void TextEntryWidget::finish() { done_ = true; }

char TextEntryWidget::currentChar() const { return charset_[cursor_]; }
