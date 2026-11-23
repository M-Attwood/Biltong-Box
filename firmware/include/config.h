// config.h - settings that depend on WHICH parts are fitted and how they behave.
// pins.h says where things are wired; this file says how to treat them.

#pragma once
#include <Arduino.h>

// --- Version: BOX.SOFTWARE.FIX ---
// First number = the box (a new build is a new number), second = a big
// software change, third = a bug fix. Shown in the dashboard's footer.
//   1.0.0  batch 1 (box 1)
//   1.1.0  no fan ceiling, the adaptive fan controller, the Under the hood page
//   1.2.0  truly remote: the cloud link, the remote dashboard, updates from GitHub
constexpr const char* FW_VERSION = "1.2.0";

// --- Door switch (Mini reed module, KY-021) ---
// The reed sits on the tub's rim and the magnet on its lid, which is the door.
// The module's resistor pulls the pin HIGH; the magnet closes the reed and
// pulls it LOW. So "magnet present" (= door SHUT) reads LOW.
constexpr bool DOOR_SWITCH_ACTIVE_LOW = true;

// Door switch ON = the door is watched: opening it pauses a batch and blocks the
// heater. OFF = the door always counts as SHUT (the reed is still read and shown).
// 3 quick presses of the button switch it on/off at any time, and the choice is
// saved in flash. This is only the setting for the very first boot.
constexpr bool     DOOR_SWITCH_FITTED = true;
constexpr uint8_t  DOOR_TOGGLE_TAPS   = 3;      // quick presses (each within MENU_TAP_GAP_MS)
constexpr uint32_t DOOR_FLASH_MS      = 2000;   // all LEDs show the new setting this long

// Reed switches bounce like buttons, and the door gets wobbled as it shuts.
constexpr uint32_t REED_DEBOUNCE_MS = 50;

// --- Saving (power-cut resume) ---
// While drying, save the phase time this often. A power cut loses at most this
// much drying time. Phase/profile changes are always saved straight away.
constexpr uint32_t SAVE_PERIOD_MS = 60000;   // 1 minute

// --- Batch log (CSV files in flash) ---
constexpr uint32_t LOG_PERIOD_MS      = 60000;        // a row every minute while running
constexpr unsigned LOG_MAX_FILES      = 30;           // keep at most this many batches
constexpr size_t   LOG_MIN_FREE_BYTES = 400 * 1024;   // room for one long batch (~5 days ≈ 300 KB)

// --- Fan (Foxconn PVA080G12Q: 12 V 0.65 A, 4-pin PWM, about 900-4,600 rpm) ---
constexpr uint8_t  FAN_PWM_CHANNEL         = 0;      // which of the ESP32's 16 PWM channels to use
constexpr uint8_t  FAN_TACH_TIMER          = 1;      // which of the ESP32's 4 hardware timers samples the tach
constexpr bool     FAN_PWM_INVERTED        = false;  // true ONLY if a 2N7000 transistor drives the blue wire
constexpr uint16_t FAN_STALL_RPM          = 200;    // slower than this = not really spinning
constexpr uint8_t  FAN_STALL_CHECK_MIN_PCT = 20;     // below this the fan may stop on purpose, so don't judge it
constexpr uint32_t FAN_SPINUP_GRACE_MS     = 5000;   // time allowed to get up to speed
constexpr uint32_t FAN_STALL_TIME_MS       = 5000;   // too slow for this long = STALLED

// --- Heater (2 x 30 W pads on the MOSFET module) ---
constexpr uint32_t HEATER_WINDOW_MS    = 2000;   // time-proportioning: ON for X % of every 2 s
constexpr uint8_t  HEATER_MAX_PCT      = 100;    // full power is allowed - but only for a while (below)
constexpr uint8_t  HEATER_KEY_STEP_PCT = 10;     // '+' / '-' change the heat by this much

