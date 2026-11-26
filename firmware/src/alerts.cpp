// alerts.cpp - see alerts.h for the rules.

#include "alerts.h"
#include "config.h"
#include "faults.h"

using Phase    = Batch::Phase;
using Priority = Ntfy::Priority;

namespace {
// "23.4 % lost" or "weight unknown", for the message bodies.
void lossText(char* buf, size_t size, const AlertInputs& in) {
  if (isnan(in.lossPct)) snprintf(buf, size, "weight unknown");
  else                   snprintf(buf, size, "%.1f %% lost (target %u %%)", in.lossPct,
                                  profileLoss(in.profile));
}

// "24.1 °C, 52 %RH" (or "no reading").
void airText(char* buf, size_t size, const AlertInputs& in) {
  if (isnan(in.tempC)) snprintf(buf, size, "no air reading");
  else                 snprintf(buf, size, "%.1f °C, %.0f %%RH", in.tempC, in.rh);
}
}  // namespace

void PhoneAlerts::begin(const AlertInputs& now, const char* restartReason, Ntfy& ntfy) {
  // Start from how things are NOW, so nothing that was already true before
  // the restart gets reported as if it had just happened.
  lastDry_      = now.dryingPhase;
  lastFault_    = Batch::isDrying(now.dryingPhase) ? now.faultCode : 0;
  lastWarnings_ = now.warnings;
  milestone_    = quarterOfTheWay(now);
  wasPaused_    = now.phase == Phase::Paused;
  pausedSinceMs_ = millis();
  started_      = true;

  if (Batch::isDrying(now.dryingPhase)) {
    char body[200];
    char loss[48];
    lossText(loss, sizeof(loss), now);
    snprintf(body, sizeof(body), "Restarted (%s) and carried on in %s, %.1f h in, %s.",
             restartReason, Batch::phaseName(now.dryingPhase), now.batchHours, loss);
    ntfy.send("Biltong box restarted", body, Priority::High, "warning");
  }
}

void PhoneAlerts::update(const AlertInputs& in, Ntfy& ntfy) {
  if (!started_) return;

  if (in.dryingPhase != lastDry_) {
    onPhaseChange(in, ntfy);
    lastDry_ = in.dryingPhase;
  }
  checkFault(in, ntfy);
  checkDoor(in, ntfy);
  checkWarnings(in, ntfy);
  checkMilestones(in, ntfy);
}

void PhoneAlerts::onPhaseChange(const AlertInputs& in, Ntfy& ntfy) {
  char body[220];
  char loss[48];
  char air[32];
  lossText(loss, sizeof(loss), in);
  airText(air, sizeof(air), in);
  const char* profile = PROFILE_NAME[profileIndex(in.profile)];

  if (lastDry_ == Phase::Ready && in.dryingPhase == Phase::Drying1) {
    // A new batch: forget everything about the last one.
    milestone_ = 0;
    warnSentOnce_ = 0;
    doorAlertSent_ = false;
    if (isnan(in.startG)) snprintf(body, sizeof(body), "%s profile, no start weight (finishes on time). Box: %s.", profile, air);
    else                  snprintf(body, sizeof(body), "%s profile, %.0f g of meat, aiming for %u %% lost. Box: %s.",
                                   profile, in.startG, profileLoss(in.profile), air);
    ntfy.send("Biltong started", body, Priority::Low, "cut_of_meat");
    return;
  }

  if (in.dryingPhase == Phase::Done) {
    snprintf(body, sizeof(body), "Ready to take out: %s after %.1f h. The fan keeps the air moving until you unload.",
             loss, in.batchHours);
    ntfy.send("Biltong is DONE", body, Priority::High, "white_check_mark");
    return;
  }

  if (in.dryingPhase == Phase::Ready) {
    // Stopped by hand (a DONE batch going back to READY is just you unloading).
    if (Batch::isDrying(lastDry_)) {
      snprintf(body, sizeof(body), "Stopped by hand after %.1f h, %s.", in.batchHours, loss);
      ntfy.send("Biltong batch stopped", body, Priority::Low, "stop_button");
    }
    return;
  }

  // DRYING 2 or FINISHING.
  char title[48];
  snprintf(title, sizeof(title), "Biltong: now %s", Batch::phaseName(in.dryingPhase));
  snprintf(body, sizeof(body), "%.1f h in, %s. Box: %s.", in.batchHours, loss, air);
  ntfy.send(title, body, Priority::Default, "arrow_forward");
}

