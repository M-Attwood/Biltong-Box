// cloud_link.h - the box's line to the internet (v1.2.0), so the dashboard
// and Under the hood work from anywhere, not just on the home Wi-Fi.
//
// The problem: a phone on mobile data can't reach a box behind a home router
// (the router lets nothing in from outside). The answer: both connect OUT to a
// meeting point on the internet - an MQTT "broker" (HiveMQ Cloud, free) - and
// it passes messages between them.
//
// MQTT in four words: publish, subscribe, topic, broker.
//   - A message is PUBLISHED to a TOPIC, a name like "droog/box1/now".
//   - Anyone who SUBSCRIBED to that topic gets a copy, from the BROKER.
//   - A RETAINED message is kept by the broker and handed to anyone who
//     subscribes later - so a page opened at 3 am sees the last readings at once.
//   - The LAST WILL is a message the box leaves with the broker when it
//     connects: "if I vanish, tell everyone this". So "offline" goes out even
//     when the power is cut and the box can't say it itself.
//
// The topics (droog/box1/...):
//   status   box -> pages  "online", or "offline" (the last will). Retained.
//   now      box -> pages  the /api/now JSON. Retained. Every 60 s, or every
//                          2 s while a page is open (it says so with /watch).
//   req      page -> box   a request: "<id> <path> [<PIN>]\n<form>"
//                            e.g.  "k3x9 /api/set 4821\nkey=fanStep&value=4"
//   reply    box -> pages  the answer: "<id> <code>\n<JSON>"
//                          or a piece of a log: "<id> <code> <from> <total>\n<CSV>"
// The id is made up by the page, so it can tell its own answers apart.
//
// The paths are the web server's (web_dashboard.h), plus /watch:
//   /watch                       a page is open: send readings every 2 s for a minute
//   /api/now  /api/files         the dashboard: no PIN
//   /log?file=NAME&from=N        a log, from byte N: no PIN. Sent in 3 KB pieces,
//                                so the page asks only for what's new since last time
//   /api/tech  /api/settings  /api/control  /api/set  /api/settings/reset  /api/ota
//                                Under the hood: need the PIN. No PIN set = refused.
//                                Wrong PINs: as many tries as you like, but after
//                                each wrong one the box waits 5 s before it checks
//                                any PIN again - so guessing is slow.
//
// Security, in layers:
//   1. TLS: the connection is encrypted, and the broker's certificate is
//      checked against trusted_roots.h, so nobody can pretend to be it.
//   2. The broker login (user name + password): without it, nothing at all.
//   3. The PIN: the login lets you WATCH; only the PIN lets you CHANGE things.
//   4. The box checks every change itself, exactly as for the home page, and the
//      safety layers can't be switched off from anywhere.
//
// Like the phone messages, it all runs in a task on core 0. loop() never waits
// for the internet.

#pragma once
#include <Arduino.h>
#include <mqtt_client.h>   // ESP-IDF's MQTT client ("esp-mqtt"), built into the ESP32's libraries
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

class WebDashboard;

class CloudLink {
public:
  void begin(WebDashboard& web);   // setup(), after dashboard.begin(). Off without a cloud login.

  bool enabled() const      { return client_ != nullptr; }
  bool connected() const    { return connected_; }
  bool reachedOnce() const  { return everConnected_; }   // since this boot (the update trial)
  bool watched() const;                                    // a remote page is open
  const char* stateText() const;
  const char* errorText() const { return error_; }        // "" = none
  uint32_t sent() const { return sent_; }
  uint32_t got() const  { return got_; }

private:
  static constexpr size_t REQ_MAX = 320;   // a request is short: path, PIN, a few fields
  struct Request { char text[REQ_MAX]; };

  // esp-mqtt calls this from ITS task for every event: connected, a message...
  static void onEvent(void* self, esp_event_base_t base, int32_t id, void* data);
  void handleEvent(esp_mqtt_event_handle_t e);

  static void taskEntry(void* self);
  void run();                                    // our task: requests, readings, logs
  void onConnected();
  void handle(char* text);                       // one request
  bool pinOk(const char* pin, int& code, const char*& why);
  void sendNow();
  void sendJson(const char* id, int code, size_t (*build)(char*, size_t));
  void sendError(const char* id, int code, const char* why);
  void sendLogPiece();
  bool publish(const char* topic, const char* data, size_t len, bool retain);

  esp_mqtt_client_handle_t client_ = nullptr;
  QueueHandle_t requests_ = nullptr;    // esp-mqtt's task -> our task
  WebDashboard* web_ = nullptr;

  char tStatus_[32], tNow_[32], tReq_[32], tReply_[32];   // the topic names
  char out_[6400];                      // answers are built here: header line + JSON (our task only)

  volatile bool     started_ = false, connected_ = false, everConnected_ = false, justConnected_ = false;
  volatile uint32_t sent_ = 0, got_ = 0, watchUntilMs_ = 0;
  const char*       error_ = "";

  // The log being sent, a piece at a time
  bool     logActive_ = false;
  char     logId_[16] = "", logName_[32] = "";
  uint32_t logFrom_ = 0, logTotal_ = 0;

  // The PIN's guard: when the last wrong PIN came in
  bool     pinWait_ = false;
  uint32_t wrongAtMs_ = 0;
};