// Time limits on high heat (2026-11-22). Long stretches of high power build
// heat up where the pads touch their mounting and the plastic tub, so:
//   above 80 % (49-60 W): at most 10 min, then held at 80 %
//   above 60 % (37-48 W): at most 30 min, then held at 60 %
//   60 % and below (36 W or less - what the first heater design ran all day): no limit
// Time above 80 % counts towards both limits. Recovering runs at half speed:
// 10 min above 80 % needs 20 min at or below it before full power is allowed
// again (and 30 min above 60 % needs 60 min). Measure the pad and tub surfaces
// at full heat once it's in the box, and tune these to suit.
constexpr uint8_t  HEATER_SUSTAINED_PCT  = 60;        // no time limit at or below this
constexpr uint8_t  HEATER_HIGH_PCT       = 80;        // the short limit is for heat above this
constexpr uint32_t HEATER_TOP_MAX_S      = 10 * 60;   // above HEATER_HIGH_PCT: at most this long
constexpr uint32_t HEATER_HIGH_MAX_S     = 30 * 60;   // above HEATER_SUSTAINED_PCT: at most this long
constexpr uint8_t  HEATER_RECOVER_SLOWER = 2;         // recovering takes this many times longer than using up

// The compiler checks these make sense, and refuses to build if they don't.
static_assert(HEATER_SUSTAINED_PCT < HEATER_HIGH_PCT && HEATER_HIGH_PCT < HEATER_MAX_PCT,
              "heater limits: need HEATER_SUSTAINED_PCT < HEATER_HIGH_PCT < HEATER_MAX_PCT");
static_assert(HEATER_TOP_MAX_S < HEATER_HIGH_MAX_S, "heater limits: the limit above 80 % must be the shorter one");

// Air temperature limit. Above 35 C biltong starts to cook, so the heater is
// blocked and FAULT 3 shows. It stays blocked until the air has cooled by the
// hysteresis (a gap between "off" and "on again", so it doesn't flicker at 35.0).
constexpr float    MAX_AIR_C           = 35.0f;
constexpr float    MAX_AIR_HYSTERESIS_C = 2.0f;  // allowed again below 33 C

// --- Scale (10 kg bar load cell + Makerverse HX710C amplifier) ---
// Calibration mass: put something of KNOWN weight on the rack and press 'c'.
// A 1 kg bag of sugar or flour (the weight on the label) is easy. Change this
// number if you use something else - e.g. weigh it on a kitchen scale first.
constexpr float    SCALE_CAL_MASS_G     = 1400.0f;   // the user's 1.4 kg calibration mass (2026-11-20)
constexpr uint32_t SCALE_TIMEOUT_MS     = 500;     // no reading for this long = a failure (normal: every 100 ms)
constexpr int32_t  SCALE_MIN_CAL_COUNTS = 1000;    // the known mass must move the reading at least this much

// --- Automatic control (step 7) ---
// Fan speeds for the states where the recipe isn't steering it.
// (READY: fan off. Drying phases: see recipe.h.)
constexpr uint8_t  FAN_PAUSED_PCT       = 20;    // door open: keep a gentle breeze, heater off
constexpr uint8_t  FAN_DONE_PCT         = 20;    // finished: keep air moving until you unload
constexpr uint8_t  FAN_SENSOR_FAULT_PCT = 30;    // no temp/RH reading: a steady "blind" breeze
constexpr uint8_t  FAN_FULL_PCT         = 100;   // fan stall (best chance to restart) and over-temp (cool down)

// The brain takes a temperature/humidity sample this often, and decides on averages.
constexpr uint32_t CONTROL_SAMPLE_MS = 1000;   // 1 sample a second

