// climate_control.cpp - see climate_control.h for the behaviour.

#include "climate_control.h"
#include "config.h"
#include "faults.h"
#include "recipe.h"

using Phase = Batch::Phase;

void ClimateControl::update(const Batch& batch, const ClimateSensor& climate, bool heaterAllowed) {
  const Phase phase = batch.phase();

  // Drying: the recipe steers both outputs.
  if (Batch::isDrying(phase)) {
    runDrying(phase, climate, heaterAllowed);
    return;
  }

  // Every other state: no heat, and a fixed fan speed.
  heaterPct_ = 0;
  switch (phase) {
    case Phase::Paused: fanPct_ = FAN_PAUSED_PCT;                  break;
    case Phase::Fault:  fanPct_ = faultFanPct(batch.faultCode());  break;
    case Phase::Done:   fanPct_ = FAN_DONE_PCT;                    break;
    default:            fanPct_ = 0;                               break;   // READY
  }

  // The batch is over (READY or DONE): forget the drying settings, so the next
  // batch starts fresh. PAUSED and FAULT keep them for when drying carries on.
  if (phase == Phase::Ready || phase == Phase::Done) lastDrying_ = Phase::Ready;
}

void ClimateControl::runDrying(Phase phase, const ClimateSensor& climate, bool heaterAllowed) {
  const PhaseTargets* t = targetsFor(phase);   // never nullptr here: phase is a drying phase

  // A new drying phase (or the first one): start the fan at that phase's value.
  if (phase != lastDrying_) {
    lastDrying_ = phase;
    dryFanPct_  = t->fanStartPct;              // -> = "the member of the struct this pointer points to"
    Serial.printf("Control: %s - aim %.1f C, %.0f-%.0f %%RH, fan %u-%u %%\n",
                  Batch::phaseName(phase), t->tempC, t->rhLow, t->rhHigh, t->fanMinPct, t->fanMaxPct);
  }

  // Keep the fan inside the phase's range (e.g. after taking over from a manual 0 %).
  dryFanPct_ = constrain(dryFanPct_, t->fanMinPct, t->fanMaxPct);

  heaterPct_ = 0;            // piece 2 replaces this with the PI loop
  fanPct_    = dryFanPct_;   // piece 3 adds the humidity band

  (void)climate;             // not used yet: "(void)" tells the compiler that's on purpose
  (void)heaterAllowed;
}

void ClimateControl::takeOverFrom(uint8_t heaterPct, uint8_t fanPct) {
  (void)heaterPct;           // piece 2: the PI loop starts from this
  dryFanPct_ = fanPct;       // the fan carries on from where you left it
}

// Which fan speed suits each fault. (The heater is off for every fault.)
uint8_t ClimateControl::faultFanPct(uint8_t faultCode) {
  switch (faultCode) {
    case FAULT_TEMP_SENSOR: return FAN_SENSOR_FAULT_PCT;   // can't see the air: steady breeze
    case FAULT_FAN_STALL:   return FAN_FULL_PCT;           // give it the most drive to restart
    case FAULT_OVER_TEMP:   return FAN_FULL_PCT;           // pull in room air to cool down
    default:                return FAN_SENSOR_FAULT_PCT;   // an unknown fault: play safe, keep air moving
  }
}
