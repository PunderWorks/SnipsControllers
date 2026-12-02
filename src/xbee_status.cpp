#include "xbee_status.h"

namespace XbeeStatus {

const char *associationText(uint8_t ai) {
  switch (ai) {
    case 0x00: return "joined";
    case 0x21: return "scan found no PANs";
    case 0x22: return "no valid PAN for SC and ID";
    case 0x23: return "valid PAN found, but joining is disabled";
    case 0x24: return "no joinable beacons found";
    case 0x27: return "join attempt failed";
    case 0x2A: return "failed to start coordinator";
    case 0x2B: return "checking for existing coordinator";
    case 0x40: return "secure join: attached, waiting for new link key";
    case 0x41: return "secure join: received new link key";
    case 0x44: return "secure join: failed to receive new link key";
    case 0xAB: return "joined device did not respond";
    case 0xAD: return "secure join: no network key from trust center";
    case 0xAF: return "secure join: preconfigured key required";
    case 0xFF: return "initializing, no status yet";
    default: return "unknown status";
  }
}

}  // namespace XbeeStatus