// Heater PI loop (temperature). Starting values worked out from the tub's
// physics: 60 W lifts it ~4.5 C (gain ~0.045 C per %), time constant ~15 min.
// "Lambda tuning" with a 15 min response: Kp = 1 / gain, Ti = time constant.
// Tune from the batch logs in step 11 (empty 24 h test run).
constexpr float    HEATER_KP          = 20.0f;          // % heat per C below the aim
constexpr float    HEATER_TI_S        = 15.0f * 60.0f;  // integral time: 15 min
constexpr uint8_t  HEATER_PI_SAMPLES  = 10;             // one PI step per 10 samples = every 10 s

// Fan humidity controller (v1.1.0). Every 2 min, on the 2-min average humidity
// and its TREND (how far it moved since the last decision):
//   above the band  -> fan up; while it keeps climbing the step doubles
//                      (2 -> 4 -> 8 -> 16 %), back to 2 once it stops rising
//   inside the band -> hold
//   below the band  -> fan down (faster while it keeps falling), and a DRY CAP:
//                      the fan can't go above it again until the humidity is
//                      back over the middle of the band (dry air = case-hardening)
// The steps and the period are defaults: the Under the hood page can change them.
constexpr uint8_t  FAN_STEP_PCT        = 2;      // the smallest step, %
constexpr uint8_t  FAN_STEP_MAX_PCT    = 16;     // the biggest, after doubling
constexpr uint16_t FAN_STEP_SAMPLES    = 120;    // one decision per 120 samples = every 2 min, on their average
constexpr float    FAN_TREND_RH        = 0.3f;   // moved more than this %RH since last time = "still climbing/falling"
constexpr float    FAN_TEMP_PRIORITY_C = 0.5f;   // heater maxed AND this far below the aim: the fan may
                                                 // not speed up for humidity (temperature comes first)

// Out-of-reach warnings (warnings.h). Judged on the averages every 2 min.
// A condition must hold this long to raise its warning, and be gone this long to clear it.
constexpr uint32_t WARN_ON_MS       = 30UL * 60UL * 1000UL;        // 30 min
constexpr uint32_t WARN_OFF_MS      = 10UL * 60UL * 1000UL;        // 10 min
constexpr uint32_t WARN_MOULD_ON_MS = 2UL * 60UL * 60UL * 1000UL;  // 2 h (PLAN section 4)
constexpr float    WARN_TEMP_LOW_C  = 1.0f;    // this far below the aim with the heater at its limit
constexpr float    WARN_TEMP_HIGH_C = 1.5f;    // this far above the aim with the heater off
constexpr float    WARN_MOULD_RH    = 80.0f;   // %RH

// Weight progress (step 7). All on the BATCH clock, so the 's' speed-up
// shortens them too. When each phase ends is in recipe.h.
constexpr uint32_t WEIGHT_SETTLE_MS        = 2UL * 60UL * 1000UL;   // ignore the scale this long after START,
                                                                    // a pause, a fault, a reboot or the scale coming back
constexpr uint32_t WEIGHT_SAMPLE_MS        = 1000;                  // a weight sample every second...
constexpr uint16_t WEIGHT_SAMPLES          = 60;                    // ...and the MEDIAN of each minute's 60
constexpr uint32_t WEIGHT_CONFIRM_MS       = 30UL * 60UL * 1000UL;  // a weight goal must hold this long (was 10 min)
constexpr uint8_t  WEIGHT_TREND_MIN        = 15;                    // decisions use the median of the last 15 minutes
// Jumps: biltong loses at most ~1 % an hour (~0.4 g a minute on 2.5 kg). A
// minute-to-minute step bigger than this is a jump - a bump, a strip falling,
// a mount slipping. It only counts if the new level holds for 5 minutes.
constexpr float    WEIGHT_JUMP_G           = 8.0f;                  // at least this many grams...
constexpr float    WEIGHT_JUMP_PCT         = 0.3f;                  // ...or this % of the start weight, if bigger
constexpr uint8_t  WEIGHT_JUMP_CONFIRM_MIN = 5;
constexpr uint32_t WEIGHT_JUMP_ALERT_MS    = 60UL * 60UL * 1000UL;  // the WEIGHT_JUMP alert stays up 1 h
// Plausible drying: meat only gets LIGHTER, and no faster than this. A trend
// outside that is the scale (creep, slipping): it's counted against integrity, and
// a fall that's too fast is clamped (the impossible part added back, progress.h).
constexpr float    DRY_RATE_MAX_PCT_H      = 2.5f;                  // % of the start weight per hour, at most
constexpr float    DRY_RISE_MAX_PCT_H      = 0.05f;                 // a rise smaller than this is just noise
constexpr float    DRIFT_SURE_SE           = 2.0f;                  // ...and only beyond this many standard errors of
                                                                    // the trend: a wobbly mount isn't drift
