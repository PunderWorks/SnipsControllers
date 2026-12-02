#pragma once

#include <cstdint>

// Pure decoding of the XBee's join state for the `xbee` serial command.
namespace XbeeStatus {

// The meaning of an AI (Association Indication) value, from Digi's XBee 3
// Zigbee RF Module user guide (90001539), "AI command". "unknown status"
// for a value the guide doesn't list.
const char *associationText(uint8_t ai);

}  // namespace XbeeStatus
