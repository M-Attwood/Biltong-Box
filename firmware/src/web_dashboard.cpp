// web_dashboard.cpp - see web_dashboard.h for the behaviour.

#include "web_dashboard.h"
#include "web_page.h"
#include "web_hood.h"
#include "web_css.h"
#include "config.h"
#include "watchdog.h"
#include "faults.h"
#include "warnings.h"
#include "recipe.h"
#include "settings.h"
#include <WiFi.h>
#include <LittleFS.h>
#include <cstdarg>   // va_list: functions that take "any number of arguments", like printf

namespace {
constexpr uint32_t WEB_TASK_STACK = 8 * 1024;   // bytes

// Builds JSON text into a fixed buffer, one field at a time. JSON is just text:
//   {"tempC":24.3,"phase":"DRYING 2","heaterBlocked":false,"aimC":null}
// Two rules matter here: JSON has no NAN (a missing number is written null),
// and text inside "quotes" must have any " or \ escaped with a \ in front.
class JsonOut {
public:
  JsonOut(char* buf, size_t cap) : buf_(buf), cap_(cap) { buf_[0] = '\0'; }

  void open()  { add("{"); first_ = true; }
  void close() { add("}"); first_ = false; }
  void key(const char* k) { add("%s\"%s\":", first_ ? "" : ",", k); first_ = false; }

  void number(const char* k, float v, int decimals) {
    key(k);
    if (isnan(v)) add("null");
    else          add("%.*f", decimals, v);
  }
  void integer(const char* k, long v)         { key(k); add("%ld", v); }
  void boolean(const char* k, bool v)         { key(k); add(v ? "true" : "false"); }
  void text(const char* k, const char* s)     { key(k); quoted(s); }

  // A "quoted" string, escaped. nullptr is written as null.
  void quoted(const char* s) {
    if (s == nullptr) { add("null"); return; }
    add("\"");
    for (; *s; s++) {
      if (*s == '"' || *s == '\\') add("\\%c", *s);
      else if (static_cast<uint8_t>(*s) < 0x20) add(" ");   // control characters: not allowed in JSON
      else add("%c", *s);
    }
    add("\"");
  }
  void raw(const char* s) { add("%s", s); }
  void comma()           { add(","); }

private:
  // printf into what's left of the buffer. If it's full, the text is cut short
  // rather than written past the end (snprintf never overruns its limit).
  void add(const char* format, ...) {
    if (len_ >= cap_ - 1) return;
    va_list args;                      // "..." = any number of extra arguments, like printf
    va_start(args, format);
    const int n = vsnprintf(buf_ + len_, cap_ - len_, format, args);
    va_end(args);
    if (n > 0) len_ = min(len_ + static_cast<size_t>(n), cap_ - 1);
  }