// Temperature: the scale reads LESS when it's warmer. The 2026-11-20 quick
// test (empty rack) measured -5.1 g per C of box air, with no lag behind the
// air, and the weight came back as it cooled. Weight progress takes that back
// out: grams - SCALE_TEMP_G_PER_C x (air now - air at the start weight).
// The tune test measures it over a bigger swing: analyse_test.py prints both lines.
constexpr float    SCALE_TEMP_G_PER_C        = -5.0f;
constexpr float    SCALE_TEMP_UNCERT_G_PER_C = 1.0f;                // +- how sure we are of it (for integrity)
// Integrity grades: +- points of % lost (progress.h)
constexpr float    INTEGRITY_GOOD_PT       = 0.5f;                  // GOOD up to +-0.5 point (+-12 g on 2.5 kg)
constexpr float    INTEGRITY_FAIR_PT       = 1.5f;                  // FAIR up to +-1.5, POOR beyond
constexpr float    START_WEIGHT_MIN_G      = 200.0f;                // less = "rack looks empty" (hang the meat first)
// End-of-batch zero check (progress.h): in DONE, the rack counts as emptied once
// the reading is still and below this share of what the finished meat weighs.
constexpr float    END_EMPTY_FRAC          = 0.25f;
constexpr float    END_ZERO_WARN_G         = 20.0f;                 // the empty rack further off than this = SCALE_DRIFT
// Backups (progress.h): when the weighing can't be trusted, or is too quick or too slow.
constexpr uint32_t WEIGHT_POOR_ON_MS       = 30UL * 60UL * 1000UL;  // integrity POOR this long -> time rules (WEIGHT_POOR)...
constexpr uint32_t WEIGHT_POOR_OFF_MS      = 30UL * 60UL * 1000UL;  // ...GOOD/FAIR this long -> weight rules again
constexpr uint8_t  WEIGHT_FLOOR_PCT        = 50;    // weight can't end Drying 2 / Finishing before this % of their timed hours
constexpr uint8_t  SLOW_DRYING_PCT         = 150;   // goal still not reached after this % of the timed hours -> SLOW_DRYING

// The two-press start (main.cpp): empty rack -> press -> zero; meat hung ->
// press -> start weight. Each waits until the reading is STILL: its last
// 3 x 20-s averages agree within SCALE_STILL_TOL_G (still_detector.h).
constexpr uint32_t SCALE_STILL_BLOCK_MS    = 20000;
constexpr uint8_t  SCALE_STILL_BLOCKS      = 3;
constexpr float    SCALE_STILL_TOL_G       = 2.0f;
constexpr uint32_t START_STILL_TIMEOUT_MS  = 5UL * 60UL * 1000UL;   // not still after this (a creeping mount)? offer
                                                                    // short = use it anyway, long = start on time
constexpr uint32_t NO_WEIGHT_ON_MS         = 2UL * 60UL * 1000UL;   // NO_WEIGHT alert: raised after 2 min without usable weight...
constexpr uint32_t NO_WEIGHT_OFF_MS        = 2UL * 60UL * 1000UL;   // ...cleared after 2 min with it again

