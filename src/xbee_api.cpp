#include "xbee_api.h"

#include <cstdio>

#include "xbee_frame.h"

bool XbeeApi::sendAtCommand(const char *atCmd, const uint8_t *value,
                            uint8_t valueLength, uint8_t *outValue,
                            uint8_t outValueCapacity,
                            uint8_t *outValueLength,
                            unsigned long timeoutMs) {
  lastCommand_[0] = atCmd != nullptr ? atCmd[0] : '?';
  lastCommand_[1] = atCmd != nullptr ? atCmd[1] : '?';
  lastCommand_[2] = '\0';
  lastErrorStatus_ = 0;

  // No module: fail now. Waiting out the timeout here would stall loop()
  // for 200 ms on every once-a-second RSSI query.
  if (!link_->ready()) return fail(AtFailure::kNotReady);

  constexpr uint8_t kFrameId = 0x01;
  uint8_t requestFrame[64];
  const uint16_t requestLength = XbeeFrame::buildAtCommandFrame(
      requestFrame, sizeof(requestFrame), kFrameId, atCmd, value,
      valueLength);
  if (requestLength == 0) {
    return fail(AtFailure::kBuildFailed);
  }
  link_->writeFrame(requestFrame, requestLength);

  const unsigned long start = clock_();
  uint8_t responseFrame[64];
  while (clock_() - start < timeoutMs) {
    if (!link_->frameAvailable()) {
      idle_();  // let the ESP32's background tasks/watchdog run
      continue;
    }

    const int32_t length = link_->readFrame(responseFrame, sizeof(responseFrame));
    if (length <= 0) {
      if (length < 0) idle_();
      continue;  // nothing complete yet, or a bad frame — keep waiting
    }

    XbeeFrame::AtCommandResponse response;
    if (!XbeeFrame::parseAtCommandResponse(
            responseFrame, static_cast<uint16_t>(length), &response)) {
      continue;  // some other frame type was queued — not our response
    }
    // A reply to some other command (one that timed out earlier) shares
    // the frame ID: skip it and keep waiting for ours.
    if (response.frameId != kFrameId || response.atCmd[0] != atCmd[0] ||
        response.atCmd[1] != atCmd[1]) {
      continue;
    }
    if (response.status != XbeeFrame::AtCommandStatus::kOk) {
      lastErrorStatus_ = static_cast<uint8_t>(response.status);
      return fail(AtFailure::kErrorStatus);
    }

    const uint8_t copyLength = response.valueLength < outValueCapacity
                                   ? response.valueLength
                                   : outValueCapacity;
    for (uint8_t i = 0; i < copyLength; i++) {
      outValue[i] = response.value[i];
    }
    if (outValueLength != nullptr) {
      *outValueLength = copyLength;
    }
    lastFailure_ = AtFailure::kNone;
    return true;
  }
  return fail(AtFailure::kTimeout);
}

bool XbeeApi::fail(AtFailure failure) {
  lastFailure_ = failure;
  return false;
}

void XbeeApi::describeLastFailure(char *out, size_t capacity) const {
  if (out == nullptr || capacity == 0) return;
  switch (lastFailure_) {
    case AtFailure::kNone:
      std::snprintf(out, capacity, "%s", "");
      break;
    case AtFailure::kNotReady:
      std::snprintf(out, capacity, "%s: XBee not ready", lastCommand_);
      break;
    case AtFailure::kBuildFailed:
      std::snprintf(out, capacity, "%s: request too long", lastCommand_);
      break;
    case AtFailure::kErrorStatus:
      std::snprintf(out, capacity, "%s: error status %u", lastCommand_,
                    static_cast<unsigned>(lastErrorStatus_));
      break;
    case AtFailure::kTimeout:
      std::snprintf(out, capacity, "%s: timed out", lastCommand_);
      break;
  }
}

void XbeeApi::sendPacket(const uint8_t *payload, uint16_t payloadLength,
                         bool reliable) {
  // Reliable: the default options (ACKs, retries) and a frame ID, so the
  // XBee reports how delivery went. Stream: no ACKs or retries and no
  // status frame, so a frame the radio can't deliver at once is dropped
  // rather than queued ahead of the newer state behind it.
  constexpr uint8_t kReliableFrameId = 0x02;  // distinct from AT's 0x01
  uint8_t frame[48];
  const uint16_t length = XbeeFrame::buildTransmitRequestFrame(
      frame, sizeof(frame), reliable ? kReliableFrameId : 0, payload,
      payloadLength, XbeeFrame::kCoordinatorAddress64,
      XbeeFrame::kCoordinatorAddress16,
      reliable ? XbeeFrame::kTxOptionsDefault
               : XbeeFrame::kTxOptionDisableAck);
  if (length == 0) {
    return;  // payload too large for the frame buffer — drop it
  }
  link_->writeFrame(frame, length);
  if (reliable) ++stats_.reliableSent;
}

bool XbeeApi::pollForPacket(uint8_t *outPayload, uint16_t outPayloadCapacity,
                            uint16_t *outPayloadLength) {
  // Reads everything already waiting (up to kMaxFramesPerPoll), so frames
  // never queue up behind a one-per-pass read, and keeps the newest Receive
  // Packet: each carries the complete state, so an older one is stale.
  // Transmit Status frames are tallied into stats_.
  bool got = false;
  for (int i = 0; i < kMaxFramesPerPoll && link_->frameAvailable(); ++i) {
    uint8_t frame[64];
    const int32_t length = link_->readFrame(frame, sizeof(frame));
    if (length <= 0) break;  // nothing complete yet, or a bad frame drained

    XbeeFrame::TransmitStatus status;
    if (XbeeFrame::parseTransmitStatus(frame, static_cast<uint16_t>(length),
                                       &status)) {
      stats_.retries += status.retryCount;
      if (status.deliveryStatus != 0) {
        ++stats_.failed;
        stats_.lastFailureStatus = status.deliveryStatus;
      }
      continue;
    }

    XbeeFrame::ReceivePacket packet;
    if (!XbeeFrame::parseReceivePacket(frame, static_cast<uint16_t>(length),
                                       &packet)) {
      continue;  // some other frame type — not what we're looking for
    }
    const uint16_t copyLength = packet.payloadLength < outPayloadCapacity
                                    ? packet.payloadLength
                                    : outPayloadCapacity;
    for (uint16_t j = 0; j < copyLength; j++) {
      outPayload[j] = packet.payload[j];
    }
    *outPayloadLength = copyLength;
    got = true;
  }
  return got;
}

XbeeApi::UplinkStats XbeeApi::takeUplinkStats() {
  const UplinkStats taken = stats_;
  stats_ = UplinkStats();
  return taken;
}
