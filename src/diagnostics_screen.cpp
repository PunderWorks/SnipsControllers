#include "diagnostics_screen.h"

#include <cstdio>
#include <cstring>

#include "xbee_status.h"

namespace {

using Line = char[ScreenBuffer::kMaxLineLength + 1];

constexpr size_t kHintLine = ScreenBuffer::kMaxLines - 1;

void title(const char *name, DiagnosticsPage page, ScreenBuffer *screen) {
  Line line;
  std::snprintf(line, sizeof(line), "%-17s%d/%d", name,
                static_cast<int>(page) + 1,
                static_cast<int>(DiagnosticsPage::kCount));
  screen->setLine(0, line);
}

void durationLine(size_t index, const char *label, uint32_t seconds,
                  ScreenBuffer *screen) {
  char duration[12];
  DiagnosticsScreen::formatSeconds(seconds, duration, sizeof(duration));
  Line line;
  std::snprintf(line, sizeof(line), "%s: %s", label, duration);
  screen->setLine(index, line);
}

void countLine(size_t index, const char *label, unsigned count,
               ScreenBuffer *screen) {
  Line line;
  std::snprintf(line, sizeof(line), "%s: %u", label, count);
  screen->setLine(index, line);
}

void batteryLine(size_t index, uint16_t millivolts, ScreenBuffer *screen) {
  Line line;
  if (millivolts == 0) {
    std::snprintf(line, sizeof(line), "Low battery: --");
  } else {
    std::snprintf(line, sizeof(line), "Low battery: %u.%02uV",
                  static_cast<unsigned>(millivolts / 1000),
                  static_cast<unsigned>(millivolts % 1000 / 10));
  }
  screen->setLine(index, line);
}

// `text` after `prefix`, over up to two lines, broken at a space.
void wrapTwoLines(size_t index, const char *prefix, const char *text,
                  ScreenBuffer *screen) {
  Line first;
  std::snprintf(first, sizeof(first), "%s%s", prefix, text);
  if (std::strlen(prefix) + std::strlen(text) <= ScreenBuffer::kMaxLineLength) {
    screen->setLine(index, first);
    return;
  }
  // The last space that still fits on the first line.
  size_t room = ScreenBuffer::kMaxLineLength - std::strlen(prefix);
  size_t breakAt = 0;
  for (size_t i = 0; i <= room && text[i] != '\0'; ++i) {
    if (text[i] == ' ') breakAt = i;
  }
  if (breakAt == 0) breakAt = room;
  Line head;
  std::snprintf(head, sizeof(head), "%s%.*s", prefix,
                static_cast<int>(breakAt), text);
  screen->setLine(index, head);
  const char *rest = text + breakAt;
  while (*rest == ' ') ++rest;
  Line tail;
  std::snprintf(tail, sizeof(tail), "  %s", rest);
  screen->setLine(index + 1, tail);
}

void renderSession(const DiagnosticsView &view, ScreenBuffer *screen) {
  const DiagnosticsSession &s = view.session;
  title("This session", DiagnosticsPage::kSession, screen);
  durationLine(1, "Uptime", s.uptimeS, screen);
  Line line;
  std::snprintf(line, sizeof(line), "Link: %s",
                droidLinkTypeName(static_cast<DroidLinkType>(s.linkType)));
  screen->setLine(2, line);
  countLine(3, "Drops", s.drops, screen);
  durationLine(4, "Longest gap", s.longestGapS, screen);
  countLine(5, "XBee hung", s.xbeeHungResets, screen);
  batteryLine(6, s.minBatteryMv, screen);
  screen->setLine(kHintLine, "Up/Down: page");
}

void renderXbee(const DiagnosticsView &view, ScreenBuffer *screen) {
  title("XBee", DiagnosticsPage::kXbee, screen);
  if (!view.xbeeFitted) {
    screen->setLine(1, "Not fitted");
    screen->setLine(kHintLine, "Up/Down: page");
    return;
  }
  if (view.xbeeAiKnown) {
    char prefix[8];
    std::snprintf(prefix, sizeof(prefix), "AI %02X: ", view.xbeeAi);
    wrapTwoLines(1, prefix, XbeeStatus::associationText(view.xbeeAi), screen);
  } else {
    screen->setLine(1, "AI: no answer");
  }
  // Watchdog resets this session (xbee_watchdog.h): hung = the module
  // stopped answering, quiet = it answered but no droid was heard.
  screen->setLine(3, "Resets this session");
  countLine(4, "  Hung", view.session.xbeeHungResets, screen);
  countLine(5, "  Quiet", view.session.xbeeSilentResets, screen);
  screen->setLine(kHintLine, "Up/Down: page");
}

void renderPrevious(const DiagnosticsView &view, ScreenBuffer *screen) {
  title("Last session", DiagnosticsPage::kPrevious, screen);
  if (view.previousEnd == SessionEnd::kNone) {
    screen->setLine(1, "No record");
    screen->setLine(kHintLine, "Up/Down: page");
    return;
  }
  const DiagnosticsSession &s = view.previous;
  Line line;
  std::snprintf(line, sizeof(line), "Ended: %s",
                sessionEndText(view.previousEnd));
  screen->setLine(1, line);
  durationLine(2, "Uptime", s.uptimeS, screen);
  countLine(3, "Drops", s.drops, screen);
  durationLine(4, "Longest gap", s.longestGapS, screen);
  countLine(5, "XBee hung", s.xbeeHungResets, screen);
  batteryLine(6, s.minBatteryMv, screen);
  screen->setLine(kHintLine, "Up/Down: page");
}

void renderTotals(const DiagnosticsView &view, bool confirmingClear,
                  ScreenBuffer *screen) {
  // This session counts too, but hasn't ended, so no ending is added.
  DiagnosticsTotals t = view.totals;
  addToTotals(view.session, SessionEnd::kNone, &t);
  title("Since clear", DiagnosticsPage::kTotals, screen);
  Line line;
  std::snprintf(line, sizeof(line), "Sessions %u, drops %u",
                static_cast<unsigned>(t.sessions),
                static_cast<unsigned>(t.drops));
  screen->setLine(1, line);
  durationLine(2, "Longest gap", t.longestGapS, screen);
  std::snprintf(line, sizeof(line), "XBee hung %u quiet %u",
                static_cast<unsigned>(t.xbeeHungResets),
                static_cast<unsigned>(t.xbeeSilentResets));
  screen->setLine(3, line);
  countLine(4, "Power lost", t.powerLost, screen);
  std::snprintf(line, sizeof(line), "Brownout %u, crash %u",
                static_cast<unsigned>(t.brownouts),
                static_cast<unsigned>(t.crashes));
  screen->setLine(5, line);
  batteryLine(6, t.minBatteryMv, screen);
  screen->setLine(kHintLine,
                  confirmingClear ? "Enter again: clear" : "Enter: clear all");
}

}  // namespace

namespace DiagnosticsScreen {

void formatSeconds(uint32_t seconds, char *out, size_t size) {
  if (seconds < 60) {
    std::snprintf(out, size, "%us", static_cast<unsigned>(seconds));
  } else if (seconds < 3600) {
    std::snprintf(out, size, "%um%02us", static_cast<unsigned>(seconds / 60),
                  static_cast<unsigned>(seconds % 60));
  } else {
    std::snprintf(out, size, "%uh%02um",
                  static_cast<unsigned>(seconds / 3600),
                  static_cast<unsigned>(seconds % 3600 / 60));
  }
}

void render(DiagnosticsPage page, const DiagnosticsView &view,
            bool confirmingClear, ScreenBuffer *screen) {
  screen->clear();
  switch (page) {
    case DiagnosticsPage::kSession:
      renderSession(view, screen);
      break;
    case DiagnosticsPage::kXbee:
      renderXbee(view, screen);
      break;
    case DiagnosticsPage::kPrevious:
      renderPrevious(view, screen);
      break;
    case DiagnosticsPage::kTotals:
      renderTotals(view, confirmingClear, screen);
      break;
    case DiagnosticsPage::kCount:
      break;
  }
}

}  // namespace DiagnosticsScreen
