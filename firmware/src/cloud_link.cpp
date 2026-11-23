// cloud_link.cpp - see cloud_link.h for the behaviour.

#include "cloud_link.h"
#include "config.h"
#include "secret_store.h"
#include "trusted_roots.h"
#include "web_dashboard.h"
#include <WiFi.h>
#include <LittleFS.h>
#include <esp_tls_errors.h>   // what went wrong, when the connection fails

namespace {
// A hex digit's value: '7' -> 7, 'b' -> 11. -1 = not a hex digit.
int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// Find `name` in a form ("cmd=heater&value=40") and copy its value into out.
// Forms are "URL-encoded": a space travels as +, and other awkward characters
// as %XX (XX = the character's code in hex: "%2F" is "/"). Undo that here.
// false = no such field (out is then "").
bool formField(const char* form, const char* name, char* out, size_t cap) {
  const size_t n = strlen(name);
  const char*  p = form;
  while (*p) {
    const char* end = strchr(p, '&');
    if (end == nullptr) end = p + strlen(p);
    if (strncmp(p, name, n) == 0 && p[n] == '=') {
      size_t k = 0;
      for (const char* c = p + n + 1; c < end && k + 1 < cap; c++) {
        if (*c == '+') {
          out[k++] = ' ';
        } else if (*c == '%' && c + 2 < end && hexValue(c[1]) >= 0 && hexValue(c[2]) >= 0) {
          out[k++] = static_cast<char>(hexValue(c[1]) * 16 + hexValue(c[2]));
          c += 2;
        } else {
          out[k++] = *c;
        }
      }
      out[k] = '\0';
      return true;
    }
    p = *end ? end + 1 : end;   // on to the next field
  }
  out[0] = '\0';
  return false;
}

// What went wrong, in words, from esp-mqtt's error report.
const char* describe(const esp_mqtt_error_codes_t* err) {
  if (err == nullptr) return "connection problem";
  if (err->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
    if (err->connect_return_code == MQTT_CONNECTION_REFUSE_BAD_USERNAME ||
        err->connect_return_code == MQTT_CONNECTION_REFUSE_NOT_AUTHORIZED) {
      return "the broker refused the user name or password";
    }
    return "the broker refused the connection";
  }
  switch (err->esp_tls_last_esp_err) {
    case ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME: return "can't find the broker - check MQTT_HOST";
    case ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST:  return "can't connect to the broker";
    case ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT:      return "the broker didn't answer in time";
    case ESP_ERR_MBEDTLS_SSL_HANDSHAKE_FAILED:    return "TLS failed - the broker's certificate didn't check out";
    default:                                      return "network problem";
  }
}

// The Under the hood paths: these need the PIN.
bool isHoodPath(const char* path) {
  static const char* const HOOD[] = {"/api/tech", "/api/settings", "/api/control",
                                     "/api/set", "/api/settings/reset", "/api/ota"};
  for (const char* h : HOOD) if (strcmp(path, h) == 0) return true;
  return false;
}
}  // namespace

