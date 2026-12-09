#pragma once

#include <cstddef>

// Reusable one-character-at-a-time entry widget ("scroll wheel" style,
// like old feature-phone name entry): scroll to a character, commit it,
// repeat, then finish() — a separate button, not a position in the charset.
// Pure logic — no display or button-mapping decisions live here; the menu
// screen that owns an instance decides how scroll/commit/backspace/finish
// map to physical buttons and how to render the current highlight.
class TextEntryWidget {
 public:
  enum class CharSet { kAlphanumeric, kHex };

  explicit TextEntryWidget(CharSet charSet, size_t maxLength = 20);

  // Reinitializes in place (empty buffer, not done, highlight reset) —
  // lets a long-lived owner (e.g. a menu screen) reuse one instance
  // across separate entry sessions instead of needing to reconstruct it.
  void reset(CharSet charSet, size_t maxLength = 20);

  // Replaces the committed text, for editing a saved value: entry carries
  // on from its end. Cut to maxLength; a null text clears it.
  void setText(const char *text);

  // Cycles the current slot's highlight forward/backward through the
  // charset, wrapping at both ends. No-op once done().
  void scrollNext();
  void scrollPrev();

  // Commits the current highlight into the buffer and advances to a new
  // slot (highlight resets to the first charset character). No-op once
  // done(), and no-op if the buffer is already at maxLength.
  void commitChar();

  // Ends entry with whatever has been committed so far — see done(). The
  // highlighted (uncommitted) character is not added. No-op once done().
  void finish();

  // Removes the last committed character. No-op if empty or once done().
  void backspace();

  char currentChar() const;

  bool done() const { return done_; }
  const char *text() const { return buffer_; }
  size_t length() const { return length_; }

 private:
  static constexpr size_t kMaxBufferLength = 32;  // a 128-bit hex key

  const char *charset_;
  size_t charsetLength_;
  size_t cursor_ = 0;  // index into charset_
  char buffer_[kMaxBufferLength + 1] = {};
  size_t length_ = 0;
  size_t maxLength_;
  bool done_ = false;
};