// Bench speed-up ('s' key): the batch clock runs this many times faster.
// x360 = 1 h of batch time every 10 s. Never saved: every boot is x1.
constexpr uint16_t BATCH_FAST_SPEED = 360;

// The reset: 'R' typed twice within this long forgets the saved batch and test (back to READY).
constexpr uint32_t RESET_CONFIRM_MS = 3000;

// The TEST menu: this many quick short presses in READY open it.
constexpr uint8_t  MENU_TAPS        = 5;
constexpr uint32_t MENU_TAP_GAP_MS  = 600;     // each press within this long of the one before
constexpr uint32_t MENU_TIMEOUT_MS  = 30000;   // the menu closes itself after 30 s untouched

// The HEAT test (test_run.h): heater off, then a staircase up to the cap, then off.
constexpr uint8_t  HEAT_RAMP_START_PCT = 20;   // first step
constexpr uint8_t  HEAT_RAMP_STEP_PCT  = 10;   // added each step, up to HEATER_MAX_PCT
constexpr uint16_t HEAT_RAMP_STEP_MIN  = 1;    // minutes per step
constexpr uint16_t HEAT_RAMP_BASE_MIN  = 2;    // heater off first (the starting reference)
constexpr uint16_t HEAT_RAMP_COOL_MIN  = 5;    // heater off after (watch it cool)

// Test programs (test_run.h): data for tuning the controller from your real box.
constexpr uint8_t  TEST_ROW_SAMPLES     = 10;     // a log row (and, closed loop, a PI step) per 10 samples = 10 s
constexpr uint8_t  TEST_LOG_KEEP        = 5;      // keep the newest 5 test logs
constexpr uint8_t  TEST_BASE_AVG_MIN    = 10;     // base temperature = average of the base step's last 10 min
constexpr float    BOX_LIFT_AT_100PCT_C = 4.5f;   // how far 100 % heat lifts the box above the room. Estimate
                                                  // from FINAL_BUILD.md: replace with the heat test's result

// Manual mode: during a batch, go back to AUTO this long after the last manual key.
// (In READY there's no time-out, so bench tests can take as long as they like.)
constexpr uint32_t MANUAL_TIMEOUT_MS = 60UL * 60UL * 1000UL;   // 1 hour

// --- Display (0.91" SSD1306 OLED, 128 x 32, standing upright: 32 px wide x 128 tall) ---
// Shares the I2C bus with the SHT41 (GPIO 21/22). See display.h for the screens.
constexpr uint8_t  OLED_I2C_ADDRESS    = 0x3C;
constexpr bool     DISPLAY_UPSIDE_DOWN = true;    // true = turned 180 deg (rotation 3). Set 2026-11-20: it read upside down at rotation 1
constexpr uint32_t DISPLAY_REFRESH_MS  = 1000;    // redraw once a second (~50 ms of I2C each time at 100 kHz)
constexpr uint32_t DISPLAY_RETURN_MS   = 30000;   // back to the main screen 30 s after the last button press

// --- Wi-Fi (step 13) ---
// The Wi-Fi name and password are NOT here: they go in include/secrets.h,
// which git ignores, and from there into the box's flash (secret_store.h).
constexpr const char* WIFI_HOSTNAME           = "biltong";       // -> biltong.local
constexpr uint32_t    WIFI_CONNECT_TIMEOUT_MS = 20000;           // one try gets this long
constexpr uint32_t    WIFI_RETRY_MIN_MS       = 5000;            // the first wait after a failed try...
constexpr uint32_t    WIFI_RETRY_MAX_MS       = 5 * 60 * 1000;   // ...doubling each time, up to 5 min

// Local time, in the "POSIX TZ" format the ESP32 understands. This one is
// Sydney / Melbourne / Canberra / Hobart: AEST = UTC+10, and AEDT (summer
// time) from the 1st Sunday in October (M10.1.0) to the 1st Sunday in April
// (M4.1.0) at 3 am. Brisbane: "AEST-10". Adelaide: "ACST-9:30ACDT,M10.1.0,M4.1.0/3".
// Perth: "AWST-8".
constexpr const char* TIME_ZONE = "AEST-10AEDT,M10.1.0,M4.1.0/3";