void CloudLink::begin(WebDashboard& web) {
  web_ = &web;
  if (Secrets::mqttHost()[0] == '\0') {
    Serial.println("Cloud: OFF - add MQTT_HOST, MQTT_USER and MQTT_PASS to include/secrets.h and flash over USB");
    return;
  }

  snprintf(tStatus_, sizeof(tStatus_), "droog/%s/status", CLOUD_BOX_ID);
  snprintf(tNow_,    sizeof(tNow_),    "droog/%s/now",    CLOUD_BOX_ID);
  snprintf(tReq_,    sizeof(tReq_),    "droog/%s/req",    CLOUD_BOX_ID);
  snprintf(tReply_,  sizeof(tReply_),  "droog/%s/reply",  CLOUD_BOX_ID);

  static char uri[96];   // static: esp-mqtt keeps pointers to these texts
  snprintf(uri, sizeof(uri), "mqtts://%s:%u", Secrets::mqttHost(), CLOUD_PORT);   // mqtts = MQTT over TLS
  static char clientId[32];
  snprintf(clientId, sizeof(clientId), "droog-%s", CLOUD_BOX_ID);

  esp_mqtt_client_config_t cfg = {};   // = {} : every field starts at 0 = "use the default"
  cfg.uri         = uri;
  cfg.client_id   = clientId;
  cfg.username    = Secrets::mqttUser();
  cfg.password    = Secrets::mqttPassword();
  cfg.cert_pem    = TRUSTED_ROOT_CAS;   // only a broker whose certificate chains to these
  cfg.keepalive   = 30;                 // a "still here" every 30 s: the broker spots a dead box within ~45 s
  cfg.lwt_topic   = tStatus_;           // the last will...
  cfg.lwt_msg     = "offline";
  cfg.lwt_qos     = 1;
  cfg.lwt_retain  = 1;                  // ...kept, so a page opened later sees it too
  cfg.buffer_size = 1024;               // incoming: requests are short
  cfg.out_buffer_size = 4096;           // outgoing: longer answers are sent in pieces
  cfg.task_prio   = 0;                  // like the phone task: the TLS maths can't starve the idle task
  cfg.reconnect_timeout_ms = 15000;     // lost? try again every 15 s

  client_ = esp_mqtt_client_init(&cfg);
  requests_ = xQueueCreate(6, sizeof(Request));
  if (client_ == nullptr || requests_ == nullptr) {
    Serial.println("Cloud: OFF - not enough memory");
    client_ = nullptr;
    return;
  }
  esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, onEvent, this);

  // Our own task, priority 0 on core 0 (see begin() in ntfy.cpp for why).
  xTaskCreatePinnedToCore(taskEntry, "cloud", CLOUD_TASK_STACK, this, 0, nullptr, 0);
  Serial.printf("Cloud: ON - box \"%s\", %s (PIN for Under the hood: %s)\n", CLOUD_BOX_ID,
                "connects once Wi-Fi is up", Secrets::hoodPin()[0] ? "set" : "NOT set - the remote hood stays locked");
}

// ---------- esp-mqtt's task ----------
// It calls this for everything that happens. Kept short: note it, or hand a
// request to our task through the queue, and return.

void CloudLink::onEvent(void* self, esp_event_base_t, int32_t, void* data) {
  static_cast<CloudLink*>(self)->handleEvent(static_cast<esp_mqtt_event_handle_t>(data));
}

void CloudLink::handleEvent(esp_mqtt_event_handle_t e) {
  switch (e->event_id) {
    case MQTT_EVENT_CONNECTED:
      connected_ = everConnected_ = justConnected_ = true;
      error_ = "";
      break;

    case MQTT_EVENT_DISCONNECTED:
      connected_ = false;
      break;

    case MQTT_EVENT_DATA: {
      // Only whole, short messages on our request topic. (A long message
      // arrives in pieces; a request never is one.)
      const size_t reqLen = strlen(tReq_);
      if (e->topic == nullptr || static_cast<size_t>(e->topic_len) != reqLen || strncmp(e->topic, tReq_, reqLen) != 0) break;
      if (e->current_data_offset != 0 || e->data_len != e->total_data_len || e->data_len >= static_cast<int>(REQ_MAX)) break;
      Request r;
      memcpy(r.text, e->data, e->data_len);   // e->data has no '\0' at the end: add one
      r.text[e->data_len] = '\0';
      got_ = got_ + 1;
      xQueueSend(requests_, &r, 0);           // full = dropped: the page asks again
      break;
    }

    case MQTT_EVENT_ERROR:
      error_ = describe(e->error_handle);
      break;

    default:
      break;
  }
}

// ---------- Our task ----------

void CloudLink::taskEntry(void* self) {
  static_cast<CloudLink*>(self)->run();
}

void CloudLink::run() {
  uint32_t lastNowMs = 0;
  Request r;
  for (;;) {
    // Start connecting once Wi-Fi is up. After that esp-mqtt reconnects by itself.
    if (!started_) {
      if (WiFi.status() == WL_CONNECTED) {
        esp_mqtt_client_start(client_);
        started_ = true;
      } else {
        vTaskDelay(pdMS_TO_TICKS(500));
        continue;
      }
    }

    if (justConnected_) {
      justConnected_ = false;
      onConnected();
      lastNowMs = millis();
    }

    // A request waiting? While a log is being sent, don't wait for one -
    // otherwise sleep up to 50 ms here (a sleeping task costs nothing).
    if (xQueueReceive(requests_, &r, pdMS_TO_TICKS(logActive_ ? 0 : 50)) == pdTRUE) handle(r.text);

    if (logActive_) sendLogPiece();

    // The readings: every 2 s while a page is open, every 60 s otherwise.
    const uint32_t every = watched() ? CLOUD_FAST_MS : CLOUD_SLOW_MS;
    if (connected_ && millis() - lastNowMs >= every) {
      lastNowMs = millis();
      sendNow();
    }
  }
}

