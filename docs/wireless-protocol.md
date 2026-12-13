---
title: Wireless Protocol
order: 40
description: Over-the-air packet formats and XBee, ESP-NOW, and Bluetooth LE transport protocols for integrating Snips Controllers with Amidala or any custom receiver.
---

# Snips wireless protocol

Snips is designed to work out of the box with Amidala, and its open wireless protocol lets anyone integrate Snips with a custom droid firmware, bridge board, or robotics receiver. This document specifies everything a Snips controller sends and expects back over the air; nothing here is specific to Amidala.

A controller talks to one droid at a time, over one of these links (picked per droid in Manage Droids):

| Link | Radio | How the droid is found |
|---|---|---|
| XBee | XBee3 on the optional carrier, Zigbee | PAN ID typed in on the controller |
| ESP-NOW | The ESP32-S3's WiFi radio | A scan from the controller (probe and reply, below) |
| Bluetooth | The ESP32-S3's Bluetooth LE radio | A scan from the controller for the Snips service |

Only the active link's radio is on. Every link carries the same two application packets, described first.

## Application packets

Multi-byte fields are big-endian. Percentages are 0-100.

### Uplink (controller to receiver), 17 bytes

Sent every 50 ms while the controller is on and awake, and straight away when a button, the trigger or the
stick changes (no closer than 25 ms apart).

| Byte | Field | Notes |
|---|---|---|
| 0-1 | Button mask | Bit *n* set = button *n* held. 0 Macro1, 1 Macro2, 2 Macro3, 3 Macro4, 4 Macro5, 5 Macro6, 6 Bumper, 7 Stick click, 8 Left up, 9 Left down, 10 Right up, 11 Right down |
| 2 | Trigger | 0-100 |
| 3 | Stick X | Signed, -100..100. Positive is physically left |
| 4 | Stick Y | Signed, -100..100. Positive is up. X and Y cover a square: a full push into a corner reads ±100 on both, not ±71 (firmware 1.2.1 and later) |
| 5 | Battery | 0-100 |
| 6 | Charge state | 0 done or not charging, 1 charging, 2 recoverable fault, 3 latched fault |
| 7 | Flags | Bit 0: shutting down. Set on the last few uplinks before the controller powers off, so the receiver can mark it gone at once |
| 8 | IMU flags | Bit 0: pitch/roll valid. Bit 1: rotation rates valid |
| 9 | Pitch | Signed degrees, -90..90, positive with the stick end raised |
| 10 | Roll | Signed degrees, -90..90, positive with the right edge raised |
| 11-12 | Rate X | Signed, tenths of a degree per second |
| 13-14 | Rate Y | Same |
| 15-16 | Rate Z | Same; positive turning counterclockwise seen from above |

While the controller's menu is open, and until every input is released after it closes, uplinks still go out
but the controls read as released and centered and the IMU flags are 0 (invalid). Battery, charge state and
flags still come through. A receiver doesn't need to handle the menu itself.

An older 8-byte uplink (bytes 0-7 only) can still be read: treat the IMU as invalid.

### Downlink (receiver to controller), 23 bytes

Optional, but it's what the controller shows on its status screen, and the controller only counts the droid
as connected while downlinks arrive: one at least every 5 seconds. Sending one in reply to each uplink works
well. All fields can be "unknown" (0xFF) if the receiver has nothing to report.

| Byte | Field | Notes |
|---|---|---|
| 0 | Version | Always 0x10. Anything else is ignored |
| 1 | Handedness | 0 unknown, 1 left, 2 right |
| 2 | Volume | 0-100, or 0xFF |
| 3 | Throttle | The speed cap, 0-100, or 0xFF |
| 4 | Flags | Bit 0 e-stop, bit 1 motors disabled, bit 2 MUSE, bit 3 auto dome |
| 5 | Droid battery | 0-100, or 0xFF |
| 6 | Sequence id | Add one (wrapping at 255) each time a sequence starts |
| 7 | Sequence progress | 0-100, or 0xFF |
| 8-22 | Sequence name | 15 bytes of ASCII, zero-padded. Empty for none |

The source of truth for both packets is [`include/packet.h`](../include/packet.h).

## ESP-NOW

### Radio setup

