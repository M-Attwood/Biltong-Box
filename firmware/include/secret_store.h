// secret_store.h - the box's secrets: the Wi-Fi login, the phone topic, the
// cloud login and the Under the hood PIN (v1.2.0).
//
// Up to v1.1.0 these were compiled into the firmware from include/secrets.h.
// Fine while the firmware only ever went over USB. But firmware for remote
// updates is published on GitHub, where anyone can download it - and text
// compiled into a .bin file can be read straight back out of it.
//
// So now:
//   - A USB build (pio run -e firebeetle2) still reads secrets.h, and COPIES
//     each value into the ESP32's own flash ("NVS", where the settings live)
//     when it starts - only if it changed, to spare the flash.
//   - A release build (pio run -e release, which sets DROOG_RELEASE) never
//     includes secrets.h, so its .bin holds no secrets at all. It reads them
//     back from the flash.
// Flash once over USB with secrets.h in place, and every update after that
// keeps working.
//
// secrets.h's lines (all optional; a group that's missing keeps what's in flash):
//   #define WIFI_SSID     "..."   with WIFI_PASSWORD
//   #define NTFY_TOPIC    "..."
//   #define MQTT_HOST     "..."   with MQTT_USER and MQTT_PASS (HiveMQ Cloud)
//   #define HOOD_PIN      "..."   the PIN for Under the hood over the internet

#pragma once
#include <Arduino.h>

namespace Secrets {

void begin();   // first thing in setup(): save any new ones, then load them all

// "" when not set. The texts live as long as the program.
const char* wifiName();
const char* wifiPassword();
const char* ntfyTopic();
const char* mqttHost();
const char* mqttUser();
const char* mqttPassword();
const char* hoodPin();

}  // namespace Secrets
