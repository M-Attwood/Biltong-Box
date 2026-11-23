// ota.cpp - see ota.h for the behaviour.

#include "ota.h"
#include "config.h"
#include "trusted_roots.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>          // writes a firmware image into the other slot, then checks it
#include <Preferences.h>
#include <esp_ota_ops.h>     // the ESP-IDF's slot and rollback functions
#include <cstdarg>

// Arduino's start-up code asks this before setup(): "will the program check
// a new firmware itself?" Its own answer is no, and it then accepts any new
// firmware at once. We say YES, so a new firmware stays ON TRIAL until
// Ota::update() decides. extern "C": the question is asked from C code, so the
// answer must have a plain C name for the linker to find it.
extern "C" bool verifyRollbackLater() { return true; }

namespace {
// A release name: "v", then digits and dots only (v1.2.1). Anything else is
// refused, so nobody can slip "../" or a different address into the URL.
bool goodTag(const char* tag) {
  const size_t n = strlen(tag);
  if (n < 2 || n > 12 || tag[0] != 'v' || !isdigit(static_cast<unsigned char>(tag[1]))) return false;
  for (size_t i = 1; i < n; i++) {
    if (!isdigit(static_cast<unsigned char>(tag[i])) && tag[i] != '.') return false;
  }
  return true;
}

// The update being tried is remembered in flash across the restart, so the
// new firmware (or the old one, after a rollback) can say how it went.
constexpr const char* PREFS = "droogota";
}  // namespace

