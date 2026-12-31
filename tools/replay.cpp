#include <cmath>
#include <cstdio>
#include "../station/tilt.h"

// A brief bump, a fall onto the side, then a slow recovery.
struct Position {
  int ms;
  double angle;
};

const Position path[] = {
    {0, 3},      {900, 4},   {1200, 81}, {1350, 81}, {1750, 8},
    {2100, 3},   {3100, 3},  {4350, 86}, {5650, 83}, {7100, 62},
    {8600, 62},  {9900, 4},  {10300, 8}, {10800, 3}, {12000, 3},
};

int main() {
  TiltAlarm alarm;
  int next = 1;
  std::puts("ms,angle,alarm,led");
  for (int ms = 0; ms <= path[sizeof(path) / sizeof(path[0]) - 1].ms; ms += 50) {
    if (ms > path[next].ms) ++next;
    const Position a = path[next - 1], b = path[next];
    const double t = double(ms - a.ms) / (b.ms - a.ms);
    const double angle = a.angle + (b.angle - a.angle) * (1 - std::cos(t * 3.14159265)) / 2;

    // Simulate gravity in the sensor's XZ plane with the mounting offset.
    const double radians = (angle + 0.73) * 3.14159265 / 180;
    alarm.update(ms, true, 9.81 * std::sin(radians), 0, 9.81 * std::cos(radians));
    std::printf("%d,%d,%d,%d\n", ms, alarm.angle(), alarm.active(), alarm.ledOn(ms));
  }
}
