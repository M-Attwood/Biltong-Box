// web_dashboard.cpp - see web_dashboard.h for the behaviour.

#include "web_dashboard.h"
#include "web_page.h"
#include "faults.h"
#include "warnings.h"
#include "recipe.h"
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
  if (lock_ == nullptr) {
    Serial.println("Dashboard: OFF - not enough memory");
    return;
  }

  // Which function answers which address. [this] lets the little unnamed
  // functions ("lambdas") call this object's own handlers.
  server_.on("/",          HTTP_GET, [this] { handlePage(); });
  server_.on("/api/now",   HTTP_GET, [this] { handleNow(); });
  server_.on("/api/files", HTTP_GET, [this] { handleFiles(); });
  server_.on("/log",       HTTP_GET, [this] { handleLog(); });
  server_.onNotFound([this] { server_.send(404, "text/plain", "Not here. Try /"); });

  // Priority 1, core 0. Serving is mostly waiting on the network, which lets
  // the idle task (and its watchdog check) run in between.
  xTaskCreatePinnedToCore(taskEntry, "web", WEB_TASK_STACK, this, 1, nullptr, 0);
  Serial.println("Dashboard: ON - http://biltong.local (or the IP address 'n' shows)");
}

void WebDashboard::publish(const DashState& s) {
  if (lock_ == nullptr) return;
  // Take the mutex (wait at most 5 ms: the web task only ever holds it for a
  // copy), swap in the new readings, give it back.
  if (xSemaphoreTake(lock_, pdMS_TO_TICKS(5)) == pdTRUE) {
    state_ = s;
    xSemaphoreGive(lock_);
  }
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
  if (xSemaphoreTake(lock_, pdMS_TO_TICKS(100)) != pdTRUE) {
    server_.send(503, "text/plain", "busy");
    return;
  }
  s = state_;                        // our own copy: loop() can publish again straight away
  xSemaphoreGive(lock_);

  const uint8_t p = profileIndex(s.profile);
  JsonOut j(json_, sizeof(json_));
  j.open();
  j.text("phase",        Batch::phaseName(s.phase));
  j.text("dryingPhase",  Batch::phaseName(s.dryingPhase));
  j.text("profile",      PROFILE_NAME[p]);
  j.integer("targetPct", PROFILE_LOSS[p]);
  j.integer("batchNo",   s.batchNo);
  j.number("batchHours", s.batchHours, 2);
  j.integer("speed",     s.speed);
  j.text("mode",         s.mode);
  j.integer("fault",     s.faultCode);
  j.text("faultText",    s.faultCode ? faultDescription(s.faultCode) : "");
  j.number("tempC",      s.tempC, 2);
  j.number("rh",         s.rh, 1);
  j.number("aimC",       s.aimC, 1);
  j.number("rhLow",      s.rhLow, 0);
  j.number("rhHigh",     s.rhHigh, 0);
  j.integer("heaterPct", s.heaterPct);
  j.integer("heaterLimit", s.heaterLimitPct);
  j.boolean("heaterBlocked", s.heaterBlocked);
  j.text("heaterBlock",  s.heaterBlock);
  j.integer("fanPct",    s.fanPct);
  j.integer("fanRpm",    s.fanRpm);
  j.number("startG",     s.startG, 0);
  j.number("nowG",       s.nowG, 1);
  j.number("lossPct",    s.lossPct, 2);
  j.number("integrityPts", s.integrityPts, 2);
  const char grade[2] = { s.grade, '\0' };
  j.text("grade",        grade);
  j.boolean("byWeight",  s.byWeight);
  j.text("door",         s.door);
  j.integer("uptimeS",   static_cast<long>(s.uptimeS));
  j.integer("rssi",      WiFi.RSSI());

  // The recipe (recipe.h), so the charts can draw each phase's aim and band
  // and the phase cards can show the targets. It never changes while running.
  j.integer("drying1Hours",   DRYING1_HOURS);
  j.integer("drying2GoalPct", DRYING2_GOAL_PCT);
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

  // The active warnings, as a list of {name, text}.
  j.key("warnings");
  j.raw("[");
  bool firstWarning = true;
  for (uint8_t i = 0; i < WARN_COUNT; i++) {
    if (!(s.warnings & (1 << i))) continue;
    if (!firstWarning) j.comma();
    firstWarning = false;
    j.raw("{\"name\":");  j.quoted(WARN_NAME[i]);
    j.raw(",\"text\":");  j.quoted(WARN_TEXT[i]);
    j.raw("}");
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
