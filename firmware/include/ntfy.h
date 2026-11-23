// ntfy.h - sends messages to your phone through ntfy (https://ntfy.sh). Step 14.
//
// ntfy is a free "push notification" service. The phone app subscribes to a
// TOPIC (a name you make up), and anything POSTed to https://ntfy.sh/<topic>
// pops up on the phone. No account needed. The topic name is the only key:
// anyone who knows it can read the messages, so make it long and random. It
// lives in include/secrets.h (NTFY_TOPIC), which git ignores.
//
// Sending one takes a second or two (find ntfy.sh, a secure TLS handshake, the
// request itself). loop() must never wait that long, so the sending happens in
// a separate FreeRTOS TASK: a second little program running alongside loop(),
// on the ESP32's other core. loop() just drops messages into a QUEUE (a
// thread-safe mailbox) and carries on. The task takes them out one at a time
// and sends them, waiting while Wi-Fi is down and retrying if ntfy fails.
//
//   loop() --send()--> [ queue: up to 12 ] --task--> https://ntfy.sh/<topic> --> phone

#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

class Ntfy {
public:
  // ntfy's priorities. The phone app treats them differently: MIN arrives
  // silently, HIGH and URGENT can buzz/ring even when the phone is on quiet.
  enum class Priority : uint8_t { Min = 1, Low = 2, Default = 3, High = 4, Urgent = 5 };

  void begin();               // setup(): makes the queue and starts the task
  bool enabled() const { return queue_ != nullptr; }

  // Queue a message and return at once. Tags are ntfy emoji names, e.g.
  // "warning" or "white_check_mark", comma-separated. false = not queued
  // (no NTFY_TOPIC, or the queue is full).
  bool send(const char* title, const char* body, Priority p = Priority::Default, const char* tags = "");

  void printStatus() const;   // the 'n' key: sent / failed / dropped, and the last result

  // For the Under the hood page.
  uint32_t sent() const     { return sent_; }
  uint32_t failed() const   { return failed_; }
  uint32_t dropped() const  { return dropped_; }
  uint32_t waiting() const  { return queue_ ? uxQueueMessagesWaiting(queue_) : 0; }
  int32_t  lastCode() const { return lastCode_; }

  // One queued message. Fixed-size text: a queue copies whole structs, so
  // nothing inside may point at memory that could change before it's sent.
  struct Message {
    char     title[64];
    char     body[256];
    char     tags[48];
    uint8_t  priority;
    uint32_t queuedMs;        // when send() was called: late messages say so
  };

private:
  static void taskEntry(void* self);   // FreeRTOS calls this; it just calls run()
  void run();                          // the task's endless loop (never returns)
  int  post(const Message& m);         // one attempt: the HTTP status, or a negative error

  QueueHandle_t queue_ = nullptr;

  // Written by the task, read by loop(). "volatile" = always read the real
  // value; a 32-bit read or write is a single step on the ESP32, so it can't
  // be caught half-written.
  volatile uint32_t sent_     = 0;
  volatile uint32_t failed_   = 0;    // gave up after NTFY_MAX_TRIES
  volatile uint32_t dropped_  = 0;    // the queue was full
  volatile int32_t  lastCode_ = 0;    // 200 = OK; negative = never reached ntfy
};
