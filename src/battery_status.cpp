#include "battery_status.h"

#include <cmath>
#include <cstdio>

namespace {

int roundedMilliamps(float milliamps) {
  return static_cast<int>(std::lround(milliamps));
}

}  // namespace

void BatteryStatusScreen::formatDuration(int minutes, char *out,
                                         size_t size) {
  if (minutes < 0) {
    std::snprintf(out, size, "--");
  } else if (minutes >= 100 * 60) {
    std::snprintf(out, size, ">99h");
  } else if (minutes >= 60) {
    std::snprintf(out, size, "%dh%02dm", minutes / 60, minutes % 60);
  } else {
    std::snprintf(out, size, "%dm", minutes);
  }
}

void BatteryStatusScreen::render(const BatteryStatus &status,
                                 ScreenBuffer *screen) {
  screen->clear();
  screen->setLine(0, "Battery");
  char line[ScreenBuffer::kMaxLineLength + 1];

  if (!status.currentSensePresent) {
    std::snprintf(line, sizeof(line), "%d%%  VSYS %.3fV", status.percent,
                  static_cast<double>(status.volts));
    screen->setLine(1, line);
    if (status.charging) screen->setLine(2, "Charging");
    screen->setLine(4, "No current sensor");
    screen->setLine(5, "on this board.");
    return;
  }

  std::snprintf(line, sizeof(line), "%d%%  %.3fV", status.percent,
                static_cast<double>(status.volts));
  screen->setLine(1, line);

  // Charge shown as a positive number, labelled, rather than a minus sign.
  const bool charging = status.charging;
  std::snprintf(line, sizeof(line), "%s %dmA avg %dmA",
                charging ? "In" : "Out",
                roundedMilliamps(charging ? -status.milliamps
                                          : status.milliamps),
                roundedMilliamps(charging ? -status.averageMilliamps
                                          : status.averageMilliamps));
  screen->setLine(2, line);

  // Times from the default capacity are only a rough guide: "~".
  const char *estimate = status.capacityLearned ? "" : "~";
  char duration[8];
  if (status.full) {
    screen->setLine(3, "Charged");
  } else if (charging) {
    formatDuration(status.minutesToFull, duration, sizeof(duration));
    std::snprintf(line, sizeof(line), "Full in %s%s",
                  status.minutesToFull < 0 ? "" : estimate, duration);
    screen->setLine(3, line);
  } else {
    formatDuration(status.minutesLeft, duration, sizeof(duration));
    std::snprintf(line, sizeof(line), "Left %s%s",
                  status.minutesLeft < 0 ? "" : estimate, duration);
    screen->setLine(3, line);
  }

  if (status.capacityLearned) {
    std::snprintf(line, sizeof(line), "Cell %dmAh", status.capacityMah);
    screen->setLine(5, line);
    std::snprintf(line, sizeof(line), "Learned from %d run%s",
                  status.capacitySamples,
                  status.capacitySamples == 1 ? "" : "s");
    screen->setLine(6, line);
  } else {
    screen->setLine(5, "Cell: learning");
    std::snprintf(line, sizeof(line), "Using %dmAh for now",
                  status.capacityMah);
    screen->setLine(6, line);
  }
}
