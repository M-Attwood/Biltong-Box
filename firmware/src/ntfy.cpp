// ntfy.cpp - see ntfy.h for the behaviour.

#include "ntfy.h"
#include "config.h"
#include "trusted_roots.h"
#include "secret_store.h"   // the topic (v1.2.0: kept in flash, not in the firmware)
#include <WiFi.h>
#include <WiFiClientSecure.h>   // HTTPS: an encrypted (TLS) connection with certificate checks
#include <HTTPClient.h>         // builds and sends the web request

// The topic is the secret part: it comes from secrets.h through the flash
// (secret_store.h). No topic = no phone messages; everything else still works.

namespace {
// strncpy() that always ends the text properly, even if it had to cut it short.
void copyText(char* dst, size_t size, const char* src) {
  strncpy(dst, src ? src : "", size - 1);
  dst[size - 1] = '\0';
}

// HTTPClient's result as words. 200 = OK. Negative = it never got an answer.
const char* resultText(int code) {
  if (code == 0)   return "nothing sent yet";
  if (code == 200) return "OK";
  if (code == 429) return "ntfy says too many messages - wait a while";
  if (code == -1)  return "couldn't connect: no internet, or ntfy.sh's certificate didn't check out";
  if (code == -11) return "no answer in time";
  if (code < 0)    return "connection problem";
  return "ntfy refused it";
}
}  // namespace

void Ntfy::begin() {
  if (Secrets::ntfyTopic()[0] == '\0') {
    Serial.println("Phone: OFF - add #define NTFY_TOPIC to include/secrets.h and flash over USB");
    return;
  }

  // The mailbox: NTFY_QUEUE_LENGTH slots, each the size of one Message.
  queue_ = xQueueCreate(NTFY_QUEUE_LENGTH, sizeof(Message));
  if (queue_ == nullptr) {
    Serial.println("Phone: OFF - not enough memory for the message queue");
    return;
  }

  // Start the sending task:
  //   taskEntry        the function it runs
  //   "ntfy"           its name (for debugging)
  //   NTFY_TASK_STACK  its own stack, in bytes: a TLS handshake needs a deep one
  //   this             passed to taskEntry, so it knows which Ntfy it works for
  //   0                priority 0, the same as the "idle" task. Crypto maths keeps
  //                    the CPU busy for a second or so; at equal priority the two
  //                    take turns, so idle still runs and feeds the watchdog
  //   nullptr          we don't need a handle to it later
  //   0                core 0, alongside Wi-Fi. loop() keeps core 1 to itself
  xTaskCreatePinnedToCore(taskEntry, "ntfy", NTFY_TASK_STACK, this, 0, nullptr, 0);

  // Not the topic itself: Serial logs get copied and pasted, and the topic is the key.
  Serial.printf("Phone: ON - messages go to %s/<your topic>\n", NTFY_SERVER);
}

bool Ntfy::send(const char* title, const char* body, Priority p, const char* tags) {
  Serial.printf("Phone: \"%s\" - %s\n", title, body);   // always shown on the Serial Monitor too
  if (queue_ == nullptr) return false;

  Message m;
  copyText(m.title, sizeof(m.title), title);
  copyText(m.body,  sizeof(m.body),  body);
  copyText(m.tags,  sizeof(m.tags),  tags);
  m.priority = static_cast<uint8_t>(p);
  m.queuedMs = millis();

  // The last argument is how long to wait for a free slot: 0 = not at all.
  // loop() must never stall here, so a full mailbox just drops the message.
  if (xQueueSend(queue_, &m, 0) != pdTRUE) {
    dropped_ = dropped_ + 1;
    Serial.println("Phone: queue full - message dropped");
    return false;
  }
  return true;
}

void Ntfy::taskEntry(void* self) {
  // FreeRTOS can only start plain functions, so it gets "this" as a void*
  // (a pointer to anything) and we turn it back into an Ntfy*.
  static_cast<Ntfy*>(self)->run();
}