void CloudLink::onConnected() {
  Serial.println("Cloud: connected");
  // A fresh connection starts with no subscriptions ("clean session"), so ask
  // for the requests topic every time. QoS 0: "at most once" - a lost request
  // just times out on the page, and it asks again.
  esp_mqtt_client_subscribe(client_, tReq_, 0);
  publish(tStatus_, "online", 6, true);   // retained: replaces the last will's "offline"
  sendNow();
}

bool CloudLink::watched() const {
  // Signed difference: still true while the time is BEFORE watchUntil, and
  // correct even when millis() wraps round after 49 days.
  return static_cast<int32_t>(watchUntilMs_ - millis()) > 0;
}

bool CloudLink::publish(const char* topic, const char* data, size_t len, bool retain) {
  if (!connected_) return false;
  // QoS 0, fire and forget: a lost reading is replaced 2 s later anyway.
  // This waits while the message goes out - only this task waits, never loop().
  if (esp_mqtt_client_publish(client_, topic, data, static_cast<int>(len), 0, retain ? 1 : 0) < 0) return false;
  sent_ = sent_ + 1;
  return true;
}

void CloudLink::sendNow() {
  DashState s;
  if (!web_->snapshot(s)) return;
  const size_t n = WebJson::now(out_, sizeof(out_), s);
  publish(tNow_, out_, n, true);   // retained: the last readings wait at the broker
}

// An answer: the header line "<id> <code>", then the JSON.
void CloudLink::sendJson(const char* id, int code, size_t (*build)(char*, size_t)) {
  const int h = snprintf(out_, 32, "%s %d\n", id, code);
  const size_t n = build(out_ + h, sizeof(out_) - h);
  publish(tReply_, out_, h + n, false);
}

void CloudLink::sendError(const char* id, int code, const char* why) {
  const int h = snprintf(out_, 32, "%s %d\n", id, code);
  const size_t n = WebJson::error(out_ + h, sizeof(out_) - h, why);
  publish(tReply_, out_, h + n, false);
}

// The PIN's guard. No PIN set = never. Wrong PINs: as many tries as you like,
// but after each wrong one EVERY PIN waits 5 s - even the right one. Someone
// guessing gets one try per 5 s: all 10,000 four-digit PINs would take ~14 hours.
bool CloudLink::pinOk(const char* pin, int& code, const char*& why) {
  const char* real = Secrets::hoodPin();
  if (real[0] == '\0') { code = 403; why = "no PIN is set on the box, so Under the hood is locked remotely"; return false; }

  if (pinWait_ && millis() - wrongAtMs_ < PIN_RETRY_MS) {
    code = 429; why = "wait 5 s after a wrong PIN";
    return false;
  }
  pinWait_ = false;

  if (pin == nullptr || strcmp(pin, real) != 0) {
    pinWait_   = true;
    wrongAtMs_ = millis();
    Serial.println("Cloud: wrong PIN for Under the hood");
    code = 401; why = "wrong PIN";
    return false;
  }
  return true;
}