// --- Phone messages through ntfy (step 14) ---
// The TOPIC is not here: it's the secret part, so it goes in include/secrets.h.
constexpr const char* NTFY_SERVER       = "https://ntfy.sh";   // or your own ntfy server
constexpr uint8_t     NTFY_QUEUE_LENGTH = 12;                  // messages waiting to go, at most
constexpr uint32_t    NTFY_TASK_STACK   = 12 * 1024;           // bytes: a TLS handshake needs a deep stack
constexpr uint32_t    NTFY_TIMEOUT_MS   = 10000;               // per try
constexpr uint8_t     NTFY_MAX_TRIES    = 8;                   // then give up on that message
constexpr uint32_t    NTFY_RETRY_MIN_MS = 15000;               // 15 s, 30 s, 1 min ... between tries
constexpr uint32_t    NTFY_RETRY_MAX_MS = 10 * 60 * 1000;      // ...up to 10 min (8 tries span ~25 min)

// --- Remote: the cloud link (v1.2.0) ---
// The box keeps one connection open to an MQTT "broker" on the internet
// (HiveMQ Cloud, free). Your phone or laptop connects to the same broker from
// anywhere, so neither has to reach the other directly. See cloud_link.h.
// The broker's address, user name and password are secrets (include/secrets.h),
// and so is the Under the hood PIN.
constexpr const char* CLOUD_BOX_ID     = "box1";          // its topics: droog/box1/...
constexpr uint16_t    CLOUD_PORT       = 8883;            // MQTT over TLS
constexpr uint32_t    CLOUD_SLOW_MS    = 60 * 1000UL;     // readings sent this often when nobody's watching
constexpr uint32_t    CLOUD_FAST_MS    = 2000;            // ...and this often while a page is open
constexpr uint32_t    CLOUD_WATCH_MS   = 60 * 1000UL;     // a page counts as open this long after it last said so
constexpr uint32_t    CLOUD_TASK_STACK = 8 * 1024;        // bytes
constexpr size_t      CLOUD_LOG_CHUNK  = 3 * 1024;        // a log file is sent in pieces this big
constexpr uint32_t    PIN_RETRY_MS     = 5000;            // after a wrong PIN, every PIN waits this long
constexpr const char* REMOTE_PAGE_URL  = "https://m-attwood.github.io/Biltong-Box/remote/";

// --- Firmware updates over the internet (v1.2.0) ---
// Only from this project's GitHub releases: the box builds the address itself
// from the version asked for, so nothing else can be installed. See ota.h.
constexpr const char* OTA_REPO       = "M-Attwood/Biltong-Box";
constexpr const char* OTA_FILE       = "firmware.bin";      // attached to each release
constexpr uint32_t    OTA_TASK_STACK = 10 * 1024;           // bytes: TLS needs a deep stack
constexpr uint32_t    OTA_TIMEOUT_MS = 20000;               // no data for this long = give up
constexpr uint32_t    OTA_HEALTHY_MS = 2 * 60 * 1000UL;     // new firmware is on trial this long...
constexpr uint32_t    OTA_GIVE_UP_MS = 10 * 60 * 1000UL;    // ...and goes back to the old one if it can't reach the cloud by now

// What gets sent: see alerts.h.
constexpr uint32_t ALERT_DOOR_OPEN_MS      = 10 * 60 * 1000UL;   // door open this long while drying
constexpr uint32_t ALERT_WARNING_REPEAT_MS = 6 * 3600 * 1000UL;  // the same warning again: 6 h apart at least

// --- Watchdog ---
// If loop() stops running for this long, the chip reboots itself.
constexpr uint32_t WATCHDOG_TIMEOUT_S = 5;