void Ntfy::run() {
  Message m;
  for (;;) {   // a task never returns
    // Sleep until a message arrives. portMAX_DELAY = wait for ever. A sleeping
    // task uses no CPU time at all.
    xQueueReceive(queue_, &m, portMAX_DELAY);

    uint32_t waitMs = NTFY_RETRY_MIN_MS;
    for (uint8_t attempt = 1; ; attempt++) {
      // No Wi-Fi: wait for it. That doesn't count as a failed try.
      // vTaskDelay() = sleep this task only; loop() carries on regardless.
      while (WiFi.status() != WL_CONNECTED) vTaskDelay(pdMS_TO_TICKS(1000));

      const int code = post(m);
      lastCode_ = code;
      if (code == 200) {
        sent_ = sent_ + 1;
        Serial.printf("Phone: sent \"%s\"\n", m.title);
        break;
      }
      if (attempt >= NTFY_MAX_TRIES) {
        failed_ = failed_ + 1;
        Serial.printf("Phone: gave up on \"%s\" after %u tries (%d: %s)\n", m.title, attempt, code, resultText(code));
        break;
      }
      Serial.printf("Phone: couldn't send \"%s\" (%d: %s) - trying again in %u s\n",
                    m.title, code, resultText(code), static_cast<unsigned>(waitMs / 1000));
      vTaskDelay(pdMS_TO_TICKS(waitMs));
      waitMs = min(waitMs * 2, NTFY_RETRY_MAX_MS);
    }
  }
}

int Ntfy::post(const Message& m) {
  WiFiClientSecure tls;              // the encrypted connection
  tls.setCACert(TRUSTED_ROOT_CAS);   // only talk if ntfy.sh's certificate chains to these roots
  tls.setHandshakeTimeout(NTFY_TIMEOUT_MS / 1000);   // this one is in seconds

  HTTPClient http;
  http.setConnectTimeout(NTFY_TIMEOUT_MS);
  http.setTimeout(NTFY_TIMEOUT_MS);
  if (!http.begin(tls, String(NTFY_SERVER) + "/" + Secrets::ntfyTopic())) return -100;

  // ntfy reads its options from HTTP headers. Headers must be plain ASCII,
  // which is why titles say "C" and not "°C" (the body can hold anything).
  http.addHeader("Title", m.title);
  const char priority[2] = { static_cast<char>('0' + m.priority), '\0' };   // e.g. "4"
  http.addHeader("Priority", priority);
  if (m.tags[0] != '\0') http.addHeader("Tags", m.tags);
  // Tap the message: open the dashboard - the remote one if the cloud is set up.
  if (Secrets::mqttHost()[0] != '\0') http.addHeader("Click", REMOTE_PAGE_URL);
  else                                http.addHeader("Click", String("http://") + WIFI_HOSTNAME + ".local/");
  http.addHeader("Content-Type", "text/plain; charset=utf-8");

  // A message that had to wait (Wi-Fi down, ntfy busy) says how old it is.
  char body[sizeof(m.body) + 32];
  const uint32_t ageMin = (millis() - m.queuedMs) / 60000;
  if (ageMin >= 2) snprintf(body, sizeof(body), "%s (from %u min ago)", m.body, static_cast<unsigned>(ageMin));
  else             copyText(body, sizeof(body), m.body);

  const int code = http.POST(reinterpret_cast<uint8_t*>(body), strlen(body));
  http.end();   // close the connection, free the TLS memory
  return code;
}

void Ntfy::printStatus() const {
  if (!enabled()) {
    Serial.println("Phone: OFF - no NTFY_TOPIC (include/secrets.h, flashed over USB)");
    return;
  }
  Serial.printf("Phone: %u sent, %u gave up, %u dropped, %u waiting. Last result: %d (%s)\n",
                static_cast<unsigned>(sent_), static_cast<unsigned>(failed_), static_cast<unsigned>(dropped_),
                static_cast<unsigned>(uxQueueMessagesWaiting(queue_)), static_cast<int>(lastCode_),
                resultText(lastCode_));
}
