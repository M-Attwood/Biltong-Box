// watchdog.h - reboots the chip if loop() ever stops running.
//
// A watchdog is a hardware timer counting down. The program must "feed" it
// (reset the countdown) regularly. If the code freezes - an endless loop,
// a sensor call that never returns - the feeding stops, the timer reaches
// zero, and the chip reboots. After the reboot every output starts OFF,
// and the saved batch resumes.
//
// Also reports WHY the chip last restarted (power-on, watchdog, crash...).

#pragma once
#include <Arduino.h>

namespace Watchdog {
void        begin(uint32_t timeoutS);   // start watching the loop task
void        feed();                     // call once per loop()
bool        lastResetWasWatchdog();     // true if the previous run was killed by a watchdog
const char* lastResetReason();          // human-readable reason for the last restart
}  // namespace Watchdog
