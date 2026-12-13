#pragma once

#include <cstddef>
#include <cstdint>

#include "diagnostics_log.h"
#include "screen.h"

// What the Diagnostics menu screen shows, refreshed by SnipsController.ino
// from its DiagnosticsLog and the XBee.
struct DiagnosticsView {
  DiagnosticsSession session;  // this one so far
  DiagnosticsSession previous;
  SessionEnd previousEnd = SessionEnd::kNone;
  DiagnosticsTotals totals;  // saved totals, without this session
  bool xbeeFitted = false;
  // The XBee's AI (join status), read while the XBee page is open. False
  // while the radio sleeps or the module doesn't answer.
  bool xbeeAiKnown = false;
  uint8_t xbeeAi = 0;
};

// The Diagnostics pages, in order. Up/Down move between them.
enum class DiagnosticsPage {
  kSession = 0,
  kXbee,
  kPrevious,
  kTotals,  // Enter twice clears everything (see MenuController)
  kCount,
};

namespace DiagnosticsScreen {

// "45s", "2m05s", "1h23m".
void formatSeconds(uint32_t seconds, char *out, size_t size);

// Pure: fills `screen` for one page. `confirmingClear` shows the second
// step of Clear on the totals page.
void render(DiagnosticsPage page, const DiagnosticsView &view,
            bool confirmingClear, ScreenBuffer *screen);

}  // namespace DiagnosticsScreen
