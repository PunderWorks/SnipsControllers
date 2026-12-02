#include "serial_command.h"

#include <cctype>
#include <cstring>

SerialCommand SerialCommandReader::feed(char c) {
  if (c != '\r' && c != '\n') {
    if (length_ < kMaxLineLength) {
      line_[length_++] =
          static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    } else {
      overflowed_ = true;
    }
    return SerialCommand::kNone;
  }

  line_[length_] = '\0';
  SerialCommand command = SerialCommand::kNone;
  if (!overflowed_) {
    if (std::strcmp(line_, "hang") == 0) command = SerialCommand::kHang;
    if (std::strcmp(line_, "battery") == 0) command = SerialCommand::kBattery;
    if (std::strcmp(line_, "debug") == 0) command = SerialCommand::kDebug;
    if (std::strcmp(line_, "xbee") == 0) command = SerialCommand::kXbee;
  }
  length_ = 0;
  overflowed_ = false;
  return command;
}