  char*  buf_;
  size_t cap_;
  size_t len_   = 0;
  bool   first_ = true;   // no comma before the first field of an object
};

// Only plain log file names may be asked for: letters, digits, _ - . and
// ending in .csv. Anything else - above all a "/" or ".." - is refused, so
// nobody can ask for some other file in the flash ("path traversal").
bool safeLogName(const String& name) {
  if (name.length() < 5 || name.length() > 31 || !name.endsWith(".csv")) return false;
  if (name.indexOf("..") >= 0) return false;
  for (size_t i = 0; i < name.length(); i++) {
    const char c = name[i];
    if (!isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-' && c != '.') return false;
  }
  return true;
}
}  // namespace

void WebDashboard::begin() {
  lock_ = xSemaphoreCreateMutex();
  cmds_ = xQueueCreate(8, sizeof(WebCmd));   // up to 8 changes waiting for loop()
  if (lock_ == nullptr || cmds_ == nullptr) {
    Serial.println("Dashboard: OFF - not enough memory");
    lock_ = nullptr;
    return;
  }

  // Which function answers which address. [this] lets the little unnamed
  // functions ("lambdas") call this object's own handlers.
  server_.on("/",                   HTTP_GET,  [this] { handlePage(); });
  server_.on("/hood",               HTTP_GET,  [this] { handleHood(); });
  server_.on("/droog.css",          HTTP_GET,  [this] { handleCss(); });
  server_.on("/api/now",            HTTP_GET,  [this] { handleNow(); });
  server_.on("/api/tech",           HTTP_GET,  [this] { handleTech(); });
  server_.on("/api/settings",       HTTP_GET,  [this] { handleSettings(); });
  server_.on("/api/files",          HTTP_GET,  [this] { handleFiles(); });
  server_.on("/log",                HTTP_GET,  [this] { handleLog(); });
  server_.on("/api/control",        HTTP_POST, [this] { handleControl(); });
  server_.on("/api/set",            HTTP_POST, [this] { handleSet(); });
  server_.on("/api/settings/reset", HTTP_POST, [this] { handleReset(); });
  server_.onNotFound([this] { server_.send(404, "text/plain", "Not here. Try /"); });

  // Priority 1, core 0. Serving is mostly waiting on the network, which lets
  // the idle task (and its watchdog check) run in between.
  xTaskCreatePinnedToCore(taskEntry, "web", WEB_TASK_STACK, this, 1, nullptr, 0);
  Serial.println("Dashboard: ON - http://biltong.local (or the IP address 'n' shows)");
}

void WebDashboard::publish(const DashState& s, const TechState& t) {
  if (lock_ == nullptr) return;
  // Take the mutex (wait at most 5 ms: the web task only ever holds it for a
  // copy), swap in the new readings, give it back.
  if (xSemaphoreTake(lock_, pdMS_TO_TICKS(5)) == pdTRUE) {
    state_ = s;
    tech_  = t;
    xSemaphoreGive(lock_);
  }
}

bool WebDashboard::takeCommand(WebCmd& c) {
  // Wait 0 ticks: loop() just looks in the mailbox and carries on if it's empty.
  return cmds_ != nullptr && xQueueReceive(cmds_, &c, 0) == pdTRUE;
}

bool WebDashboard::snapshot(DashState& s, TechState* t) {
  if (xSemaphoreTake(lock_, pdMS_TO_TICKS(100)) != pdTRUE) return false;
  s = state_;                        // our own copies: loop() can publish again straight away
  if (t) *t = tech_;
  xSemaphoreGive(lock_);
  return true;
}

void WebDashboard::taskEntry(void* self) {
  static_cast<WebDashboard*>(self)->run();
}

void WebDashboard::run() {
  server_.begin();   // start listening on port 80 (Wi-Fi's network stack is already up)
  for (;;) {
    server_.handleClient();          // answer a waiting request, if there is one
    vTaskDelay(pdMS_TO_TICKS(2));    // then sleep 2 ms: the task never hogs core 0
  }
}

void WebDashboard::handlePage() {
  // send_P streams the page straight out of flash - no 14 KB copy in RAM.
  server_.send_P(200, "text/html; charset=utf-8", DASHBOARD_PAGE);
}

void WebDashboard::handleNow() {
  DashState s;
  if (!snapshot(s)) {
    server_.send(503, "text/plain", "busy");
    return;
  }

  const uint8_t p = profileIndex(s.profile);
  JsonOut j(json_, sizeof(json_));
  j.open();
  j.text("version",      FW_VERSION);
  j.text("phase",        Batch::phaseName(s.phase));
  j.text("dryingPhase",  Batch::phaseName(s.dryingPhase));
  j.text("profile",      PROFILE_NAME[p]);
  j.integer("targetPct", profileLoss(s.profile));
  j.integer("batchNo",   s.batchNo);
  j.number("batchHours", s.batchHours, 2);
  j.integer("speed",     s.speed);
  j.text("mode",         s.mode);
  j.integer("fault",     s.faultCode);
  j.text("faultText",    s.faultCode ? faultDescription(s.faultCode) : "");
  j.number("tempC",      s.tempC, 2);
  j.number("rh",         s.rh, 1);
  j.number("aimC",       s.aimC, 1);
  j.number("aimShift",   s.aimShiftC, 1);
  j.number("rhLow",      s.rhLow, 0);
  j.number("rhHigh",     s.rhHigh, 0);
  j.integer("heaterPct", s.heaterPct);
  j.boolean("heaterBlocked", s.heaterBlocked);
  j.text("heaterBlock",  s.heaterBlock);
  j.integer("fanPct",    s.fanPct);
  j.integer("fanRpm",    s.fanRpm);
  j.number("startG",     s.startG, 0);
  j.number("nowG",       s.nowG, 1);
  j.number("lossPct",    s.lossPct, 2);
  j.number("integrityPts", s.integrityPts, 2);
  j.number("plateauPct", s.plateauPct, 1);       // where the drying curve is heading (null: no forecast yet)
  j.number("plateauTauH", s.plateauTauH, 1);     // ...and its time constant, so the page can draw it
  j.number("etaTargetH", s.etaTargetH, 1);       // hours to the target (null: unknown, or out of reach)
  const char grade[2] = { s.grade, '\0' };
  j.text("grade",        grade);
  j.boolean("byWeight",  s.byWeight);
  j.text("door",         s.door);
  j.integer("uptimeS",   static_cast<long>(s.uptimeS));
  j.integer("rssi",      WiFi.RSSI());

  // The recipe (recipe.h), so the charts can draw each phase's aim and band
  // and the phase cards can show the targets. It never changes while running.
  j.number("drying1Hours",   live.drying1Hours, 1);     // floats: a read can't be caught half-written
  j.number("drying2GoalPct", live.drying2GoalPct, 0);
  j.key("recipe");
  j.raw("[");
  const Batch::Phase phases[3] = { Batch::Phase::Drying1, Batch::Phase::Drying2, Batch::Phase::Finishing };
  for (uint8_t i = 0; i < 3; i++) {
    const PhaseTargets* t = targetsFor(phases[i]);
    char item[160];
    snprintf(item, sizeof(item),
             "%s{\"phase\":\"%s\",\"tempC\":%.1f,\"rhLow\":%.0f,\"rhHigh\":%.0f,\"fanMin\":%u,\"fanMax\":%u}",
             i ? "," : "", Batch::phaseName(phases[i]), t->tempC, t->rhLow, t->rhHigh, t->fanMinPct, t->fanMaxPct);
    j.raw(item);
  }
  j.raw("]");

  // The active warnings, as a list of {name, text, notice}. A notice is worth
  // knowing but nothing to fix (warnings.h).
  j.key("warnings");
  j.raw("[");
  bool firstWarning = true;
  for (uint8_t i = 0; i < WARN_COUNT; i++) {
    if (!(s.warnings & (1 << i))) continue;
    if (!firstWarning) j.comma();
    firstWarning = false;
    j.raw("{\"name\":");  j.quoted(WARN_NAME[i]);
    j.raw(",\"text\":");  j.quoted(WARN_TEXT[i]);
    j.raw((1 << i) & WARN_NOTICES ? ",\"notice\":true}" : ",\"notice\":false}");
  }
  j.raw("]");
  j.close();

  server_.sendHeader("Cache-Control", "no-store");   // always fresh, never a stored copy
  server_.send(200, "application/json", json_);
}

void WebDashboard::handleFiles() {
  JsonOut j(json_, sizeof(json_));
  j.raw("[");
  bool first = true;
  File root = LittleFS.open("/");
  if (root && root.isDirectory()) {
    for (File f = root.openNextFile(); f; f = root.openNextFile()) {
      const String name = f.name();
      if (f.isDirectory() || !name.endsWith(".csv")) continue;
      if (!first) j.comma();
      first = false;
      j.raw("{\"name\":");
      j.quoted(name.c_str());
      char size[24];
      snprintf(size, sizeof(size), ",\"size\":%u}", static_cast<unsigned>(f.size()));
      j.raw(size);
    }
  }
  j.raw("]");
  server_.sendHeader("Cache-Control", "no-store");
  server_.send(200, "application/json", json_);
}

void WebDashboard::handleLog() {
  const String name = server_.arg("file");
  if (!safeLogName(name)) {
    server_.send(400, "text/plain", "Bad file name");
    return;
  }
  File f = LittleFS.open("/" + name, FILE_READ);
  if (!f) {
    server_.send(404, "text/plain", "No such log");
    return;
  }
  if (server_.hasArg("download")) {   // ask the browser to save it, not show it
    server_.sendHeader("Content-Disposition", "attachment; filename=" + name);
  }
  server_.sendHeader("Cache-Control", "no-store");
  server_.streamFile(f, "text/csv");  // sent in chunks straight from flash
  f.close();
}

// ---------- Under the hood (v1.1.0) ----------

void WebDashboard::handleHood() {
  server_.send_P(200, "text/html; charset=utf-8", HOOD_PAGE);
}

void WebDashboard::handleCss() {
  server_.sendHeader("Cache-Control", "max-age=600");   // the browser may keep it 10 min
  server_.send_P(200, "text/css; charset=utf-8", DROOG_CSS);
}

void WebDashboard::replyJson(int code, const char* json) {
  server_.sendHeader("Cache-Control", "no-store");
  server_.send(code, "application/json", json);
}

void WebDashboard::replyError(int code, const char* why) {
  JsonOut j(json_, sizeof(json_));
  j.open();
  j.boolean("ok", false);
  j.text("error", why);
  j.close();
  replyJson(code, json_);
}

bool WebDashboard::queueCommand(const WebCmd& c) {
  return xQueueSend(cmds_, &c, 0) == pdTRUE;   // 0 = don't wait: a full mailbox answers "busy"
}

void WebDashboard::handleTech() {
  DashState s;
  TechState t;
  if (!snapshot(s, &t)) {
    server_.send(503, "text/plain", "busy");
    return;
  }

  JsonOut j(json_, sizeof(json_));
  j.open();
  // The box itself. ESP.* and WiFi.* just read the chip: safe from this task.
  j.text("version",      FW_VERSION);
  j.text("built",        __DATE__ " " __TIME__);   // when this firmware was compiled
  j.text("chip",         ESP.getChipModel());
  j.integer("chipRev",   ESP.getChipRevision());
  j.integer("cpuMHz",    ESP.getCpuFreqMHz());
  j.integer("flashMB",   ESP.getFlashChipSize() / (1024UL * 1024UL));
  j.integer("psramKB",   ESP.getPsramSize() / 1024UL);
  j.integer("heapKB",    ESP.getFreeHeap() / 1024UL);
  j.integer("heapMinKB", ESP.getMinFreeHeap() / 1024UL);   // the lowest it has been since boot
  j.integer("uptimeS",   static_cast<long>(s.uptimeS));
  j.text("restart",      Watchdog::lastResetReason());
  j.text("mode",         s.mode);
  j.text("ip",           WiFi.localIP().toString().c_str());
  j.integer("rssi",      WiFi.RSSI());
  j.integer("channel",   WiFi.channel());
  j.integer("fsUsedKB",  static_cast<long>(LittleFS.usedBytes() / 1024));
  j.integer("fsTotalKB", static_cast<long>(LittleFS.totalBytes() / 1024));
  j.integer("batchNo",   s.batchNo);

  // Climate and the heater's PI loop
  j.text("sensor",      t.sensor);
  j.number("tempC",     s.tempC, 2);
  j.number("rh",        s.rh, 1);
  j.number("avgTempC",  t.avgTempC, 2);
  j.number("aimC",      s.aimC, 1);
  j.number("baseAimC",  t.baseAimC, 1);
  j.number("aimShift",  s.aimShiftC, 1);
  j.number("piError",   t.piError, 2);
  j.number("piP",       t.piP, 1);
  j.number("piI",       t.piI, 1);
  j.number("piOut",     t.piOut, 1);
  j.number("piCeiling", t.piCeiling, 0);
  j.number("piKp",      t.piKp, 1);
  j.number("piTiS",     t.piTiS, 0);

  // Heater
  j.integer("heaterAsked",     t.heaterAsked);
  j.integer("heaterApplied",   s.heaterPct);
  j.boolean("heaterPinOn",     t.heaterPinOn);
  j.text("heaterBlock",        s.heaterBlock);
  j.number("heaterAvg",        t.heaterAvg, 0);
  j.boolean("flatOut",         t.flatOut);
  j.boolean("spare",           t.spare);

  // Fan and its humidity controller
  j.integer("fanPct",      s.fanPct);
  j.integer("fanRpm",      s.fanRpm);
  j.integer("fanRawRpm",   t.fanRawRpm);
  j.boolean("fanStalled",  t.fanStalled);
  j.integer("fanMin",      t.fanMin);
  j.integer("fanMax",      t.fanMax);
  j.number("rhLow",        s.rhLow, 0);
  j.number("rhHigh",       s.rhHigh, 0);
  j.number("avgRh",        t.avgRh, 1);
  j.number("rhTrend",      t.rhTrend, 1);
  j.integer("fanUpStep",   t.fanUpStep);
  j.integer("fanDownStep", t.fanDownStep);
  j.boolean("dryCapOn",    t.dryCapOn);
  j.integer("dryCapPct",   t.dryCapPct);
  j.boolean("heatCapOn",   t.heatCapOn);
  j.integer("heatCapPct",  t.heatCapPct);
  j.number("waterGm3",     t.waterGm3, 2);
  j.text("fanDecision",    t.fanDecision);

  // Scale and weighing
  j.text("scaleStatus",        t.scaleStatus);
  j.boolean("scaleCalibrated", t.scaleCalibrated);
  j.integer("scaleRaw",        static_cast<long>(t.scaleRaw));
  j.integer("scaleZero",       static_cast<long>(t.scaleZero));
  j.number("gramsPerCount",    t.gramsPerCount, 6);
  j.number("nowG",             s.nowG, 1);
  j.number("startG",           s.startG, 1);
  j.number("startTempC",       t.startTempC, 2);
  j.number("lossPct",          s.lossPct, 2);
  j.number("integrityPts",     s.integrityPts, 2);
  const char grade[2] = { s.grade, '\0' };
  j.text("grade",              grade);
  j.boolean("byWeight",        s.byWeight);
  j.number("plateauPct",       s.plateauPct, 1);
  j.number("plateauTauH",      s.plateauTauH, 0);
  j.number("etaTargetH",       s.etaTargetH, 1);
  j.number("lossPerDay",       t.lossPerDay, 2);
  j.boolean("goalHigh",        t.goalHigh);

  // Batch, the two-press start and the door
  j.text("phase",           Batch::phaseName(s.phase));
  j.text("dryingPhase",     Batch::phaseName(s.dryingPhase));
  j.text("profile",         PROFILE_NAME[profileIndex(s.profile)]);
  j.integer("targetPct",    profileLoss(s.profile));
  j.number("batchHours",    s.batchHours, 2);
  j.number("phaseHours",    t.phaseHours, 2);
  j.integer("speed",        s.speed);
  j.text("startStep",       t.startStep);
  j.text("startPrompt",     t.startPrompt);
  j.integer("stillBlocks",  t.stillBlocks);
  j.number("stillSpread",   t.stillSpread, 1);
  j.integer("stillWaitS",   t.stillWaitS);
  j.boolean("doorSwitchOn", t.doorSwitchOn);
  j.boolean("doorShut",     t.doorShut);
  j.integer("fault",        s.faultCode);
  j.key("warnings");
  j.raw("[");
  bool first = true;
  for (uint8_t i = 0; i < WARN_COUNT; i++) {
    if (!(s.warnings & (1 << i))) continue;
    if (!first) j.comma();
    first = false;
    j.quoted(WARN_NAME[i]);
  }
  j.raw("]");

  // Phone messages
  j.boolean("phoneOn",      t.phoneOn);
  j.integer("phoneSent",    static_cast<long>(t.phoneSent));
  j.integer("phoneFailed",  static_cast<long>(t.phoneFailed));
  j.integer("phoneDropped", static_cast<long>(t.phoneDropped));
  j.integer("phoneWaiting", static_cast<long>(t.phoneWaiting));
  j.integer("phoneLast",    static_cast<long>(t.phoneLast));
  j.close();
  replyJson(200, json_);
}

// The editable settings, with what the page needs to draw a checked input.
// The values are read straight from `live`: only loop() writes them, and a
// float or a byte is read in one step, so it can't be caught half-written.
void WebDashboard::handleSettings() {
  JsonOut j(json_, sizeof(json_));
  j.raw("[");
  for (uint8_t i = 0; i < Settings::count(); i++) {
    const SettingInfo& s = Settings::info(i);
    if (i) j.comma();
    j.open();
    j.text("key",     s.key);
    j.text("group",   s.group);
    j.text("label",   s.label);
    j.text("unit",    s.unit);
    j.number("min",   s.min, s.decimals);
    j.number("max",   s.max, s.decimals);
    j.number("step",  s.step, 1);
    j.integer("dp",   s.decimals);
    j.number("value", Settings::value(i), s.decimals);
    j.number("def",   Settings::defaultValue(i), s.decimals);
    j.close();
  }
  j.raw("]");
  replyJson(200, json_);
}

// Read the "value" field as a number. false = missing or not a number.
static bool argNumber(WebServer& server, float& out) {
  if (!server.hasArg("value")) return false;
  const String text = server.arg("value");
  char* end = nullptr;
  out = strtof(text.c_str(), &end);           // end = where the number stopped
  return end != text.c_str() && !isnan(out);  // nothing read = not a number
}

void WebDashboard::handleControl() {
  DashState s;
  if (!snapshot(s)) { replyError(503, "busy - try again"); return; }
  if (strcmp(s.mode, "TEST") == 0) { replyError(409, "a test is running - it drives the heater and fan"); return; }

  const String cmd = server_.arg("cmd");
  WebCmd c{};
  float v = 0;
  if      (cmd == "auto")   c.type = WebCmd::Type::Auto;
  else if (cmd == "manual") c.type = WebCmd::Type::Manual;
  else if (cmd == "heater" || cmd == "fan") {
    if (!argNumber(server_, v) || v < 0 || v > 100) { replyError(400, "value must be 0 to 100"); return; }
    c.type = cmd == "heater" ? WebCmd::Type::Heater : WebCmd::Type::Fan;
  } else if (cmd == "door") {
    if (!argNumber(server_, v)) { replyError(400, "value must be 1 (on) or 0 (off)"); return; }
    c.type = WebCmd::Type::Door;
  } else {
    replyError(400, "unknown command");
    return;
  }
  c.value = v;
  if (!queueCommand(c)) { replyError(503, "busy - try again"); return; }
  replyJson(200, "{\"ok\":true}");
}

void WebDashboard::handleSet() {
  const int8_t i = Settings::find(server_.arg("key").c_str());
  if (i < 0) { replyError(400, "no such setting"); return; }
  float v = 0;
  if (!argNumber(server_, v)) { replyError(400, "not a number"); return; }
  if (const char* why = Settings::check(i, v)) { replyError(400, why); return; }   // checked here for an instant answer

  WebCmd c{};
  c.type  = WebCmd::Type::Set;
  c.index = static_cast<uint8_t>(i);
  c.value = v;
  if (!queueCommand(c)) { replyError(503, "busy - try again"); return; }
  replyJson(200, "{\"ok\":true}");
}

void WebDashboard::handleReset() {
  WebCmd c{};
  c.type = WebCmd::Type::ResetSettings;
  if (!queueCommand(c)) { replyError(503, "busy - try again"); return; }
  replyJson(200, "{\"ok\":true}");
}
