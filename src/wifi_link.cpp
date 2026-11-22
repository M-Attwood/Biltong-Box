// wifi_link.cpp - see wifi_link.h for the behaviour.

#include "wifi_link.h"
#include "config.h"
#include <WiFi.h>      // the ESP32's Wi-Fi driver, Arduino style
#include <ESPmDNS.h>   // "multicast DNS": answers to biltong.local on the home network
#include <time.h>      // the C time functions: time(), localtime_r(), strftime()

// __has_include asks the compiler "does this file exist?". So the firmware still
// builds without secrets.h (Wi-Fi just stays off) instead of stopping with an error.
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID     ""
#define WIFI_PASSWORD ""
#endif

namespace {
// The clock counts seconds since 1 Jan 1970. Until the internet time arrives it
// starts near 0, so anything after 2023 means "set from the internet".
constexpr time_t CLOCK_SET_AFTER = 1700000000;   // 14 Nov 2023

// WiFi.status() as words, for the log.
const char* statusText(wl_status_t s) {
  switch (s) {
    case WL_NO_SSID_AVAIL:  return "network not found - check the name, and that it's 2.4 GHz";
    case WL_CONNECT_FAILED: return "refused - check the password";
    case WL_DISCONNECTED:   return "no answer";
    case WL_IDLE_STATUS:    return "still starting";
    default:                return "not connected";
  }
}

// RSSI (signal strength) in dBm is negative: closer to 0 is stronger.
const char* signalText(int rssi) {
  if (rssi >= -67) return "good";
  if (rssi >= -80) return "OK";
  return "weak - move the box or the router closer";
}
}  // namespace

void WifiLink::begin() {
  if (WIFI_SSID[0] == '\0') {   // an empty name: no secrets.h
    state_ = State::Off;
    Serial.println("Wi-Fi: OFF - no include/secrets.h (copy secrets.example.h and fill it in)");
    return;
  }

  WiFi.setHostname(WIFI_HOSTNAME);   // the name the router's device list shows (before mode()!)
  WiFi.mode(WIFI_STA);               // a normal Wi-Fi client ("station"), not a hotspot
  WiFi.persistent(false);            // don't copy the password into flash on every try
  WiFi.setAutoReconnect(false);      // update() does the retries itself, with growing waits

  retryMs_ = WIFI_RETRY_MIN_MS;
  startAttempt();
}

void WifiLink::startAttempt() {
  Serial.printf("Wi-Fi: connecting to \"%s\"...\n", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);   // returns at once: the driver works in the background
  state_        = State::Connecting;
  stateSinceMs_ = millis();
}

void WifiLink::update() {
  const uint32_t now    = millis();
  const wl_status_t st  = WiFi.status();
  const bool        up  = st == WL_CONNECTED;

  switch (state_) {
    case State::Off:
      return;

    case State::Connecting:
      if (up) {
        onConnected();
      } else if (now - stateSinceMs_ >= WIFI_CONNECT_TIMEOUT_MS) {
        Serial.printf("Wi-Fi: no connection (%s) - trying again in %u s\n",
                      statusText(st), static_cast<unsigned>(retryMs_ / 1000));
        WiFi.disconnect();   // stop the driver trying on its own
        state_        = State::Waiting;
        stateSinceMs_ = now;
      }
      return;

    case State::Waiting:
      if (now - stateSinceMs_ >= retryMs_) {
        retryMs_ = min(retryMs_ * 2, WIFI_RETRY_MAX_MS);   // wait longer next time ("back-off")
        startAttempt();
      }
      return;

    case State::Connected:
      if (!up) {
        Serial.println("Wi-Fi: connection lost - reconnecting");
        WiFi.disconnect();
        retryMs_ = WIFI_RETRY_MIN_MS;
        startAttempt();
        return;
      }
      // The internet time arrives a few seconds after connecting; say so once.
      if (!timeValid_ && time(nullptr) > CLOCK_SET_AFTER) {
        timeValid_ = true;
        const time_t t = time(nullptr);
        struct tm local;
        localtime_r(&t, &local);   // seconds since 1970 -> date and time in TIME_ZONE
        char buf[32];
        strftime(buf, sizeof(buf), "%a %d %b %Y %H:%M:%S", &local);
        Serial.printf("Clock: set from the internet - %s\n", buf);
      }
      return;
  }
}

void WifiLink::onConnected() {
  state_   = State::Connected;
  retryMs_ = WIFI_RETRY_MIN_MS;   // a good connection resets the back-off
  Serial.printf("Wi-Fi: connected - IP address %s, signal %d dBm (%s)\n",
                WiFi.localIP().toString().c_str(), WiFi.RSSI(), signalText(WiFi.RSSI()));

  // Once only: they keep running through later reconnects.
  if (!mdnsStarted_) {
    mdnsStarted_ = MDNS.begin(WIFI_HOSTNAME);
    if (mdnsStarted_) {
      MDNS.addService("http", "tcp", 80);   // tells the network "there's a web page here" (step 15)
      Serial.printf("Wi-Fi: the box answers to %s.local\n", WIFI_HOSTNAME);
    }
    else              Serial.println("Wi-Fi: couldn't start the .local name (use the IP address)");
  }
  if (!clockStarted_) {
    // Ask internet time servers for the time ("NTP"), in the background, and
    // keep checking it every hour. TIME_ZONE turns it into local time.
    configTzTime(TIME_ZONE, "0.au.pool.ntp.org", "1.au.pool.ntp.org", "time.google.com");
    clockStarted_ = true;
  }
}

void WifiLink::printStatus() {
  switch (state_) {
    case State::Off:
      Serial.println("Wi-Fi: OFF - no include/secrets.h");
      return;
    case State::Connecting:
      Serial.printf("Wi-Fi: connecting to \"%s\" (%u s so far)\n", WIFI_SSID,
                    static_cast<unsigned>((millis() - stateSinceMs_) / 1000));
      return;
    case State::Waiting:
      Serial.printf("Wi-Fi: waiting to try \"%s\" again (every %u s)\n", WIFI_SSID,
                    static_cast<unsigned>(retryMs_ / 1000));
      return;
    case State::Connected:
      break;
  }

  Serial.printf("Wi-Fi: connected to \"%s\" - IP %s, %s.local, signal %d dBm (%s)\n",
                WIFI_SSID, WiFi.localIP().toString().c_str(), WIFI_HOSTNAME,
                WiFi.RSSI(), signalText(WiFi.RSSI()));
  if (timeValid_) {
    const time_t t = time(nullptr);
    struct tm local;
    localtime_r(&t, &local);
    char buf[32];
    strftime(buf, sizeof(buf), "%a %d %b %Y %H:%M:%S", &local);
    Serial.printf("Clock: %s\n", buf);
  } else {
    Serial.println("Clock: not set yet (waiting for the internet time)");
  }
}