void CloudLink::handle(char* text) {
  // Line 1: "<id> <path> [<PIN>]". After the line break: the form, if any.
  char* body = strchr(text, '\n');
  if (body != nullptr) *body++ = '\0';
  else                 body = text + strlen(text);   // no form: an empty one

  // strtok_r cuts the line at each space, one piece per call.
  char* rest = nullptr;
  const char* id   = strtok_r(text, " ", &rest);
  char*       path = strtok_r(nullptr, " ", &rest);
  const char* pin  = strtok_r(nullptr, " ", &rest);
  if (id == nullptr || path == nullptr || strlen(id) > 12) return;   // not a request: ignore it

  // "/log?file=x.csv&from=0": the part after the ? is a form too.
  char* query = strchr(path, '?');
  if (query != nullptr) *query++ = '\0';
  else                  query = path + strlen(path);

  // --- No PIN needed: what the dashboard shows ---
  if (strcmp(path, "/watch") == 0) {             // a page is open: readings every 2 s
    const bool wasWatched = watched();
    watchUntilMs_ = millis() + CLOUD_WATCH_MS;
    if (!wasWatched) sendNow();                  // and one straight away
    return;                                      // (no answer needed)
  }
  if (strcmp(path, "/api/now") == 0) {
    DashState s;
    if (!web_->snapshot(s)) { sendError(id, 503, "busy - try again"); return; }
    const int h = snprintf(out_, 32, "%s 200\n", id);
    const size_t n = WebJson::now(out_ + h, sizeof(out_) - h, s);
    publish(tReply_, out_, h + n, false);
    return;
  }
  if (strcmp(path, "/api/files") == 0) { sendJson(id, 200, WebJson::files); return; }
  if (strcmp(path, "/log") == 0) {
    char name[32], from[16];
    formField(query, "file", name, sizeof(name));
    formField(query, "from", from, sizeof(from));
    if (!safeLogName(name)) { sendError(id, 400, "bad file name"); return; }
    if (logActive_)         { sendError(id, 503, "busy sending another log - try again"); return; }
    File f = LittleFS.open(String("/") + name, FILE_READ);
    if (!f) { sendError(id, 404, "no such log"); return; }
    logTotal_ = f.size();
    f.close();
    logFrom_ = min(static_cast<uint32_t>(strtoul(from, nullptr, 10)), logTotal_);
    strncpy(logId_, id, sizeof(logId_) - 1);
    strncpy(logName_, name, sizeof(logName_) - 1);
    logActive_ = true;                           // run() sends it, a piece at a time
    return;
  }

  // --- Everything else is Under the hood: the PIN first ---
  if (!isHoodPath(path)) { sendError(id, 404, "no such path"); return; }
  int code = 0;
  const char* why = nullptr;
  if (!pinOk(pin, code, why)) { sendError(id, code, why); return; }

  if (strcmp(path, "/api/tech") == 0) {
    DashState s;
    TechState t;
    if (!web_->snapshot(s, &t)) { sendError(id, 503, "busy - try again"); return; }
    const int h = snprintf(out_, 32, "%s 200\n", id);
    const size_t n = WebJson::tech(out_ + h, sizeof(out_) - h, s, t);
    publish(tReply_, out_, h + n, false);
    return;
  }
  if (strcmp(path, "/api/settings") == 0) { sendJson(id, 200, WebJson::settings); return; }

  // The changes: the same checks as the home page's, through the same functions.
  char a[32], b[32];
  if (strcmp(path, "/api/control") == 0) {
    formField(body, "cmd", a, sizeof(a));
    formField(body, "value", b, sizeof(b));
    code = web_->control(a, b, why);
  } else if (strcmp(path, "/api/set") == 0) {
    formField(body, "key", a, sizeof(a));
    formField(body, "value", b, sizeof(b));
    code = web_->set(a, b, why);
  } else if (strcmp(path, "/api/settings/reset") == 0) {
    code = web_->resetSettings(why);
  } else {   // /api/ota
    formField(body, "tag", a, sizeof(a));
    code = web_->update(a, why);
  }
  if (code == 200) {
    const int h = snprintf(out_, 32, "%s 200\n", id);
    memcpy(out_ + h, "{\"ok\":true}", 11);
    publish(tReply_, out_, h + 11, false);
    Serial.printf("Cloud: %s done\n", path);
  } else {
    sendError(id, code, why);
  }
}

// The next piece of the log being sent: "<id> 200 <from> <total>\n<bytes>".
// The page knows it has the lot when from + the piece's length reaches total.
void CloudLink::sendLogPiece() {
  const uint32_t want = min(static_cast<uint32_t>(CLOUD_LOG_CHUNK), logTotal_ - logFrom_);
  const int h = snprintf(out_, 64, "%s 200 %lu %lu\n", logId_,
                         static_cast<unsigned long>(logFrom_), static_cast<unsigned long>(logTotal_));
  size_t n = 0;
  if (want > 0) {
    // Open, read one piece, close: the file is never held open while loop()
    // adds its next row to it.
    File f = LittleFS.open(String("/") + logName_, FILE_READ);
    if (f && f.seek(logFrom_)) n = f.read(reinterpret_cast<uint8_t*>(out_ + h), want);
    if (f) f.close();
    if (n == 0) {
      logActive_ = false;
      sendError(logId_, 500, "couldn't read the log");
      return;
    }
  }
  if (!publish(tReply_, out_, h + n, false)) {   // connection lost: give up; the page asks again
    logActive_ = false;
    return;
  }
  logFrom_ += n;
  if (logFrom_ >= logTotal_) logActive_ = false;   // that was the last piece
}

const char* CloudLink::stateText() const {
  if (client_ == nullptr)              return "off";
  if (!started_)                       return "waiting for Wi-Fi";
  if (connected_)                      return "connected";
  return everConnected_ ? "lost - reconnecting" : "connecting";
}