void PhoneAlerts::checkFault(const AlertInputs& in, Ntfy& ntfy) {
  // Only while a batch is running; READY counts as "no fault" for the phone.
  const uint8_t fault = Batch::isDrying(in.dryingPhase) && in.phase == Phase::Fault ? in.faultCode : 0;
  if (fault == lastFault_) return;

  char title[48];
  char body[200];
  if (fault != 0) {
    snprintf(title, sizeof(title), "Biltong FAULT %u", fault);
    snprintf(body, sizeof(body), "%s. The batch waits until it's fixed.", faultDescription(fault));
    ntfy.send(title, body, Priority::Urgent, "rotating_light");
  } else {
    snprintf(title, sizeof(title), "Biltong fault %u cleared", lastFault_);
    ntfy.send(title, "Back to normal - drying again.", Priority::Default, "ok");
  }
  lastFault_ = fault;
}

void PhoneAlerts::checkDoor(const AlertInputs& in, Ntfy& ntfy) {
  // PAUSED only ever means "door open during a batch".
  const bool paused = in.phase == Phase::Paused;
  const uint32_t now = millis();

  if (paused && !wasPaused_) {          // just opened: start the clock
    pausedSinceMs_ = now;
    doorAlertSent_ = false;
  }
  if (paused && !doorAlertSent_ && now - pausedSinceMs_ >= ALERT_DOOR_OPEN_MS) {
    char body[120];
    snprintf(body, sizeof(body), "The door has been open %u min. Drying is paused and the heater is off.",
             static_cast<unsigned>((now - pausedSinceMs_) / 60000));
    ntfy.send("Biltong door open", body, Priority::High, "door");
    doorAlertSent_ = true;
  }
  if (!paused && wasPaused_ && doorAlertSent_) {   // shut again after we'd warned you
    ntfy.send("Biltong door shut", "Drying again.", Priority::Low, "door");
    doorAlertSent_ = false;
  }
  wasPaused_ = paused;
}

void PhoneAlerts::checkWarnings(const AlertInputs& in, Ntfy& ntfy) {
  const uint16_t active = Batch::isDrying(in.dryingPhase) ? in.warnings : 0;
  // Bits that are on now but weren't last loop: "& ~" = "and NOT".
  const uint16_t fresh = active & ~lastWarnings_;
  lastWarnings_ = active;
  if (fresh == 0) return;

  const uint32_t now = millis();
  for (uint8_t i = 0; i < WARN_COUNT; i++) {
    const uint16_t bit = 1 << i;
    if (!(fresh & bit)) continue;

    // The same warning flickering on and off shouldn't buzz you every time.
    // A notice (warnings.h): once a batch is enough - nothing to fix.
    const bool sentBefore = warnSentOnce_ & bit;
    if (sentBefore && (bit & WARN_NOTICES)) continue;
    if (sentBefore && now - warnSentMs_[i] < ALERT_WARNING_REPEAT_MS) continue;

    char title[48];
    if (bit & WARN_NOTICES) {
      snprintf(title, sizeof(title), "Biltong note: %s", WARN_NAME[i]);
      if (bit == WARN_GOAL_HIGH && !isnan(in.plateauPct)) {
        char body[160];   // with the numbers: they're the point of this one
        snprintf(body, sizeof(body), "In this air the meat is heading for about %.0f %% lost; the target is %u %%. "
                 "It'll finish when drying stalls (or drier, warmer air would get it there).",
                 in.plateauPct, profileLoss(in.profile));
        ntfy.send(title, body, Priority::Low, "information_source");
      } else {
        ntfy.send(title, WARN_TEXT[i], Priority::Low, "information_source");
      }
    } else {
      snprintf(title, sizeof(title), "Biltong warning: %s", WARN_NAME[i]);
      ntfy.send(title, WARN_TEXT[i], Priority::Default, "warning");
    }
    warnSentOnce_ |= bit;
    warnSentMs_[i] = now;
  }
}

void PhoneAlerts::checkMilestones(const AlertInputs& in, Ntfy& ntfy) {
  if (!Batch::isDrying(in.dryingPhase) || in.dryingPhase == Phase::Done) return;
  const uint8_t q = quarterOfTheWay(in);
  if (q <= milestone_) return;
  milestone_ = q;   // only the newest one, even if two were passed at once

  char title[48];
  char body[160];
  char loss[48];
  lossText(loss, sizeof(loss), in);
  snprintf(title, sizeof(title), "Biltong %u %% of the way", q * 25);
  snprintf(body, sizeof(body), "%s after %.1f h, in %s.", loss, in.batchHours, Batch::phaseName(in.dryingPhase));
  ntfy.send(title, body, Priority::Low, "hourglass_flowing_sand");
}

uint8_t PhoneAlerts::quarterOfTheWay(const AlertInputs& in) {
  if (isnan(in.lossPct) || in.lossPct <= 0.0f) return 0;
  const float target = profileLoss(in.profile);
  const int q = static_cast<int>(in.lossPct / target * 4.0f);   // 0.53 of the way -> 2
  return static_cast<uint8_t>(constrain(q, 0, 3));              // 4 = done: that has its own message
}