- WiFi in station mode (it need not be connected to anything), on a fixed channel from 1 to 13. The
  controller finds the channel with a scan, so any channel works, but it must not change once the droid is
  saved: the controller only scans again when told to (Manage Droids, the droid, **Find droid**).
- Keep the receiver awake (no WiFi power save), or it will miss frames.
- If the receiver also runs a WiFi access point, ESP-NOW rides the AP's channel; that's fine.

### Frames

Every frame starts with the same 4-byte header:

| Byte | Value |
|---|---|
| 0 | `'S'` (0x53) |
| 1 | `'N'` (0x4E) |
| 2 | Version, 1 |
| 3 | Frame type |

| Type | Name | Sent by | To | After the header |
|---|---|---|---|---|
| 0x01 | Probe | Controller | Broadcast (FF:FF:FF:FF:FF:FF) | Nothing |
| 0x02 | Probe reply | Receiver | Broadcast | Channel (1 byte), then name (16 bytes ASCII, zero-padded) |
| 0x10 | Uplink | Controller | The droid's MAC | The 17-byte uplink |
| 0x11 | Downlink | Receiver | The controller's MAC | The 23-byte downlink |

Ignore anything that doesn't start with `S N 1`.

### Being found

When someone adds or re-finds a droid, the controller sends a probe on each channel from 1 to 13 in turn,
120 ms on each, twice over. A receiver that wants to be found answers every probe with a probe reply:

- **Channel** is the receiver's own channel, not the one the probe came in on. A probe from the next channel
  over can leak through, and the controller saves the channel the reply names.
- **Name** is what the controller lists, up to 16 characters. The controller keeps the name the user typed
  for the droid; this is only to pick it out of the list.
- Send it to the **broadcast address**, unencrypted, even if the receiver uses encryption for data. That way
  it doesn't need the controller as a peer first, and several controllers can scan at once.

The controller saves the receiver's MAC (the reply's sender) and the channel from the reply.

### Talking

After that the controller sends uplinks to the receiver's MAC and accepts downlinks only from that MAC. To
reply, add the controller's MAC as a peer and send downlinks to it. The controller's MAC is on its **Device
Info** screen; a receiver can also take it from the first uplink. To accept only known controllers, check
the sender against a list of those.

Uplinks and downlinks are unicast and get ESP-NOW's link-layer acknowledgement and retries. There's no
application-level acknowledgement; the next uplink carries the full state anyway.

### Encryption

Optional, per droid. When it's on for a droid, the controller adds the droid as an encrypted ESP-NOW peer:

- **LMK** (the peer key) is the droid's link key: the text typed on the controller, as ASCII bytes,
  left-padded with zero bytes to 16. For example `R2D2` is `00 00 00 00 00 00 00 00 00 00 00 00 52 32 44 32`.
  It's the same 16 bytes an XBee droid uses as its KY, and the controller's droid options screen shows them
  as hex.
- **PMK** is ESP-IDF's default; the controller never sets it. Leave it alone on the receiver too.

