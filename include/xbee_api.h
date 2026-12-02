#pragma once

#include <cstddef>
#include <cstdint>

#include "xbee_link.h"

// The XBee API operations this firmware uses, over any XbeeLink: local AT
// commands, sending our application payload to the coordinator, and
// polling for payloads from it. Pure: the clock and the idle hook are
// passed in, so native tests can drive it with a fake link.
class XbeeApi {
 public:
  using ClockFn = unsigned long (*)();
  using IdleFn = void (*)();

  XbeeApi(XbeeLink *link, ClockFn clock, IdleFn idle)
      : link_(link), clock_(clock), idle_(idle) {}

  // Why the last sendAtCommand() failed (kNone after a success).
  enum class AtFailure {
    kNone,
    kNotReady,     // the link wasn't ready(): no XBee, or it's asleep
    kBuildFailed,  // the request didn't fit a frame
    kErrorStatus,  // the XBee answered with a non-OK status
    kTimeout,      // no matching answer within timeoutMs
  };

  // Sends a local AT command and waits (up to timeoutMs) for its AT Command
  // Response: the same frame ID *and* the same command. Every AT command
  // uses one frame ID, so a reply that arrives after its own command timed
  // out (the once-a-second DB query, say) would otherwise be taken as the
  // next command's answer. Returns false on a build failure, a non-OK
  // status, or timeout, and at once, without writing anything, if the link
  // isn't ready(). outValue/outValueLength may be null.
  bool sendAtCommand(const char *atCmd, const uint8_t *value,
                     uint8_t valueLength, uint8_t *outValue,
                     uint8_t outValueCapacity, uint8_t *outValueLength,
                     unsigned long timeoutMs = 200);

  AtFailure lastFailure() const { return lastFailure_; }
  // The raw status byte of the last kErrorStatus (2 = invalid command,
  // 3 = invalid parameter, 4 = transmit failure).
  uint8_t lastErrorStatus() const { return lastErrorStatus_; }

  // One line for the serial log about the last sendAtCommand(), such as
  // "NR: error status 3" or "AC: timed out". Writes "" after a success.
  void describeLastFailure(char *out, size_t capacity) const;

  // Sends our own application payload to the coordinator as a Transmit
  // Request (0x10). Fire-and-forget: the XBee's own ACK/retry handles
  // reliability at the radio level.
  void sendPacket(const uint8_t *payload, uint16_t payloadLength);

  // Reads at most one queued frame, returning the payload of a Receive
  // Packet (0x90). Frames of any other type are discarded. Returns false
  // if nothing usable was read this call.
  bool pollForPacket(uint8_t *outPayload, uint16_t outPayloadCapacity,
                     uint16_t *outPayloadLength);

 private:
  bool fail(AtFailure failure);

  XbeeLink *link_;
  ClockFn clock_;
  IdleFn idle_;
  AtFailure lastFailure_ = AtFailure::kNone;
  uint8_t lastErrorStatus_ = 0;
  char lastCommand_[3] = {};
};