void Ota::begin() {
  // Which slot is running, and is it on trial? The bootloader marks a freshly
  // installed slot PENDING_VERIFY when it first starts it.
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t st;
  trial_ = esp_ota_get_state_partition(running, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;

  Preferences p;
  p.begin(PREFS, false);
  char tried[16] = "";
  p.getString("tag", tried, sizeof(tried));
  char mine[16];
  snprintf(mine, sizeof(mine), "v%s", FW_VERSION);

  if (trial_) {
    Serial.printf("Update: running %s ON TRIAL - kept after %u min if all is well\n",
                  mine, static_cast<unsigned>(OTA_HEALTHY_MS / 60000));
  } else if (tried[0] != '\0') {
    // An update was installed, but this isn't it: the new one didn't make it
    // through its trial, and the ESP32 went back to this slot.
    if (strcmp(tried, mine) != 0) {
      Serial.printf("Update: %s didn't start properly - back on %s\n", tried, mine);
      setNews("The update to %s didn't start properly, so the box went back to %s by itself.", tried, mine);
    }
    p.remove("tag");
  }
  p.end();
  Serial.printf("Update: slot %s, %s\n", running ? running->label : "?", trial_ ? "on trial" : "kept");
}

int Ota::request(const char* tag, const char*& why) {
  if (tag == nullptr || !goodTag(tag)) { why = "not a release name (like v1.2.1)"; return 400; }
  char mine[16];
  snprintf(mine, sizeof(mine), "v%s", FW_VERSION);
  if (strcmp(tag, mine) == 0) { why = "the box is already running that version"; return 409; }
  if (WiFi.status() != WL_CONNECTED) { why = "no Wi-Fi"; return 503; }
  if (trial_) { why = "the last update is still on trial - wait a few minutes"; return 409; }

  // Check and claim in one step, so two requests at once can't both start.
  portENTER_CRITICAL(&lock_);
  const bool free = state_ == State::Idle || state_ == State::Failed;
  if (free) state_ = State::Downloading;
  portEXIT_CRITICAL(&lock_);
  if (!free) { why = "an update is already under way"; return 409; }

  strncpy(tag_, tag, sizeof(tag_) - 1);
  tag_[sizeof(tag_) - 1] = '\0';
  error_    = "";
  percent_  = 0;
  httpCode_ = 0;

  // Priority 0 (like the phone task): the TLS maths can't starve the idle
  // task and its watchdog check. Core 0, so loop() keeps core 1 to itself.
  if (xTaskCreatePinnedToCore(taskEntry, "ota", OTA_TASK_STACK, this, 0, nullptr, 0) != pdPASS) {
    state_ = State::Failed;
    error_ = "not enough memory to start";
    why = error_;
    return 503;
  }
  Serial.printf("Update: installing %s from github.com/%s\n", tag_, OTA_REPO);
  why = nullptr;
  return 200;
}

void Ota::taskEntry(void* self) {
  static_cast<Ota*>(self)->run();
  vTaskDelete(nullptr);   // a FreeRTOS task must never just return: it deletes itself
}

void Ota::fail(const char* why, int16_t code) {
  error_    = why;
  httpCode_ = code;
  state_    = State::Failed;
  Serial.printf("Update: FAILED - %s (%d)\n", why, code);
}

void Ota::run() {
  // e.g. https://github.com/M-Attwood/Biltong-Box/releases/download/v1.2.1/firmware.bin
  char url[160];
  snprintf(url, sizeof(url), "https://github.com/%s/releases/download/%s/%s", OTA_REPO, tag_, OTA_FILE);

  WiFiClientSecure tls;
  tls.setCACert(TRUSTED_ROOT_CAS);   // github.com AND the file server it sends us on to
  tls.setHandshakeTimeout(OTA_TIMEOUT_MS / 1000);

  HTTPClient http;
  // GitHub answers "302 Found: it's over there" (a temporary address on its file
  // server). STRICT = follow that for a GET, as browsers do.
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setConnectTimeout(OTA_TIMEOUT_MS);
  http.setTimeout(OTA_TIMEOUT_MS);
  if (!http.begin(tls, url)) { fail("bad address"); return; }

  const int code = http.GET();
  if (code != 200) {
    http.end();
    fail(code == 404 ? "no such release, or it has no firmware.bin"
       : code < 0    ? "couldn't reach GitHub (or its certificate didn't check out)"
                     : "GitHub said no", static_cast<int16_t>(code));
    return;
  }

  const int size = http.getSize();   // Content-Length: how many bytes are coming
  if (size <= 0) { http.end(); fail("GitHub didn't say how big the file is"); return; }

  // Update.begin() picks the other slot and checks the file will fit in it.
  if (!Update.begin(size)) {
    http.end();
    fail(Update.errorString());
    return;
  }

  // Copy the download into the flash, a piece at a time, as it arrives.
  WiFiClient* stream = http.getStreamPtr();
  static uint8_t buf[2048];          // static: kept off this task's stack
  int      got     = 0;
  uint32_t lastMs  = millis();
  while (got < size) {
    const size_t ready = stream->available();
    if (ready == 0) {
      if (!http.connected() || millis() - lastMs > OTA_TIMEOUT_MS) {
        Update.abort();
        http.end();
        fail("the download stopped part-way");
        return;
      }
      vTaskDelay(pdMS_TO_TICKS(5));
      continue;
    }
    const size_t n = stream->readBytes(buf, min(ready, sizeof(buf)));
    if (Update.write(buf, n) != n) {
      Update.abort();
      http.end();
      fail(Update.errorString());
      return;
    }
    got     += n;
    lastMs   = millis();
    percent_ = static_cast<uint8_t>(static_cast<uint64_t>(got) * 100 / size);
  }
  http.end();

  // end(true): checks the whole image - its header, and its SHA-256 fingerprint
  // against the one the compiler appended - and only then marks it to boot.
  if (!Update.end(true)) { fail(Update.errorString()); return; }

  Preferences p;                     // remember what we installed, for after the restart
  p.begin(PREFS, false);
  p.putString("tag", tag_);
  p.end();

  Serial.printf("Update: %s downloaded and checked (%d bytes) - restarting\n", tag_, got);
  state_ = State::Installed;         // loop() sees this and restarts the box
}

void Ota::update(bool cloudNeeded, bool cloudReached) {
  if (!trial_) return;
  const uint32_t up = millis();      // ms since this boot

  if (up >= OTA_HEALTHY_MS && (!cloudNeeded || cloudReached)) {
    // It has run long enough, and it can be reached: keep it.
    esp_ota_mark_app_valid_cancel_rollback();
    trial_ = false;
    Preferences p;
    p.begin(PREFS, false);
    p.remove("tag");
    p.end();
    Serial.printf("Update: v%s passed its trial - kept\n", FW_VERSION);
    setNews("Updated to v%s. It passed its trial (running %u min, online), so the box keeps it.",
            FW_VERSION, static_cast<unsigned>(up / 60000));
    return;
  }
  if (up >= OTA_GIVE_UP_MS) {
    // Running, but nobody can reach it. Better the old firmware that could.
    Serial.println("Update: no cloud within 10 min - going back to the old firmware");
    delay(100);                                   // let the Serial line out
    esp_ota_mark_app_invalid_rollback_and_reboot();   // doesn't return
  }
}

const char* Ota::stateText() const {
  switch (state_) {
    case State::Downloading: return "downloading";
    case State::Installed:   return "installed - restarting";
    case State::Failed:      return "failed";
    default:                 return trial_ ? "on trial" : "idle";
  }
}

void Ota::setNews(const char* format, ...) {
  va_list args;
  va_start(args, format);
  vsnprintf(news_, sizeof(news_), format, args);
  va_end(args);
  newsReady_ = true;
}

const char* Ota::takeNews() {
  if (!newsReady_) return nullptr;
  newsReady_ = false;
  return news_;
}