The receiver must add the controller as a peer with the same LMK, and encryption on. Probes and probe
replies stay unencrypted (they're broadcast).

### Example receiver

On an ESP32 with Arduino, the receiving side comes down to:

```cpp
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

constexpr uint8_t kChannel = 6;
const uint8_t kBroadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void onReceive(const uint8_t *mac, const uint8_t *data, int length) {
  if (length < 4 || data[0] != 'S' || data[1] != 'N' || data[2] != 1) return;
  if (data[3] == 0x01) {          // probe: say who we are
    uint8_t reply[21] = {'S', 'N', 1, 0x02, kChannel};
    memcpy(reply + 5, "MY DROID", 8);
    esp_now_send(kBroadcast, reply, sizeof(reply));
  } else if (data[3] == 0x10) {   // uplink: data + 4 is the 17-byte packet
    // ... use it, then answer with a downlink:
    // add `mac` as a peer once, then esp_now_send(mac, frame, 4 + 23)
    // with frame = 'S','N',1,0x11 followed by the 23-byte downlink.
  }
}

void setup() {
  WiFi.mode(WIFI_STA);
  esp_wifi_set_ps(WIFI_PS_NONE);
  esp_wifi_set_channel(kChannel, WIFI_SECOND_CHAN_NONE);
  esp_now_init();
  esp_now_register_recv_cb(onReceive);
  esp_now_peer_info_t broadcast = {};
  memcpy(broadcast.peer_addr, kBroadcast, 6);
  broadcast.ifidx = WIFI_IF_STA;
  esp_now_add_peer(&broadcast);
}
```

As in any ESP-NOW receive callback, keep the work short; sending and adding peers from `loop()` instead is
safer on a busy receiver.

The controller side is [`src/espnow_link.cpp`](../src/espnow_link.cpp), with the frame format in
[`include/espnow_protocol.h`](../include/espnow_protocol.h).

## Bluetooth

Bluetooth Low Energy, with the controller as the central and the receiver as a peripheral that advertises
the Snips service. The controller connects to one receiver at a time and stays connected while that droid
is in use.

### GATT layout

| | UUID | Properties | Carries |
|---|---|---|---|
| Service | `5a1c0001-8f1e-4c4b-9d2a-6e5f00c0ffee` | | |
| Uplink | `5a1c0002-8f1e-4c4b-9d2a-6e5f00c0ffee` | Write without response | The 17-byte uplink |
| Downlink | `5a1c0003-8f1e-4c4b-9d2a-6e5f00c0ffee` | Notify | The 23-byte downlink |

The packets are the application packets above, with no extra header: one write or notification per packet.

The 23-byte downlink doesn't fit the default ATT MTU of 23, which carries 20 bytes per notification. The
controller asks for an MTU of 64 when it connects. A receiver must accept at least 26.

### Being found

When someone adds or re-finds a droid, the controller scans for 4 seconds (active scan) and lists every
device that advertises the Snips service UUID. It shows the advertised name, up to 16 characters, in the
advertisement or the scan response. A receiver with no name shows its address.

The controller saves the receiver's address and its type (public or random). Use a public or a static
random address: a resolvable private address changes, and the controller won't find the droid again.

### Talking

When the droid is switched to, the controller connects, finds the service, and subscribes to the downlink
notifications. Then it writes an uplink each time it sends one. A receiver should treat a write from the
controller as its sign of life and keep the connection open.

If the connection doesn't come up or drops, the controller tries again after 0.5 s, doubling the wait up
to 8 s between tries, until the droid is back. A drop after a working connection starts over at 0.5 s. The status screen shows no signal until the connection is back.

### Encryption

Not yet. Bluetooth droids have no Encryption or Set link key option, and the link isn't bonded or
encrypted. Use the XBee or ESP-NOW with encryption where that matters.

### Example receiver

An ESP32 receiver with [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) 2.x. `handleUplink` and
the downlink you build are yours, as in the ESP-NOW example.

```cpp
#include <NimBLEDevice.h>

static NimBLECharacteristic *downlink = nullptr;

class UplinkWrites : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    const NimBLEAttValue value = c->getValue();
    if (value.size() == 17) handleUplink(value.data());
  }
};
static UplinkWrites uplinkWrites;

void setup() {
  NimBLEDevice::init("R2-D2");
  NimBLEDevice::setMTU(64);
  NimBLEServer *server = NimBLEDevice::createServer();
  server->advertiseOnDisconnect(true);
  NimBLEService *service =
      server->createService("5a1c0001-8f1e-4c4b-9d2a-6e5f00c0ffee");
  NimBLECharacteristic *uplink = service->createCharacteristic(
      "5a1c0002-8f1e-4c4b-9d2a-6e5f00c0ffee", NIMBLE_PROPERTY::WRITE_NR);
  uplink->setCallbacks(&uplinkWrites);
  downlink = service->createCharacteristic(
      "5a1c0003-8f1e-4c4b-9d2a-6e5f00c0ffee", NIMBLE_PROPERTY::NOTIFY);
  service->start();
  NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
  advertising->addServiceUUID(service->getUUID());
  advertising->setName("R2-D2");
  advertising->start();
}

// Call with a filled-in 23-byte downlink whenever there's news.
void sendDownlink(const uint8_t packet[23]) {
  downlink->setValue(packet, 23);
  downlink->notify();
}
```

The controller side is [`src/ble_link.cpp`](../src/ble_link.cpp), with the UUIDs in
[`include/ble_protocol.h`](../include/ble_protocol.h).
